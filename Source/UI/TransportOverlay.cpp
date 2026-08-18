#include "TransportOverlay.h"
#include "Theme.h"

namespace cuereel
{

TransportOverlay::TransportOverlay()
{
    setInterceptsMouseClicks(false, false);
    startTimerHz(15);
}

void TransportOverlay::timerCallback()
{
    repaint();
}

void TransportOverlay::paint(juce::Graphics& g)
{
    if (isEnabled && ! isEnabled())
        return;

    const double seconds = getTimelineSeconds ? getTimelineSeconds() : 0.0;
    const double frameRateFps = getFrameRateFps ? getFrameRateFps() : 30.0;

    const int totalWholeSeconds = static_cast<int>(seconds);
    const int hours = totalWholeSeconds / 3600;
    const int minutes = (totalWholeSeconds / 60) % 60;
    const int secs = totalWholeSeconds % 60;

    // Frame within the current second (not a running total from the start of the timeline) -
    // i.e. the fractional part of `seconds` expressed as a frame index at the configured rate.
    const double fractionalSeconds = seconds - static_cast<double>(totalWholeSeconds);
    int frameInSecond = frameRateFps > 0.0
        ? static_cast<int>(std::floor(fractionalSeconds * frameRateFps + 1e-6))
        : 0;
    frameInSecond = juce::jlimit(0, juce::jmax(0, static_cast<int>(std::ceil(frameRateFps)) - 1), frameInSecond);

    auto text = juce::String::formatted("%02d:%02d:%02d.%02d", hours, minutes, secs, frameInSecond);

    // Styled like a hardware timecode/LCD readout - near-black well, thin border, amber
    // monospace digits - rather than a plain translucent label.
    auto bounds = getLocalBounds().toFloat();

    g.setColour(juce::Colours::black.withAlpha(0.75f));
    g.fillRoundedRectangle(bounds, 3.0f);

    g.setColour(Theme::strokeSubtle);
    g.drawRoundedRectangle(bounds.reduced(0.5f), 3.0f, 1.0f);

    g.setColour(Theme::accent);
    g.setFont(Theme::monoFont(14.0f, true));
    g.drawText(text, getLocalBounds(), juce::Justification::centred);
}

} // namespace cuereel
