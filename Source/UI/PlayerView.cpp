#include "PlayerView.h"

namespace vidvst
{

namespace
{
    // Common editorial/broadcast frame rates offered in the settings menu - not exhaustive,
    // just the standard set most users will want without having to type a custom value.
    constexpr double kSelectableFrameRates[] = { 23.976, 24.0, 25.0, 29.97, 30.0, 50.0, 59.94, 60.0 };
    constexpr int kNumSelectableFrameRates = (int) juce::numElementsInArray(kSelectableFrameRates);
}

PlayerView::PlayerView(VideoEngine& engineIn, ClipTimeline& timelineIn, EditCommands& editCommandsIn,
                        DisplaySettings& displaySettingsIn)
    : engine(engineIn), displaySettings(displaySettingsIn),
      videoFrame(engineIn),
      filmstripPanel(timelineIn, editCommandsIn, engineIn)
{
    addAndMakeVisible(videoFrame);
    addAndMakeVisible(transportOverlay);
    addChildComponent(filmstripPanel); // hidden until Edit is toggled on

    transportOverlay.getTimelineSeconds = [&engineIn]
    {
        return engineIn.getCurrentVideoFrame().presentationTimeSeconds;
    };
    transportOverlay.getFrameRateFps = [this] { return displaySettings.getFrameRateFps(); };
    transportOverlay.isEnabled = [this] { return displaySettings.isTimecodeOverlayEnabled(); };

    addAndMakeVisible(editButton);
    editButton.onClick = [this] { toggleFilmstrip(); };

    addAndMakeVisible(settingsButton);
    settingsButton.onClick = [this] { showSettingsMenu(); };
}

void PlayerView::toggleFilmstrip()
{
    filmstripVisible = ! filmstripVisible;
    filmstripPanel.setVisible(filmstripVisible);
    editButton.setButtonText(filmstripVisible ? "Done" : "Edit");
    resized();
}

void PlayerView::showSettingsMenu()
{
    juce::PopupMenu frameRateMenu;
    const double currentRate = displaySettings.getFrameRateFps();

    for (int i = 0; i < kNumSelectableFrameRates; ++i)
    {
        const double rate = kSelectableFrameRates[i];
        frameRateMenu.addItem(i + 1, juce::String(rate, 3) + " fps", true,
                               juce::approximatelyEqual(rate, currentRate));
    }

    juce::PopupMenu mainMenu;
    mainMenu.addItem(kNumSelectableFrameRates + 1, "Show Timecode / Frame Overlay", true,
                      displaySettings.isTimecodeOverlayEnabled());
    mainMenu.addSubMenu("Frame Rate", frameRateMenu);

    mainMenu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(settingsButton),
        [this](int result)
        {
            if (result == 0)
                return;

            if (result == kNumSelectableFrameRates + 1)
            {
                displaySettings.setTimecodeOverlayEnabled(! displaySettings.isTimecodeOverlayEnabled());
            }
            else if (result >= 1 && result <= kNumSelectableFrameRates)
            {
                displaySettings.setFrameRateFps(kSelectableFrameRates[result - 1]);
            }
        });
}

void PlayerView::resized()
{
    auto bounds = getLocalBounds();

    if (filmstripVisible)
        filmstripPanel.setBounds(bounds.removeFromBottom(FilmstripPanel::kPreferredPanelHeightPx));

    videoFrame.setBounds(bounds);

    auto topBar = bounds.removeFromTop(kTopBarHeightPx);
    editButton.setBounds(topBar.removeFromRight(80).reduced(4));
    settingsButton.setBounds(topBar.removeFromRight(32).reduced(4));

    transportOverlay.setBounds(bounds.removeFromBottom(28).removeFromLeft(140).reduced(4));
}

} // namespace vidvst
