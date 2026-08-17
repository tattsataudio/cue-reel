#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "VideoFrameComponent.h"
#include "TransportOverlay.h"
#include "FilmstripPanel.h"
#include "../VideoEngine/VideoEngine.h"
#include "../EditModel/ClipTimeline.h"
#include "../EditModel/EditCommands.h"
#include "../EditModel/DisplaySettings.h"

namespace vidvst
{

/** The plugin's default (and only) view: the video frame at the current playhead position,
    filling the available area, with a top-right "Edit" button that toggles a FilmstripPanel
    in/out along the bottom - there is no separate full-screen edit mode, the video frame stays
    visible the whole time. A "settings" (gear) button opens a menu for the configurable
    timecode/frame-number overlay (DisplaySettings). */
class PlayerView final : public juce::Component
{
public:
    PlayerView(VideoEngine& engineIn, ClipTimeline& timelineIn, EditCommands& editCommandsIn,
               DisplaySettings& displaySettingsIn);

    void resized() override;

private:
    void toggleFilmstrip();
    void showSettingsMenu();

    VideoEngine& engine;
    DisplaySettings& displaySettings;

    VideoFrameComponent videoFrame;
    TransportOverlay transportOverlay;
    FilmstripPanel filmstripPanel;

    juce::TextButton editButton { "Edit" };
    juce::TextButton settingsButton { juce::CharPointer_UTF8("\xe2\x9a\x99") }; // gear icon (unicode U+2699)

    bool filmstripVisible = false;

    static constexpr int kTopBarHeightPx = 32;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PlayerView)
};

} // namespace vidvst
