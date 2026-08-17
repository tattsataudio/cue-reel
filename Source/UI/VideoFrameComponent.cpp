#include "VideoFrameComponent.h"

namespace vidvst
{

VideoFrameComponent::VideoFrameComponent(VideoEngine& engineIn) : engine(engineIn)
{
    startTimerHz(30);
}

VideoFrameComponent::~VideoFrameComponent()
{
    stopTimer();
}

void VideoFrameComponent::timerCallback()
{
    auto frame = engine.getCurrentVideoFrame();
    if (frame.isValid())
    {
        currentFrame = frame.image;
        repaint();
    }
}

void VideoFrameComponent::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colours::black);

    if (! currentFrame.isValid())
    {
        g.setColour(juce::Colours::grey);
        g.drawText("No video loaded", getLocalBounds(), juce::Justification::centred);
        return;
    }

    g.drawImage(currentFrame, getLocalBounds().toFloat(), juce::RectanglePlacement::centred);
}

} // namespace vidvst
