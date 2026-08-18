#include "PluginEditor.h"
#include <cmath>

namespace cuereel
{

CueReelAudioProcessorEditor::CueReelAudioProcessorEditor(CueReelAudioProcessor& processorIn)
    : AudioProcessorEditor(&processorIn),
      playerView(processorIn.getVideoEngine(), processorIn.getClipTimeline(), processorIn.getEditCommands(),
                 processorIn.getDisplaySettings())
{
    setLookAndFeel(&lookAndFeel);

    addAndMakeVisible(playerView);

    setResizable(true, true);
    setResizeLimits(400, 300, 1920, 1200);
    setSize(800, 500);

    // Resize the window to fit the loaded video's aspect ratio, keeping the current width and
    // growing/shrinking only the height (the toolbar strip's height isn't part of the video
    // area, so it's added back on top rather than folded into the ratio). Fires once when a
    // video first produces a decoded frame, and again if a different video (different
    // dimensions) is selected. Manual resizing after that is still free (see setResizeLimits
    // above) rather than locked to this ratio, since the fixed toolbar height means the
    // window's overall width/height ratio isn't constant as it's resized.
    playerView.onVideoAspectRatioChanged = [this](int videoWidth, int videoHeight)
    {
        if (videoWidth <= 0 || videoHeight <= 0)
            return;

        const double aspectRatio = static_cast<double>(videoWidth) / static_cast<double>(videoHeight);
        const int videoAreaHeight = static_cast<int>(std::round(getWidth() / aspectRatio));
        setSize(getWidth(), videoAreaHeight + PlayerView::kTopBarHeightPx);
    };
}

CueReelAudioProcessorEditor::~CueReelAudioProcessorEditor()
{
    setLookAndFeel(nullptr);
}

void CueReelAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(getLookAndFeel().findColour(juce::ResizableWindow::backgroundColourId));
}

void CueReelAudioProcessorEditor::resized()
{
    playerView.setBounds(getLocalBounds());
}

} // namespace cuereel
