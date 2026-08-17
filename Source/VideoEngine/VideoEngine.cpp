#include "VideoEngine.h"
#include <cmath>

namespace vidvst
{

VideoEngine::VideoEngine(ClipTimeline& timelineIn)
    : juce::Thread("VidVST Decode Thread"), timeline(timelineIn)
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
        int numClips = 0;
        {
            const juce::CriticalSection::ScopedLockType lock(timelineSnapshotLock);
            pos = timeline.globalTimeToClip(target);
            numClips = timeline.getNumClips();
            if (pos.clipIndex >= 0)
                clipInfo = timeline.getClip(pos.clipIndex);
        }

        if (pos.clipIndex < 0)
        {
            wait(15);
            continue;
        }

        bool needsSeek = false;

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
            needsSeek = lastDecodedTimelineSeconds < 0.0 || delta < 0.0 || delta > 0.5;
        }

        // If the host hasn't moved the playhead since the last time we decoded, there is
        // nothing new to show - do NOT keep pulling frames forward, or the video would
        // appear to play on its own while the DAW transport is stopped. Only decode when
        // the target position has genuinely changed (playback advancing) or we just seeked.
        constexpr double kPositionEpsilonSeconds = 1.0 / 240.0; // finer than a video frame, coarser than float jitter
        const bool targetAdvanced = std::abs(target - lastDecodedTimelineSeconds) > kPositionEpsilonSeconds;

        if (! needsSeek && ! targetAdvanced)
        {
            wait(15);
            continue;
        }

        if (needsSeek)
        {
            currentClip.decoder->seek(pos.localTimeSeconds);
            frameCache.resetAudio(target, preparedSampleRate, preparedNumChannels);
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
                    double globalPts = target;
                    {
                        const juce::CriticalSection::ScopedLockType lock(timelineSnapshotLock);
                        globalPts = timeline.clipToGlobalTime(currentClip.clipIndex, videoPts);
                    }
                    frameCache.publishVideoFrame({ image, globalPts });
                    lastPublishedVideoPts = videoPts;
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
                    lastQueuedAudioEndSeconds = audioStart + static_cast<double>(numFrames) / preparedSampleRate;
                }
            }
        }
        else
        {
            // Host is playing and the playhead advanced normally. Only decode a NEW video
            // frame once the target has actually moved past the currently-displayed frame's
            // own timestamp - a single decoded frame represents a full frame duration
            // (~33ms at 30fps), which is usually much larger than how far the target moves
            // between successive decode-thread ticks, so decoding unconditionally here would
            // race through the clip far faster than real time (fast-forward playback).
            if (currentClip.decoder->hasVideo() && target > lastPublishedVideoPts + kPositionEpsilonSeconds)
            {
                juce::Image image;
                double videoPts = 0.0;
                if (currentClip.decoder->decodeNextVideoFrame(image, videoPts))
                {
                    double globalPts = target;
                    {
                        const juce::CriticalSection::ScopedLockType lock(timelineSnapshotLock);
                        globalPts = timeline.clipToGlobalTime(currentClip.clipIndex, videoPts);
                    }
                    frameCache.publishVideoFrame({ image, globalPts });
                    lastPublishedVideoPts = videoPts;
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
            if (currentClip.decoder->hasAudio() && lastQueuedAudioEndSeconds < target + kAudioLookaheadSeconds)
            {
                std::vector<float> interleaved;
                double audioStart = 0.0;
                if (currentClip.decoder->decodeNextAudioChunk(interleaved, static_cast<int>(preparedSampleRate),
                                                                preparedNumChannels, audioStart)
                    && preparedNumChannels > 0 && ! interleaved.empty())
                {
                    const int numFrames = static_cast<int>(interleaved.size()) / preparedNumChannels;
                    frameCache.writeAudio(interleaved.data(), numFrames);
                    lastQueuedAudioEndSeconds = audioStart + static_cast<double>(numFrames) / preparedSampleRate;
                }
            }
        }

        lastDecodedTimelineSeconds = target;

        // Preload the next clip so a cut doesn't stall on a cold file open.
        if (pos.clipIndex + 1 < numClips && preloadedNextClip.clipIndex != pos.clipIndex + 1)
        {
            ClipTimeline::ClipInfo nextInfo;
            {
                const juce::CriticalSection::ScopedLockType lock(timelineSnapshotLock);
                nextInfo = timeline.getClip(pos.clipIndex + 1);
            }

            auto nextDecoder = std::make_unique<VideoDecoder>();
            if (nextDecoder->open(juce::File(nextInfo.filePath)))
            {
                nextDecoder->seek(nextInfo.inPointSeconds);
                preloadedNextClip.decoder = std::move(nextDecoder);
                preloadedNextClip.clipIndex = pos.clipIndex + 1;
            }
        }

        wait(2);
    }
}

} // namespace vidvst
