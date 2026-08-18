#pragma once

#include "VideoDecoder.h"
#include "FrameCache.h"
#include "../EditModel/ClipTimeline.h"
#include <juce_events/juce_events.h>
#include <atomic>
#include <memory>

namespace cuereel
{

/** Owns the background decode thread and a small pool of VideoDecoders (current clip +
    the next clip preloaded, so a cut between clips doesn't stall on a cold file open).
    This is the only class PluginProcessor and the UI talk to for playback/decode - neither
    ever touches VideoDecoder or FrameCache directly.

    Threading: requestPosition() and getAudioForBlock() are called from the audio thread
    and are wait-free (atomic store / FrameCache::readAudio). getCurrentVideoFrame() is
    called from the message thread and is lock-free (FrameCache::getLatestVideoFrame).
    All FFmpeg decode/seek work happens on the internal DecodeThread only.
*/
class VideoEngine : private juce::Thread
{
public:
    explicit VideoEngine(ClipTimeline& timelineIn);
    ~VideoEngine() override;

    void prepareToPlay(double sampleRate, int maxBlockSize, int numChannels);
    void releaseResources();

    /** Audio thread only. Called once per processBlock with the current host timeline
        position in seconds; wait-free (single atomic store). */
    void requestPosition(double timelineSeconds);

    /** Audio thread only. Fills channelPointers for numSamples; returns false (caller
        must output silence) on a cache miss. Does NOT itself consult the mute flag - it always
        pulls from (and thus drains) the ring buffer so decode-thread pacing stays correct
        whether muted or not; callers check isAudioMuted() separately and silence the block
        themselves. */
    bool getAudioForBlock(float* const* channelPointers, int numChannels, int numSamples);

    /** Safe to call from any thread (single atomic store/load). Mutes the video's audio track
        without affecting decode/ring-buffer state - PluginProcessor::processBlock silences the
        output block itself when this is set, rather than this class skipping decode/consumption,
        so unmuting resumes in sync instead of needing to catch up. This is the audio-thread-safe
        mirror of DisplaySettings::isAudioMuted() (the persisted source of truth) - see
        DisplaySettings' class comment for why the split exists. */
    void setAudioMuted(bool shouldMute) { audioMuted.store(shouldMute, std::memory_order_relaxed); }
    bool isAudioMuted() const { return audioMuted.load(std::memory_order_relaxed); }

    /** Message thread only. */
    VideoFramePayload getCurrentVideoFrame() const { return frameCache.getLatestVideoFrame(); }

    /** Safe to call from any thread (single atomic load) - the most recently requested
        timeline position, in global seconds. Used by the UI to draw a playhead indicator that
        stays accurate even when no video frame is currently valid (e.g. during a gap between
        clips, or before playback has produced its first frame), unlike getCurrentVideoFrame()'s
        presentationTimeSeconds which only updates when a frame is actually published. */
    double getCurrentPlayheadSeconds() const { return targetTimelineSeconds.load(std::memory_order_relaxed); }

    /** Probes a file's duration without affecting playback state - used by the UI/EditCommands
        before calling ClipTimeline::addClip, since ClipTimeline itself never touches FFmpeg.
        Safe to call from the message thread; opens and closes a throwaway VideoDecoder. */
    static double probeDurationSeconds(const juce::File& file);

    struct ProbeResult
    {
        double durationSeconds = 0.0;
        double frameRateFps = 0.0;
        bool isValid() const { return durationSeconds > 0.0; }
    };

    /** Probes a file's duration and video frame rate in one open/close pass - preferred over
        probeDurationSeconds when both are needed (e.g. EditCommands::addClip), so the file is
        only opened once. Safe to call from the message thread. */
    static ProbeResult probe(const juce::File& file);

private:
    void run() override; // juce::Thread - this is the decode thread

    ClipTimeline& timeline;
    FrameCache frameCache;

    std::atomic<double> targetTimelineSeconds { 0.0 };
    std::atomic<bool> prepared { false };
    std::atomic<bool> audioMuted { false };
    double preparedSampleRate = 44100.0;
    int preparedNumChannels = 2;

    // Decode-thread-owned state (never touched by the audio thread).
    struct ActiveClip
    {
        int clipIndex = -1;
        std::unique_ptr<VideoDecoder> decoder;
    };
    ActiveClip currentClip;
    ActiveClip preloadedNextClip;
    double lastDecodedTimelineSeconds = -1.0;

    // The clip-local time (pos.localTimeSeconds) as of the last tick that actually processed
    // (i.e. wasn't short-circuited by the "nothing to do" bail-out) - updated every such tick,
    // unlike lastPublishedVideoPts below which only updates once per actually-decoded frame
    // (~33ms apart). Used to detect an in-place trim edit of the on-screen clip while the
    // playhead is frozen (paused) - see the needsSeek/localMappingChanged logic in run().
    double lastDecodedLocalTimeSeconds = -1.0;

    // Presentation timestamps of what has actually been published/queued so far, expressed in
    // GLOBAL timeline seconds (via ClipTimeline::clipToGlobalTime) - NOT the decoder's raw
    // local clip-relative pts, because these are compared directly against `target`, which is
    // always global. Storing the local pts here was a real bug: for any clip whose global
    // start doesn't coincide with its local pts baseline (i.e. any clip beyond the very first,
    // or - much more commonly now - any clip placed with a delay), `target` (global, large)
    // would always appear to be far ahead of a locally-scaled lastPublishedVideoPts (small),
    // so the "only decode once target has advanced past this" throttle below was permanently
    // satisfied and the decode thread raced through frames as fast as it could tick instead of
    // pacing to real time - i.e. the clip visibly played too fast. A new video frame or audio
    // chunk is only decoded once the (global) target position has advanced past these -
    // otherwise decoding "the next frame in sequence" every decode-thread loop tick (every few
    // ms) would race through the whole clip far faster than the host's playhead is actually
    // moving (each video frame covers ~33ms of content; the decode thread ticks every ~2-15ms).
    double lastPublishedVideoPts = -1.0;
    double lastQueuedAudioEndSeconds = -1.0;

    juce::CriticalSection timelineSnapshotLock; // guards reads of `timeline` from the decode thread only

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VideoEngine)
};

} // namespace cuereel
