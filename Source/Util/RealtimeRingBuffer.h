#pragma once

#include <juce_core/juce_core.h>
#include <vector>
#include <atomic>

namespace cuereel
{

/** A single-producer/single-consumer lock-free ring buffer of interleaved float samples.

    Written by the decode thread, read by the audio thread. No locks, no allocation on
    either the write or read path once constructed — safe to call read() from
    PluginProcessor::processBlock().
*/
class RealtimeRingBuffer
{
public:
    explicit RealtimeRingBuffer(int capacityInSamples)
        : fifo(capacityInSamples), buffer(static_cast<size_t>(capacityInSamples))
    {
    }

    void reset()
    {
        fifo.reset();
    }

    int getFreeSpace() const { return fifo.getFreeSpace(); }
    int getNumReady() const { return fifo.getNumReady(); }

    /** Decode thread only. */
    void write(const float* data, int numSamples)
    {
        int start1, size1, start2, size2;
        fifo.prepareToWrite(numSamples, start1, size1, start2, size2);

        if (size1 > 0)
            std::copy(data, data + size1, buffer.begin() + start1);
        if (size2 > 0)
            std::copy(data + size1, data + size1 + size2, buffer.begin() + start2);

        fifo.finishedWrite(size1 + size2);
    }

    /** Audio thread only. Returns the number of samples actually read (may be less than
        requested if the buffer underruns — caller must fill the remainder with silence). */
    int read(float* dest, int numSamples)
    {
        int start1, size1, start2, size2;
        fifo.prepareToRead(numSamples, start1, size1, start2, size2);

        if (size1 > 0)
            std::copy(buffer.begin() + start1, buffer.begin() + start1 + size1, dest);
        if (size2 > 0)
            std::copy(buffer.begin() + start2, buffer.begin() + start2 + size2, dest + size1);

        fifo.finishedRead(size1 + size2);
        return size1 + size2;
    }

private:
    juce::AbstractFifo fifo;
    std::vector<float> buffer;
};

} // namespace cuereel
