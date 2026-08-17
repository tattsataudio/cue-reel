#include "TimeRulerComponent.h"
#include "FilmstripLayout.h"
#include <cmath>

namespace vidvst
{

void TimeRulerComponent::setTimeRange(double pixelsPerSecondIn, double totalDurationSecondsIn)
{
    pixelsPerSecond = pixelsPerSecondIn;
    totalDurationSeconds = totalDurationSecondsIn;
    repaint();
}

juce::String TimeRulerComponent::formatTimestamp(double seconds)
{
    const bool showSubSecond = seconds - std::floor(seconds) > 1.0e-6 && seconds < 60.0;
    const int totalWholeSeconds = static_cast<int>(std::floor(seconds));
    const int minutes = totalWholeSeconds / 60;
    const int secs = totalWholeSeconds % 60;

    if (showSubSecond)
        return juce::String(seconds, 1) + "s";

    return juce::String::formatted("%d:%02d", minutes, secs);
}

void TimeRulerComponent::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xff222226));

    g.setColour(juce::Colours::grey.withAlpha(0.4f));
    g.drawLine(0.0f, static_cast<float>(getHeight()) - 0.5f, static_cast<float>(getWidth()),
               static_cast<float>(getHeight()) - 0.5f);

    if (pixelsPerSecond <= 0.0)
        return;

    const double interval = FilmstripLayout::chooseGridIntervalSeconds(pixelsPerSecond);
    const double rangeEnd = juce::jmax(totalDurationSeconds, static_cast<double>(getWidth()) / pixelsPerSecond);

    g.setFont(juce::Font(juce::FontOptions(11.0f)));

    int tickIndex = 0;
    for (double t = 0.0; t <= rangeEnd + interval; t += interval, ++tickIndex)
    {
        const int x = static_cast<int>(std::round(t * pixelsPerSecond));
        if (x > getWidth())
            break;

        const bool isMajor = (tickIndex % 5) == 0;
        g.setColour(juce::Colours::grey.withAlpha(isMajor ? 0.9f : 0.5f));
        g.drawVerticalLine(x, static_cast<float>(getHeight()) - (isMajor ? 10.0f : 6.0f),
                            static_cast<float>(getHeight()));

        if (isMajor)
        {
            g.setColour(juce::Colours::lightgrey);
            g.drawText(formatTimestamp(t), x + 3, 0, 80, getHeight() - 10, juce::Justification::centredLeft);
        }
    }
}

} // namespace vidvst
