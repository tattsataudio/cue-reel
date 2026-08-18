#include "TimeRulerComponent.h"
#include "FilmstripLayout.h"
#include "Theme.h"
#include <cmath>

namespace cuereel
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
    g.fillAll(Theme::panelBackgroundAlt);

    g.setColour(Theme::strokeSubtle);
    g.drawLine(0.0f, static_cast<float>(getHeight()) - 0.5f, static_cast<float>(getWidth()),
               static_cast<float>(getHeight()) - 0.5f);

    if (pixelsPerSecond <= 0.0)
        return;

    const double interval = FilmstripLayout::chooseGridIntervalSeconds(pixelsPerSecond);
    const double rangeEnd = juce::jmax(totalDurationSeconds, static_cast<double>(getWidth()) / pixelsPerSecond);

    g.setFont(Theme::uiFont(11.0f));

    int tickIndex = 0;
    for (double t = 0.0; t <= rangeEnd + interval; t += interval, ++tickIndex)
    {
        const int x = static_cast<int>(std::round(t * pixelsPerSecond));
        if (x > getWidth())
            break;

        const bool isMajor = (tickIndex % 5) == 0;
        g.setColour(Theme::textSecondary.withAlpha(isMajor ? 0.9f : 0.5f));
        g.drawVerticalLine(x, static_cast<float>(getHeight()) - (isMajor ? 10.0f : 6.0f),
                            static_cast<float>(getHeight()));

        if (isMajor)
        {
            g.setColour(Theme::textSecondary);
            g.drawText(formatTimestamp(t), x + 3, 0, 80, getHeight() - 10, juce::Justification::centredLeft);
        }
    }
}

} // namespace cuereel
