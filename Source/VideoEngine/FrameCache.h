#pragma once

#include "../Util/RealtimeRingBuffer.h"
#include "DecodedFrame.h"
#include <atomic>

namespace cuereel
{

/** Bridges the decode thread to the audio thread (decoded audio samples) and the message
    thread (latest decoded video frame). Only the decode-thread-write / audio-thread-read
    path needs to be real-time safe; see CLAUDE.md's threading model table.

    Audio validity model: every time the decode thread (re)starts decoding from a new
    position (initial load, or a seek caused by scrub/loop/rewind), it calls resetAudio()
    with the timeline position that corresponds to the first sample it is about to write.
    readAudio() checks that the caller's requested position lines up with what's next in
    the ring buffer (within one block's tolerance); if not, it's a cache miss and the
    caller must output silence rather than play back-in-time-wrong audio.
*/
class FrameCache
{
public:
    explicit FrameCache(int ringCapacityInInterleavedSamples = 44100 * 2 /* ~0.5s stereo @44.1k */);

    /** Must be called from prepareToPlay (never from the audio thread) so readAudio()
        never needs to allocate its de-interleaving scratch buffer on the audio thread. */
    void prepareAudioScratch(int maxBlockSizeInSamples, int maxNumChannels);

    // --- Audio path ---

    /** Decode thread only. Call whenever decode restarts from a new timeline position
        (initial load or after a seek) before writing any samples for that position. */
    void resetAudio(double streamStartTimeSeconds, double sampleRateIn, int numChannelsIn);

    /** Decode thread only. `interleaved` has numFrames * numChannels samples. */
    void writeAudio(const float* interleaved, int numFrames);

    /** Audio thread only, called once per processBlock. Fills `channelPointers` for
        `numSamples` samples starting logically at `targetTimelineSeconds`. Returns false
        (cache miss - caller must fill with silence) if the ring buffer doesn't currently
        hold audio for that position. */
    bool readAudio(float* const* channelPointers, int numChannels, int numSamples, double targetTimelineSeconds);

    double getSampleRate() const { return sampleRate.load(std::memory_order_relaxed); }

    // --- Video path ---

    /** Decode thread only. */
    void publishVideoFrame(VideoFramePayload frame);

    /** Message thread only. */
    VideoFramePayload getLatestVideoFrame() const;

private:
    static constexpr double kPositionToleranceSeconds = 0.05;

    RealtimeRingBuffer audioRing;
    std::atomic<double> audioStreamStartSeconds { 0.0 };
    std::atomic<double> sampleRate { 44100.0 };
    std::atomic<int> numChannels { 2 };
    std::atomic<juce::int64> samplesConsumedSinceReset { 0 };

    VideoFramePayload latestVideoFrame;
    mutable juce::SpinLock videoFrameLock; // decode thread (write) & message thread (read) only

    std::vector<float> interleavedScratch; // pre-sized by prepareAudioScratch; used only by readAudio on the audio thread

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(FrameCache)
};

} // namespace cuereel
