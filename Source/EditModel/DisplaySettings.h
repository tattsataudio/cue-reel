#pragma once

#include <juce_data_structures/juce_data_structures.h>

namespace cuereel
{

/** ValueTree-backed persisted display/playback preferences: the configurable frame rate used
    to derive a frame number from timeline seconds, whether the timecode/frame overlay is shown
    at all, and whether the video's audio track is muted. Independent of ClipTimeline (a clip's
    own probed frameRateFps is unrelated - this is a user-facing setting, not a property of any
    clip), but follows the same ValueTree-backed model pattern so it round-trips through
    PluginProcessor's state XML the same way.

    Not real-time safe to mutate (juce::ValueTree allocates) - only ever touched from the
    message thread. isAudioMuted() is the persisted source of truth for the mute UI toggle, but
    the audio thread must never read it directly (see VideoEngine's own audioMuted atomic,
    which PluginProcessor keeps mirrored to this value on every UI toggle and on project load -
    same "ValueTree is message-thread-only, audio thread reads an atomic mirror" split as
    ClipTimeline/VideoEngine).
*/
class DisplaySettings
{
public:
    DisplaySettings();

    double getFrameRateFps() const;
    void setFrameRateFps(double fps);

    bool isTimecodeOverlayEnabled() const;
    void setTimecodeOverlayEnabled(bool enabled);

    bool isAudioMuted() const;
    void setAudioMuted(bool muted);

    /** Direct access for persistence (PluginProcessor XML round-trip). */
    juce::ValueTree& getState() { return state; }
    const juce::ValueTree& getState() const { return state; }
    void replaceState(const juce::ValueTree& newState);

    static const juce::Identifier ID_DISPLAY_SETTINGS;
    static const juce::Identifier PROP_FRAME_RATE;
    static const juce::Identifier PROP_TIMECODE_ENABLED;
    static const juce::Identifier PROP_AUDIO_MUTED;

    static constexpr double kDefaultFrameRateFps = 30.0;

private:
    juce::ValueTree state;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DisplaySettings)
};

} // namespace cuereel
