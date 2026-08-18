#include "DisplaySettings.h"

namespace cuereel
{

const juce::Identifier DisplaySettings::ID_DISPLAY_SETTINGS("DISPLAY_SETTINGS");
const juce::Identifier DisplaySettings::PROP_FRAME_RATE("frameRateFps");
const juce::Identifier DisplaySettings::PROP_TIMECODE_ENABLED("timecodeOverlayEnabled");
const juce::Identifier DisplaySettings::PROP_AUDIO_MUTED("audioMuted");

DisplaySettings::DisplaySettings() : state(ID_DISPLAY_SETTINGS)
{
    state.setProperty(PROP_FRAME_RATE, kDefaultFrameRateFps, nullptr);
    state.setProperty(PROP_TIMECODE_ENABLED, true, nullptr);
    state.setProperty(PROP_AUDIO_MUTED, false, nullptr);
}

double DisplaySettings::getFrameRateFps() const
{
    const double fps = static_cast<double>(state.getProperty(PROP_FRAME_RATE, kDefaultFrameRateFps));
    return fps > 0.0 ? fps : kDefaultFrameRateFps;
}

void DisplaySettings::setFrameRateFps(double fps)
{
    if (fps > 0.0)
        state.setProperty(PROP_FRAME_RATE, fps, nullptr);
}

bool DisplaySettings::isTimecodeOverlayEnabled() const
{
    return static_cast<bool>(state.getProperty(PROP_TIMECODE_ENABLED, true));
}

void DisplaySettings::setTimecodeOverlayEnabled(bool enabled)
{
    state.setProperty(PROP_TIMECODE_ENABLED, enabled, nullptr);
}

bool DisplaySettings::isAudioMuted() const
{
    return static_cast<bool>(state.getProperty(PROP_AUDIO_MUTED, false));
}

void DisplaySettings::setAudioMuted(bool muted)
{
    state.setProperty(PROP_AUDIO_MUTED, muted, nullptr);
}

void DisplaySettings::replaceState(const juce::ValueTree& newState)
{
    if (newState.hasType(ID_DISPLAY_SETTINGS))
        state = newState;
}

} // namespace cuereel
