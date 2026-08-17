#pragma once

#include <juce_data_structures/juce_data_structures.h>

namespace vidvst
{

/** ValueTree-backed persisted display preferences: the configurable frame rate used to derive
    a frame number from timeline seconds, and whether the timecode/frame overlay is shown at
    all. Independent of ClipTimeline (a clip's own probed frameRateFps is unrelated - this is a
    user-facing display setting, not a property of any clip), but follows the same
    ValueTree-backed model pattern so it round-trips through PluginProcessor's state XML the
    same way. Not real-time safe to mutate - only ever touched from the message thread.
*/
class DisplaySettings
{
public:
    DisplaySettings();

    double getFrameRateFps() const;
    void setFrameRateFps(double fps);

    bool isTimecodeOverlayEnabled() const;
    void setTimecodeOverlayEnabled(bool enabled);

    /** Direct access for persistence (PluginProcessor XML round-trip). */
    juce::ValueTree& getState() { return state; }
    const juce::ValueTree& getState() const { return state; }
    void replaceState(const juce::ValueTree& newState);

    static const juce::Identifier ID_DISPLAY_SETTINGS;
    static const juce::Identifier PROP_FRAME_RATE;
    static const juce::Identifier PROP_TIMECODE_ENABLED;

    static constexpr double kDefaultFrameRateFps = 30.0;

private:
    juce::ValueTree state;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DisplaySettings)
};

} // namespace vidvst
