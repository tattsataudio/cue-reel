#include "PluginEditor.h"

namespace vidvst
{

VidVSTAudioProcessorEditor::VidVSTAudioProcessorEditor(VidVSTAudioProcessor& processorIn)
    : AudioProcessorEditor(&processorIn),
      playerView(processorIn.getVideoEngine()),
      timelineEditor(processorIn.getClipTimeline(), processorIn.getEditCommands(), processorIn.getVideoEngine())
{
    addChildComponent(playerView);
    addChildComponent(timelineEditor);

    playerView.onEditButtonClicked = [this] { showTimelineEditor(); };
    timelineEditor.onDoneButtonClicked = [this] { showPlayerView(); };

    setResizable(true, true);
    setResizeLimits(400, 300, 1920, 1200);
    setSize(800, 500);

    showPlayerView();
}

VidVSTAudioProcessorEditor::~VidVSTAudioProcessorEditor() = default;

void VidVSTAudioProcessorEditor::showTimelineEditor()
{
    playerView.setVisible(false);
    timelineEditor.setVisible(true);
}

void VidVSTAudioProcessorEditor::showPlayerView()
{
    timelineEditor.setVisible(false);
    playerView.setVisible(true);
}

void VidVSTAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(getLookAndFeel().findColour(juce::ResizableWindow::backgroundColourId));
}

void VidVSTAudioProcessorEditor::resized()
{
    auto bounds = getLocalBounds();
    playerView.setBounds(bounds);
    timelineEditor.setBounds(bounds);
}

} // namespace vidvst
