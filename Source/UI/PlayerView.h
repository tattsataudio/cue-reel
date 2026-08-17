#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "VideoFrameComponent.h"
#include "TransportOverlay.h"
#include "FilmstripPanel.h"
#include "IconButton.h"
#include "Icons.h"
#include "Theme.h"
#include "../VideoEngine/VideoEngine.h"
#include "../EditModel/ClipTimeline.h"
#include "../EditModel/EditCommands.h"
#include "../EditModel/DisplaySettings.h"

namespace vidvst
{

/** The plugin's default (and only) view: a themed toolbar strip above the video frame at the
    current playhead position, filling the rest of the available area. Toolbar controls, left
    to right after the brand mark: a frame-rate button (shows the current rate, click for a
    preset menu), a timecode-overlay toggle, a mute toggle, and a "TIMELINE" toggle. TIMELINE is
    a true toggle (accent-highlighted while active, see VidVSTLookAndFeel) that shows/hides a
    FilmstripPanel along the bottom - there is no separate full-screen edit mode, the video
    frame stays visible the whole time. None of these are behind a settings menu - each is its
    own always-visible toolbar control. */
class PlayerView final : public juce::Component
{
public:
    PlayerView(VideoEngine& engineIn, ClipTimeline& timelineIn, EditCommands& editCommandsIn,
               DisplaySettings& displaySettingsIn);

    void resized() override;
    void paint(juce::Graphics&) override;

private:
    void toggleFilmstrip();
    void toggleTimecodeOverlay();
    void toggleMute();
    void showFrameRateMenu();
    void updateFrameRateButtonText();

    VideoEngine& engine;
    DisplaySettings& displaySettings;

    VideoFrameComponent videoFrame;
    TransportOverlay transportOverlay;
    FilmstripPanel filmstripPanel;

    juce::TextButton timelineButton { "TIMELINE" };
    juce::TextButton frameRateButton;
    IconButton timecodeToggleButton { "Timecode overlay", Icons::drawClock, Theme::accent };
    IconButton muteButton { "Mute", Icons::drawSpeaker, Theme::warning };

    bool filmstripVisible = false;

    static constexpr int kTopBarHeightPx = 44;
    static constexpr int kBrandLabelLeftPadPx = 14;
    static constexpr int kToolbarRightPaddingPx = 14; // breathing room past the rightmost button
    static constexpr int kIconButtonSizePx = 32; // square - see IconButton
    static constexpr int kFrameRateButtonWidthPx = 68;
    static constexpr int kTimelineButtonWidthPx = 84;
    static constexpr int kToolbarButtonGapPx = 10;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PlayerView)
};

} // namespace vidvst
