#include "PlayheadOverlayComponent.h"
#include "Theme.h"
#include <cmath>

namespace cuereel
{

PlayheadOverlayComponent::PlayheadOverlayComponent(VideoEngine& engineIn) : engine(engineIn)
{
    // Must never intercept mouse input - it sits on top of the (read-only) FilmstripComponent
    // and Viewport, and would otherwise silently swallow scroll/click input meant for them.
    setInterceptsMouseClicks(false, false);
    startTimerHz(30);
}

PlayheadOverlayComponent::~PlayheadOverlayComponent()
{
    stopTimer();
}

void PlayheadOverlayComponent::setPixelsPerSecond(double pixelsPerSecondIn)
{
    pixelsPerSecond = pixelsPerSecondIn;
    repaint();
}

void PlayheadOverlayComponent::timerCallback()
{
    const double current = engine.getCurrentPlayheadSeconds();
    if (std::abs(current - playheadSeconds) > 1.0e-4)
    {
        playheadSeconds = current;
        repaint();
    }
}

void PlayheadOverlayComponent::paint(juce::Graphics& g)
{
    if (playheadSeconds < 0.0 || pixelsPerSecond <= 0.0)
        return;

    const float x = static_cast<float>(playheadSeconds * pixelsPerSecond);
    if (x < 0.0f || x > static_cast<float>(getWidth()))
        return;

    g.setColour(Theme::playhead);
    g.drawLine(x, 0.0f, x, static_cast<float>(getHeight()), 2.0f);

    juce::Path handle;
    handle.addTriangle(x - 5.0f, 0.0f, x + 5.0f, 0.0f, x, 8.0f);
    g.setColour(Theme::playhead);
    g.fillPath(handle);
}

} // namespace cuereel
