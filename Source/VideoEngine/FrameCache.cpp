#include "FrameCache.h"

namespace vidvst
{

FrameCache::FrameCache(int ringCapacityInInterleavedSamples)
    : audioRing(ringCapacityInInterleavedSamples)
{
}

void FrameCache::prepareAudioScratch(int maxBlockSizeInSamples, int maxNumChannels)
{
    interleavedScratch.assign(static_cast<size_t>(maxBlockSizeInSamples * juce::jmax(1, maxNumChannels)), 0.0f);
}

void FrameCache::resetAudio(double streamStartTimeSeconds, double sampleRateIn, int numChannelsIn)
{
    audioRing.reset();
    audioStreamStartSeconds.store(streamStartTimeSeconds, std::memory_order_relaxed);
    sampleRate.store(sampleRateIn, std::memory_order_relaxed);
    numChannels.store(numChannelsIn, std::memory_order_relaxed);
    samplesConsumedSinceReset.store(0, std::memory_order_relaxed);
}

void FrameCache::writeAudio(const float* interleaved, int numFrames)
{
    const int channels = numChannels.load(std::memory_order_relaxed);
    audioRing.write(interleaved, numFrames * channels);
}

bool FrameCache::readAudio(float* const* channelPointers, int numChannels_, int numSamples, double targetTimelineSeconds)
{
    const double sr = sampleRate.load(std::memory_order_relaxed);
    const int channels = numChannels.load(std::memory_order_relaxed);
    if (sr <= 0.0 || channels <= 0)
        return false;

    const double streamStart = audioStreamStartSeconds.load(std::memory_order_relaxed);
    const juce::int64 expectedOffsetSamples =
        static_cast<juce::int64>(juce::roundToInt((targetTimelineSeconds - streamStart) * sr));
    const juce::int64 nextOffsetInRing = samplesConsumedSinceReset.load(std::memory_order_relaxed);
    const juce::int64 toleranceSamples = static_cast<juce::int64>(kPositionToleranceSeconds * sr);

    if (std::abs(expectedOffsetSamples - nextOffsetInRing) > toleranceSamples)
        return false; // decode thread hasn't caught up to (or has overshot) this position

    if (audioRing.getNumReady() < numSamples * channels)
        return false; // decode thread hasn't produced enough samples yet for this block

    // De-interleave from the ring buffer into JUCE's per-channel layout. interleavedScratch
    // is pre-sized by prepareAudioScratch (called from prepareToPlay) - no allocation here.
    const size_t requiredScratch = static_cast<size_t>(numSamples * channels);
    if (interleavedScratch.size() < requiredScratch)
        return false; // prepareAudioScratch wasn't sized large enough; treat as a cache miss rather than allocate

    const int samplesRead = audioRing.read(interleavedScratch.data(), numSamples * channels);
    const int framesRead = samplesRead / juce::jmax(1, channels);

    for (int ch = 0; ch < numChannels_; ++ch)
    {
        float* dest = channelPointers[ch];
        const int sourceChannel = juce::jmin(ch, channels - 1);
        for (int i = 0; i < framesRead; ++i)
            dest[i] = interleavedScratch[static_cast<size_t>(i * channels + sourceChannel)];
        for (int i = framesRead; i < numSamples; ++i)
            dest[i] = 0.0f;
    }

    samplesConsumedSinceReset.fetch_add(framesRead, std::memory_order_relaxed);
    return true;
}

void FrameCache::publishVideoFrame(VideoFramePayload frame)
{
    const juce::SpinLock::ScopedLockType lock(videoFrameLock);
    latestVideoFrame = std::move(frame);
}

VideoFramePayload FrameCache::getLatestVideoFrame() const
{
    const juce::SpinLock::ScopedLockType lock(videoFrameLock);
    return latestVideoFrame;
}

} // namespace vidvst
