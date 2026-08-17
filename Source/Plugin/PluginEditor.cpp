#include "PluginEditor.h"

namespace vidvst
{

VidVSTAudioProcessorEditor::VidVSTAudioProcessorEditor(VidVSTAudioProcessor& processorIn)
    : AudioProcessorEditor(&processorIn),
      playerView(processorIn.getVideoEngine(), processorIn.getClipTimeline(), processorIn.getEditCommands(),
                 processorIn.getDisplaySettings())
{
    setLookAndFeel(&lookAndFeel);

    addAndMakeVisible(playerView);

    setResizable(true, true);
    setResizeLimits(400, 300, 1920, 1200);
    setSize(800, 500);
}

VidVSTAudioProcessorEditor::~VidVSTAudioProcessorEditor()
{
    setLookAndFeel(nullptr);
}

void VidVSTAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(getLookAndFeel().findColour(juce::ResizableWindow::backgroundColourId));
}

void VidVSTAudioProcessorEditor::resized()
{
    playerView.setBounds(getLocalBounds());
}

} // namespace vidvst
