#include "VideoFrameComponent.h"
#include "Theme.h"

namespace cuereel
{

VideoFrameComponent::VideoFrameComponent(VideoEngine& engineIn, ClipTimeline& timelineIn)
    : engine(engineIn), timeline(timelineIn)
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

        const int width = currentFrame.getWidth();
        const int height = currentFrame.getHeight();
        if ((width != lastKnownWidth || height != lastKnownHeight) && width > 0 && height > 0)
        {
            lastKnownWidth = width;
            lastKnownHeight = height;
            if (onVideoSizeKnown)
                onVideoSizeKnown(width, height);
        }
    }
    else if (currentFrame.isValid())
    {
        // The engine has nothing to show right now (e.g. before the first clip's decode has
        // caught up) - clear the stale frame instead of leaving the last displayed image
        // frozen on screen; paint() already renders black (plus a status label) for an
        // invalid frame.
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
    if (timeline.getNumClips() == 0)
        return; // nothing loaded - no file path to show

    const auto watermarkBounds = getLocalBounds().reduced(8).removeFromBottom(20);

    g.setColour(Theme::textSecondary.withAlpha(0.7f));
    g.setFont(Theme::uiFont(12.0f));
    g.drawText(timeline.getClip(0).filePath, watermarkBounds, juce::Justification::centredLeft, true);
}

} // namespace cuereel
