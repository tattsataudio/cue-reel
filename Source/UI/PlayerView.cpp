#include "PlayerView.h"
#include <cmath>

namespace cuereel
{

namespace
{
    // Common editorial/broadcast frame rates offered in the preset menu - not exhaustive, just
    // the standard set most users will want without having to type a custom value.
    constexpr double kSelectableFrameRates[] = { 23.976, 24.0, 25.0, 29.97, 30.0, 50.0, 59.94, 60.0 };
    constexpr int kNumSelectableFrameRates = (int) juce::numElementsInArray(kSelectableFrameRates);
}

PlayerView::PlayerView(VideoEngine& engineIn, ClipTimeline& timelineIn, EditCommands& editCommandsIn,
                        DisplaySettings& displaySettingsIn)
    : engine(engineIn), displaySettings(displaySettingsIn), timeline(timelineIn),
      videoFrame(engineIn, timelineIn),
      filmstripPanel(timelineIn, editCommandsIn, engineIn)
{
    timeline.getState().addListener(this);

    addAndMakeVisible(videoFrame);
    videoFrame.onVideoSizeKnown = [this](int width, int height)
    {
        if (onVideoAspectRatioChanged)
            onVideoAspectRatioChanged(width, height);
    };
    addAndMakeVisible(transportOverlay);
    addChildComponent(filmstripPanel); // hidden until Timeline is toggled on

    transportOverlay.getTimelineSeconds = [&engineIn]
    {
        return engineIn.getCurrentVideoFrame().presentationTimeSeconds;
    };
    transportOverlay.getFrameRateFps = [this] { return displaySettings.getFrameRateFps(); };
    transportOverlay.isEnabled = [this] { return displaySettings.isTimecodeOverlayEnabled(); };

    addAndMakeVisible(frameRateButton);
    frameRateButton.onClick = [this] { showFrameRateMenu(); };
    updateFrameRateButtonText();

    addAndMakeVisible(timecodeToggleButton);
    timecodeToggleButton.setToggleState(displaySettings.isTimecodeOverlayEnabled(), juce::dontSendNotification);
    timecodeToggleButton.setTooltip("Show timecode / frame overlay");
    timecodeToggleButton.onClick = [this] { toggleTimecodeOverlay(); };

    addAndMakeVisible(muteButton);
    muteButton.setToggleState(displaySettings.isAudioMuted(), juce::dontSendNotification);
    muteButton.setTooltip("Mute video audio");
    muteButton.onClick = [this] { toggleMute(); };

    addAndMakeVisible(timelineButton);
    timelineButton.onClick = [this] { toggleFilmstrip(); };

    addChildComponent(addClipButton);
    addClipButton.onClick = [this] { filmstripPanel.showAddClipChooser(); };
    updateAddClipButtonVisibility();
}

PlayerView::~PlayerView()
{
    timeline.getState().removeListener(this);
}

void PlayerView::updateAddClipButtonVisibility()
{
    addClipButton.setVisible(timeline.getNumClips() == 0);
}

void PlayerView::toggleFilmstrip()
{
    filmstripVisible = ! filmstripVisible;
    filmstripPanel.setVisible(filmstripVisible);
    timelineButton.setToggleState(filmstripVisible, juce::dontSendNotification);
    resized();
}

void PlayerView::toggleTimecodeOverlay()
{
    const bool newEnabled = ! displaySettings.isTimecodeOverlayEnabled();
    displaySettings.setTimecodeOverlayEnabled(newEnabled);
    timecodeToggleButton.setToggleState(newEnabled, juce::dontSendNotification);
}

void PlayerView::toggleMute()
{
    const bool newMuted = ! displaySettings.isAudioMuted();
    displaySettings.setAudioMuted(newMuted);
    engine.setAudioMuted(newMuted); // mirror into the audio-thread-safe atomic - see VideoEngine::setAudioMuted
    muteButton.setToggleState(newMuted, juce::dontSendNotification);
}

void PlayerView::showFrameRateMenu()
{
    juce::PopupMenu menu;

    // PopupMenu's window is a top-level desktop window, not a child of this component, so it
    // does NOT inherit CueReelLookAndFeel through the normal Component parent-chain lookup the
    // way our buttons do - it falls back to JUCE's global default LookAndFeel unless given one
    // explicitly here. Scoped to this menu instance (not LookAndFeel::setDefaultLookAndFeel,
    // which would be a single process-wide pointer - unsafe if the host has multiple plugin
    // instances open, each owning its own CueReelLookAndFeel).
    menu.setLookAndFeel(&getLookAndFeel());

    const double currentRate = displaySettings.getFrameRateFps();

    for (int i = 0; i < kNumSelectableFrameRates; ++i)
    {
        const double rate = kSelectableFrameRates[i];
        menu.addItem(i + 1, juce::String(rate, 3) + " fps", true, juce::approximatelyEqual(rate, currentRate));
    }

    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(frameRateButton),
        [this](int result)
        {
            if (result < 1 || result > kNumSelectableFrameRates)
                return;

            displaySettings.setFrameRateFps(kSelectableFrameRates[result - 1]);
            updateFrameRateButtonText();
        });
}

