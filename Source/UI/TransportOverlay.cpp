#include "TransportOverlay.h"

namespace vidvst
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
    const double seconds = getTimelineSeconds ? getTimelineSeconds() : 0.0;

    const int minutes = static_cast<int>(seconds) / 60;
    const double remainingSeconds = seconds - minutes * 60;

    auto text = juce::String::formatted("%02d:%06.3f", minutes, remainingSeconds);

    g.setColour(juce::Colours::black.withAlpha(0.6f));
    g.fillRoundedRectangle(getLocalBounds().toFloat(), 4.0f);

    g.setColour(juce::Colours::white);
    g.setFont(juce::FontOptions(14.0f));
    g.drawText(text, getLocalBounds(), juce::Justification::centred);
}

} // namespace vidvst
