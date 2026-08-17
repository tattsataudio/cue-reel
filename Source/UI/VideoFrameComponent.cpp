#include "VideoFrameComponent.h"
#include "Theme.h"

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
    else if (currentFrame.isValid())
    {
        // The engine has nothing to show right now (e.g. a gap between/before clips on the
        // timeline) - clear the stale frame instead of leaving the last displayed image frozen
        // on screen; paint() already renders black (plus a status label) for an invalid frame.
        currentFrame = juce::Image();
        repaint();
    }
}

void VideoFrameComponent::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colours::black);

    if (! currentFrame.isValid())
    {
        g.setColour(Theme::textMuted);
        g.setFont(Theme::uiFont(14.0f));
        g.drawText("No video loaded", getLocalBounds(), juce::Justification::centred);
    }
    else
    {
        g.drawImage(currentFrame, getLocalBounds().toFloat(), juce::RectanglePlacement::centred);
    }

    paintWatermark(g);
}

void VideoFrameComponent::paintWatermark(juce::Graphics& g) const
{
    const auto watermarkBounds = getLocalBounds().reduced(8).removeFromTop(20).removeFromLeft(160);

    g.setColour(Theme::textSecondary.withAlpha(0.7f));
    g.setFont(Theme::uiFont(13.0f, true));
    g.drawText("Tattsat Audio", watermarkBounds, juce::Justification::centredLeft);
}

} // namespace vidvst
