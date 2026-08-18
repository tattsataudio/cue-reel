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

namespace cuereel
{

/** The plugin's default (and only) view: a themed toolbar strip above the video frame at the
    current playhead position, filling the rest of the available area. The toolbar's left side
    carries the brand mark ("CUE REEL | TATTSAT AUDIO"); its right side, left to right: a
    frame-rate button (shows the current rate, click for a preset menu), a timecode-overlay
    toggle, a mute toggle, and a "TIMELINE" toggle. TIMELINE is a true toggle (accent-highlighted
    while active, see CueReelLookAndFeel) that shows/hides a FilmstripPanel along the bottom -
    there is no separate full-screen edit mode, the video frame stays visible the whole time.
    None of these are behind a settings menu - each is its own always-visible toolbar control. */
class PlayerView final : public juce::Component,
                          private juce::ValueTree::Listener
{
public:
    PlayerView(VideoEngine& engineIn, ClipTimeline& timelineIn, EditCommands& editCommandsIn,
               DisplaySettings& displaySettingsIn);
    ~PlayerView() override;

    void resized() override;
    void paint(juce::Graphics&) override;

    /** Forwarded from VideoFrameComponent::onVideoSizeKnown - PluginEditor hooks this to resize
        the plugin window to match the loaded video's aspect ratio. */
    std::function<void(int width, int height)> onVideoAspectRatioChanged;

    // Toolbar strip height, needed by PluginEditor when computing the window height that fits
    // the video area at the loaded video's aspect ratio.
    static constexpr int kTopBarHeightPx = 44;

private:
    void toggleFilmstrip();
    void toggleTimecodeOverlay();
    void toggleMute();
    void showFrameRateMenu();
    void updateFrameRateButtonText();
    void updateAddClipButtonVisibility();

    // juce::ValueTree::Listener - addClip is the only mutation possible, so a new child is the
    // only structural change that can take the timeline from empty to non-empty.
    void valueTreeChildAdded(juce::ValueTree&, juce::ValueTree&) override { updateAddClipButtonVisibility(); }

    VideoEngine& engine;
    DisplaySettings& displaySettings;
    ClipTimeline& timeline;

    VideoFrameComponent videoFrame;
    TransportOverlay transportOverlay;
    FilmstripPanel filmstripPanel;

    juce::TextButton timelineButton { "TIMELINE" };
    juce::TextButton frameRateButton;
    IconButton timecodeToggleButton { "Timecode overlay", Icons::drawClock, Theme::accent };
    IconButton muteButton { "Mute", Icons::drawSpeaker, Theme::warning };

    // Shown centred over the video frame only until a video is loaded - once loaded there is
    // no way to unload it (only replace, via the Timeline panel's "Change Video" button), so
    // this button never needs to reappear for the lifetime of this editor instance.
    juce::TextButton addClipButton { "Select Video" };

    bool filmstripVisible = false;

    static constexpr int kBrandLabelLeftPadPx = 14;
    static constexpr int kToolbarRightPaddingPx = 14; // breathing room past the rightmost button
    static constexpr int kIconButtonSizePx = 32; // square - see IconButton
    static constexpr int kFrameRateButtonWidthPx = 68;
    static constexpr int kTimelineButtonWidthPx = 84;
    static constexpr int kToolbarButtonGapPx = 10;
    static constexpr int kAddClipButtonWidthPx = 160;
    static constexpr int kAddClipButtonHeightPx = 40;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PlayerView)
};

} // namespace cuereel
