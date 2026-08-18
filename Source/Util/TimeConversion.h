#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

namespace cuereel
{

inline double samplesToSeconds(juce::int64 samples, double sampleRate)
{
    return sampleRate > 0.0 ? static_cast<double>(samples) / sampleRate : 0.0;
}

inline juce::int64 secondsToSamples(double seconds, double sampleRate)
{
    return static_cast<juce::int64>(seconds * sampleRate);
}

} // namespace cuereel
