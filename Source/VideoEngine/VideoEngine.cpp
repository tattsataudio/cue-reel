#include "VideoEngine.h"
#include <cmath>

namespace cuereel
{

VideoEngine::VideoEngine(ClipTimeline& timelineIn)
    : juce::Thread("Cue Reel Decode Thread"), timeline(timelineIn)
{
}

VideoEngine::~VideoEngine()
{
    stopThread(2000);
}

void VideoEngine::prepareToPlay(double sampleRate, int maxBlockSize, int numChannels)
{
    preparedSampleRate = sampleRate;
    preparedNumChannels = numChannels;
    frameCache.prepareAudioScratch(maxBlockSize, numChannels);
    prepared.store(true, std::memory_order_relaxed);

    if (! isThreadRunning())
        startThread(juce::Thread::Priority::high);
}

void VideoEngine::releaseResources()
{
    stopThread(2000);
    prepared.store(false, std::memory_order_relaxed);
}

void VideoEngine::requestPosition(double timelineSeconds)
{
    targetTimelineSeconds.store(timelineSeconds, std::memory_order_relaxed);
}

bool VideoEngine::getAudioForBlock(float* const* channelPointers, int numChannels, int numSamples)
{
    const double target = targetTimelineSeconds.load(std::memory_order_relaxed);
    return frameCache.readAudio(channelPointers, numChannels, numSamples, target);
}

double VideoEngine::probeDurationSeconds(const juce::File& file)
{
    VideoDecoder probe;
    if (! probe.open(file))
        return 0.0;
    return probe.getDurationSeconds();
}

VideoEngine::ProbeResult VideoEngine::probe(const juce::File& file)
{
    VideoDecoder decoder;
    ProbeResult result;
    if (! decoder.open(file))
        return result;

    result.durationSeconds = decoder.getDurationSeconds();
    result.frameRateFps = decoder.getFrameRate();
    return result;
}

void VideoEngine::run()
{
    while (! threadShouldExit())
    {
        if (! prepared.load(std::memory_order_relaxed))
        {
            wait(20);
            continue;
        }

        const double target = targetTimelineSeconds.load(std::memory_order_relaxed);

        ClipTimeline::Position pos;
        ClipTimeline::ClipInfo clipInfo;
        {
            const juce::CriticalSection::ScopedLockType lock(timelineSnapshotLock);
            pos = timeline.globalTimeToClip(target);
            if (pos.clipIndex >= 0)
                clipInfo = timeline.getClip(pos.clipIndex);
        }

        if (pos.clipIndex < 0)
        {
            // In a gap - before the first (possibly delayed) clip's start, or between two
            // non-adjacent clips. If we were showing a clip a moment ago, clear its frame
            // rather than leaving it frozen on screen for the duration of the gap, and drop
            // the decoder so re-entering a clip later always starts with a fresh seek.
            if (currentClip.clipIndex >= 0)
            {
                frameCache.publishVideoFrame({});
                currentClip = ActiveClip {};
                lastDecodedTimelineSeconds = -1.0;
                lastDecodedLocalTimeSeconds = -1.0;
                lastPublishedVideoPts = -1.0;
            }

            wait(15);
            continue;
        }

        bool needsSeek = false;
        constexpr double kPositionEpsilonSeconds = 1.0 / 240.0; // finer than a video frame, coarser than float jitter

        if (pos.clipIndex != currentClip.clipIndex)
        {
            if (preloadedNextClip.clipIndex == pos.clipIndex && preloadedNextClip.decoder != nullptr)
            {
                currentClip = std::move(preloadedNextClip);
                preloadedNextClip = ActiveClip {};
            }
            else
            {
                ActiveClip fresh;
                fresh.decoder = std::make_unique<VideoDecoder>();
                if (! fresh.decoder->open(juce::File(clipInfo.filePath)))
                {
                    wait(50); // file missing/unreadable - UI should surface this via a "not found" state
                    continue;
                }
                fresh.clipIndex = pos.clipIndex;
                currentClip = std::move(fresh);
            }
            needsSeek = true;
        }
        else
        {
            const double delta = target - lastDecodedTimelineSeconds;
            const bool playheadJumped = lastDecodedTimelineSeconds < 0.0 || delta < 0.0 || delta > 0.5;

            // The playhead may not have moved at all (e.g. paused) while the CLIP's own
            // in/out trim points were just edited in the editor - globalTimeToClip already
            // reflects the new trim live (it reads ClipTimeline fresh every tick), so
            // pos.localTimeSeconds can jump even though `target` (global seconds) didn't.
            // Without this check the branch below would see no advance and skip decoding,
            // leaving a stale pre-edit frame on screen.
            //
            // This must be gated strictly on the global target being BIT-IDENTICAL to last
            // tick (not just "close", and not compared against lastPublishedVideoPts, which
            // only updates once per ~33ms frame) - during real playback target always advances
            // measurably every tick, so a looser check here previously caused every tick of
            // normal playback to misfire into the expensive reseek-and-discard path below
            // instead of the cheap incremental next-frame decode, stuttering smooth playback.
            const bool targetFrozen = delta == 0.0;
            const bool localMappingChanged = targetFrozen && lastDecodedLocalTimeSeconds >= 0.0
                && std::abs(pos.localTimeSeconds - lastDecodedLocalTimeSeconds) > kPositionEpsilonSeconds;

            needsSeek = playheadJumped || localMappingChanged;
        }

        // If the host hasn't moved the playhead since the last time we decoded, there is
        // nothing new to show - do NOT keep pulling frames forward, or the video would
        // appear to play on its own while the DAW transport is stopped. Only decode when
        // the target position has genuinely changed (playback advancing) or we just seeked.
        const bool targetAdvanced = std::abs(target - lastDecodedTimelineSeconds) > kPositionEpsilonSeconds;

        if (! needsSeek && ! targetAdvanced)
        {
            wait(15);
            continue;
        }

        if (needsSeek)
        {
            currentClip.decoder->seek(pos.localTimeSeconds);

            // The audio ring's "first sample represents this global time" bookkeeping must
            // match where we ACTUALLY sought to (pos.localTimeSeconds), not the raw `target` -
            // these differ once globalTimeToClip has clamped pos.localTimeSeconds (scrubbing/
            // playing past the very end of the whole arrangement clamps to the last clip's
            // outPoint while `target` keeps climbing past it). Using the raw target there would
            // make FrameCache think the ring starts later than it actually does, so its
            // position-tolerance check in readAudio would never line up again - permanent
            // silence. This is the same unclamped-vs-clamped local/global mapping pitfall as
            // lastPublishedVideoPts/lastQueuedAudioEndSeconds below, just for the reset point.
            const double seekGlobalTime = clipInfo.timelineStartSeconds + (pos.localTimeSeconds - clipInfo.inPointSeconds);
            frameCache.resetAudio(seekGlobalTime, preparedSampleRate, preparedNumChannels);
            lastPublishedVideoPts = -1.0;
            lastQueuedAudioEndSeconds = -1.0;

            // seek() lands on the nearest keyframe at or before localTimeSeconds - decode
            // forward and discard frames/chunks until we reach the actual requested position,
            // so the displayed frame matches the playhead rather than the preceding keyframe.
            if (currentClip.decoder->hasVideo())
            {
                juce::Image image;
                double videoPts = 0.0;
                constexpr int maxFramesToDiscard = 300;
                int framesDiscarded = 0;
                bool haveFrame = false;

                while (currentClip.decoder->decodeNextVideoFrame(image, videoPts))
                {
                    haveFrame = true;
                    if (videoPts >= pos.localTimeSeconds || ++framesDiscarded >= maxFramesToDiscard)
                        break;
                }

                if (haveFrame)
                {
                    // Unclamped conversion (timelineStartSeconds + offset from inPoint) - NOT
                    // ClipTimeline::clipToGlobalTime, which clamps the offset to
                    // [0, trimmedDuration] for its normal UI-mapping purpose. That clamp is
                    // wrong here: the raw decoder pts routinely drifts past outPoint (FFmpeg
                    // has no notion of our trim), and clamping would pin lastPublishedVideoPts
                    // at a fixed ceiling once that happens - which then makes the "only decode
                    // once target has advanced past this" throttle below permanently true,
                    // causing runaway unthrottled decoding straight through the trim boundary
                    // (visibly: playback racing ahead, showing untrimmed footage, and audio
                    // desyncing into permanent silence). clipInfo already reflects
                    // currentClip.clipIndex (fetched for pos.clipIndex, which this branch just
                    // set currentClip.clipIndex to), so no lock is needed here.
                    const double globalPts = clipInfo.timelineStartSeconds + (videoPts - clipInfo.inPointSeconds);
                    frameCache.publishVideoFrame({ image, globalPts });
                    lastPublishedVideoPts = globalPts;
                }
            }

            if (currentClip.decoder->hasAudio())
            {
                std::vector<float> interleaved;
                double audioStart = 0.0;
                constexpr int maxChunksToDiscard = 300;
                int chunksDiscarded = 0;
                bool haveChunk = false;

                while (currentClip.decoder->decodeNextAudioChunk(interleaved, static_cast<int>(preparedSampleRate),
                                                                   preparedNumChannels, audioStart))
                {
                    haveChunk = true;
                    const double chunkDuration = preparedNumChannels > 0 && preparedSampleRate > 0.0
                        ? static_cast<double>(interleaved.size()) / (preparedNumChannels * preparedSampleRate)
                        : 0.0;
                    if (audioStart + chunkDuration >= pos.localTimeSeconds || ++chunksDiscarded >= maxChunksToDiscard)
                        break;
                }

                if (haveChunk && ! interleaved.empty() && preparedNumChannels > 0)
                {
                    const int numFrames = static_cast<int>(interleaved.size()) / preparedNumChannels;
                    const int skipFrames = audioStart < pos.localTimeSeconds
                        ? juce::jlimit(0, numFrames,
                                       static_cast<int>(std::round((pos.localTimeSeconds - audioStart) * preparedSampleRate)))
                        : 0;
                    frameCache.writeAudio(interleaved.data() + skipFrames * preparedNumChannels, numFrames - skipFrames);

                    // Unclamped, same reasoning as lastPublishedVideoPts above.
                    const double localAudioEnd = audioStart + static_cast<double>(numFrames) / preparedSampleRate;
                    lastQueuedAudioEndSeconds = clipInfo.timelineStartSeconds + (localAudioEnd - clipInfo.inPointSeconds);
                }
            }
        }
        else
        {
            // Once the playhead reaches/passes this clip's own trimmed end on the GLOBAL
            // timeline, stop decoding forward even though pos.clipIndex may still point at
            // this same clip (globalTimeToClip clamps to "whichever clip ends last" once past
            // the whole arrangement, so scrubbing/playing past the end keeps pos.clipIndex
            // fixed here). Without this, nothing would ever stop the decoder from continuing
            // past the trimmed outPoint into the source file's untrimmed tail as long as the
            // transport keeps running.
            const double clipGlobalEnd = clipInfo.timelineStartSeconds + clipInfo.getTrimmedDuration();
            const bool pastClipEnd = target >= clipGlobalEnd;

            // Host is playing and the playhead advanced normally. Only decode a NEW video
            // frame once the target has actually moved past the currently-displayed frame's
            // own timestamp - a single decoded frame represents a full frame duration
            // (~33ms at 30fps), which is usually much larger than how far the target moves
            // between successive decode-thread ticks, so decoding unconditionally here would
            // race through the clip far faster than real time (fast-forward playback).
            if (! pastClipEnd && currentClip.decoder->hasVideo() && target > lastPublishedVideoPts + kPositionEpsilonSeconds)
            {
                juce::Image image;
                double videoPts = 0.0;
                if (currentClip.decoder->decodeNextVideoFrame(image, videoPts))
                {
                    // Unclamped - see the identical comment in the needsSeek branch above.
                    const double globalPts = clipInfo.timelineStartSeconds + (videoPts - clipInfo.inPointSeconds);
                    frameCache.publishVideoFrame({ image, globalPts });
                    lastPublishedVideoPts = globalPts;
                }
            }

            // Audio needs the OPPOSITE pacing from video: the audio thread calls
            // FrameCache::readAudio synchronously every processBlock and needs samples for
            // the current position already sitting in the ring at that instant - there is no
            // time for the decode thread to react after the fact. So keep a small lookahead
            // buffer topped up (bounded, well within the ring's ~1s capacity) instead of only
            // decoding once we've already fallen behind, which would guarantee permanent
            // underrun (silence) since production would always lag one iteration behind
            // what's needed.
            constexpr double kAudioLookaheadSeconds = 0.2;
            if (! pastClipEnd && currentClip.decoder->hasAudio() && lastQueuedAudioEndSeconds < target + kAudioLookaheadSeconds)
            {
                std::vector<float> interleaved;
                double audioStart = 0.0;
                if (currentClip.decoder->decodeNextAudioChunk(interleaved, static_cast<int>(preparedSampleRate),
                                                                preparedNumChannels, audioStart)
                    && preparedNumChannels > 0 && ! interleaved.empty())
                {
                    const int numFrames = static_cast<int>(interleaved.size()) / preparedNumChannels;
                    frameCache.writeAudio(interleaved.data(), numFrames);

                    const double localAudioEnd = audioStart + static_cast<double>(numFrames) / preparedSampleRate;
                    lastQueuedAudioEndSeconds = clipInfo.timelineStartSeconds + (localAudioEnd - clipInfo.inPointSeconds);
                }
            }
        }

        lastDecodedTimelineSeconds = target;
        lastDecodedLocalTimeSeconds = pos.localTimeSeconds;

        // Preload whichever clip actually plays next in TIME so a cut doesn't stall on a cold
        // file open. Clips are freely placed (see ClipTimeline), so the next clip in time is
        // not necessarily the next one in list order - findNextClipInTime looks at
        // timelineStartSeconds, not index adjacency.
        int nextClipIndex = -1;
        {
            const juce::CriticalSection::ScopedLockType lock(timelineSnapshotLock);
            nextClipIndex = timeline.findNextClipInTime(pos.clipIndex);
        }

        if (nextClipIndex >= 0 && preloadedNextClip.clipIndex != nextClipIndex)
        {
            ClipTimeline::ClipInfo nextInfo;
            {
                const juce::CriticalSection::ScopedLockType lock(timelineSnapshotLock);
                nextInfo = timeline.getClip(nextClipIndex);
            }

            auto nextDecoder = std::make_unique<VideoDecoder>();
            if (nextDecoder->open(juce::File(nextInfo.filePath)))
            {
                nextDecoder->seek(nextInfo.inPointSeconds);
                preloadedNextClip.decoder = std::move(nextDecoder);
                preloadedNextClip.clipIndex = nextClipIndex;
            }
        }

        wait(2);
    }
}

} // namespace cuereel
