#include "FrameCache.h"

namespace cuereel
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
    juce::int64 nextOffsetInRing = samplesConsumedSinceReset.load(std::memory_order_relaxed);
    const juce::int64 toleranceSamples = static_cast<juce::int64>(kPositionToleranceSeconds * sr);

    // nextOffsetInRing only ever advances via a SUCCESSFUL read below - it never moves on a
    // failed one, since a failed read returns before touching the ring at all. If we only ever
    // failed and returned here on any mismatch, one single transient hiccup (a slightly late
    // decode chunk, one delayed audio callback - nothing catastrophic) would fall out of
    // tolerance ONCE and then never recover: nextOffsetInRing freezes while expectedOffsetSamples
    // keeps climbing with real time, so every future read would ALSO fail the same check
    // forever, permanently silencing audio until the next full reset (a seek/clip-switch) -
    // which may not happen again for the rest of continuous playback within one clip. So when
    // we've fallen BEHIND (ring holds a position that's now stale relative to where playback
    // has moved on to) and the ring actually has that much stale data buffered, catch up by
    // discarding the gap instead of failing outright - self-healing instead of a one-way trip
    // to permanent silence.
    if (expectedOffsetSamples > nextOffsetInRing + toleranceSamples)
    {
        const juce::int64 samplesToSkip = expectedOffsetSamples - nextOffsetInRing;
        const juce::int64 available = audioRing.getNumReady();

        if (available >= samplesToSkip && ! interleavedScratch.empty())
        {
            juce::int64 remaining = samplesToSkip;
            while (remaining > 0)
            {
                const int chunk = static_cast<int>(juce::jmin<juce::int64>(remaining,
                                                                             static_cast<juce::int64>(interleavedScratch.size())));
                const int discarded = audioRing.read(interleavedScratch.data(), chunk);
                if (discarded <= 0)
                    break;
                remaining -= discarded;
            }

            const juce::int64 actuallySkipped = samplesToSkip - remaining;
            nextOffsetInRing = samplesConsumedSinceReset.fetch_add(actuallySkipped, std::memory_order_relaxed) + actuallySkipped;
        }
        // else: decode hasn't even buffered enough stale data to skip past yet - genuinely
        // behind real-time; fall through to the ordinary tolerance-miss/underrun handling
        // below, which will keep retrying each block until it does.
    }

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

} // namespace cuereel
