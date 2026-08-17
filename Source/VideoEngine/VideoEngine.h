#pragma once

#include "VideoDecoder.h"
#include "FrameCache.h"
#include "../EditModel/ClipTimeline.h"
#include <juce_events/juce_events.h>
#include <atomic>
#include <memory>

namespace vidvst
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
        must output silence) on a cache miss. */
    bool getAudioForBlock(float* const* channelPointers, int numChannels, int numSamples);

    /** Message thread only. */
    VideoFramePayload getCurrentVideoFrame() const { return frameCache.getLatestVideoFrame(); }

    /** Probes a file's duration without affecting playback state - used by the UI/EditCommands
        before calling ClipTimeline::addClip, since ClipTimeline itself never touches FFmpeg.
        Safe to call from the message thread; opens and closes a throwaway VideoDecoder. */
    static double probeDurationSeconds(const juce::File& file);

private:
    void run() override; // juce::Thread - this is the decode thread

    ClipTimeline& timeline;
    FrameCache frameCache;

    std::atomic<double> targetTimelineSeconds { 0.0 };
    std::atomic<bool> prepared { false };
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

    // Presentation timestamps (in the CURRENT clip's local seconds) of what has actually
    // been published/queued so far. A new video frame or audio chunk is only decoded once
    // the target position has advanced past these - otherwise decoding "the next frame in
    // sequence" every decode-thread loop tick (every few ms) would race through the whole
    // clip far faster than the host's playhead is actually moving (each video frame covers
    // ~33ms of content; the decode thread ticks every ~2-15ms).
    double lastPublishedVideoPts = -1.0;
    double lastQueuedAudioEndSeconds = -1.0;

    juce::CriticalSection timelineSnapshotLock; // guards reads of `timeline` from the decode thread only

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VideoEngine)
};

} // namespace vidvst