void PlayerView::updateFrameRateButtonText()
{
    const double rate = displaySettings.getFrameRateFps();

    // Trim trailing zeros for whole-number rates ("30 FPS" not "30.000 FPS") but keep two
    // decimal places for fractional broadcast rates ("29.97 FPS").
    const juce::String rateText = std::abs(rate - std::round(rate)) < 0.005
        ? juce::String(static_cast<int>(std::round(rate)))
        : juce::String(rate, 2);

    frameRateButton.setButtonText(rateText + " FPS");
}

void PlayerView::resized()
{
    auto bounds = getLocalBounds();

    auto topBar = bounds.removeFromTop(kTopBarHeightPx);
    topBar.removeFromRight(kToolbarRightPaddingPx);

    // Every toolbar button shares the same height (kIconButtonSizePx), sized independently of
    // the toolbar strip's own height and centred within it, so the icon buttons (square) and
    // text buttons (wider than tall) all line up along a common row instead of the text
    // buttons looking shorter.
    const auto placeButton = [&topBar](juce::Component& c, int width)
    {
        auto slot = topBar.removeFromRight(width);
        c.setBounds(slot.withSizeKeepingCentre(width, kIconButtonSizePx));
    };

    placeButton(timelineButton, kTimelineButtonWidthPx);
    topBar.removeFromRight(kToolbarButtonGapPx);
    placeButton(muteButton, kIconButtonSizePx);
    topBar.removeFromRight(kToolbarButtonGapPx);
    placeButton(timecodeToggleButton, kIconButtonSizePx);
    topBar.removeFromRight(kToolbarButtonGapPx);
    placeButton(frameRateButton, kFrameRateButtonWidthPx);

    if (filmstripVisible)
        filmstripPanel.setBounds(bounds.removeFromBottom(FilmstripPanel::kPreferredPanelHeightPx));

    videoFrame.setBounds(bounds);
    addClipButton.setBounds(bounds.withSizeKeepingCentre(kAddClipButtonWidthPx, kAddClipButtonHeightPx));

    transportOverlay.setBounds(bounds.removeFromBottom(28).removeFromLeft(150).reduced(4));
}

void PlayerView::paint(juce::Graphics& g)
{
    g.fillAll(Theme::windowBackground);

    auto topBar = getLocalBounds().removeFromTop(kTopBarHeightPx);

    g.setColour(Theme::panelBackground);
    g.fillRect(topBar);
    g.setColour(Theme::strokeSubtle);
    g.drawLine(0.0f, static_cast<float>(topBar.getBottom()) - 0.5f, static_cast<float>(topBar.getWidth()),
               static_cast<float>(topBar.getBottom()) - 0.5f);

    auto brandArea = topBar.withTrimmedLeft(kBrandLabelLeftPadPx);

    const auto brandFont = Theme::uiFont(14.0f, true);
    const juce::String brandText("CUE REEL");
    const int brandTextWidth = brandFont.getStringWidth(brandText);

    g.setColour(Theme::accent);
    g.setFont(brandFont);
    g.drawText(brandText, brandArea.removeFromLeft(brandTextWidth), juce::Justification::centredLeft, true);

    g.setColour(Theme::textSecondary);
    g.setFont(Theme::uiFont(13.0f));
    g.drawText(" | TATTSAT AUDIO", brandArea, juce::Justification::centredLeft, true);
}

} // namespace cuereel
