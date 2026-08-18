#include "IconButton.h"
#include "Theme.h"

namespace cuereel
{

IconButton::IconButton(const juce::String& name, IconPainter iconPainterIn, juce::Colour activeFillColourIn)
    : juce::Button(name), iconPainter(std::move(iconPainterIn)), activeFillColour(activeFillColourIn)
{
}

void IconButton::paintButton(juce::Graphics& g, bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown)
{
    auto bounds = getLocalBounds().toFloat().reduced(0.5f);
    constexpr float cornerSize = 4.0f;

    auto fill = getToggleState() ? activeFillColour : Theme::panelBackgroundAlt;
    if (shouldDrawButtonAsDown)
        fill = fill.brighter(0.15f);
    else if (shouldDrawButtonAsHighlighted)
        fill = fill.brighter(0.08f);

    g.setColour(fill);
    g.fillRoundedRectangle(bounds, cornerSize);

    g.setColour(Theme::strokeSubtle);
    g.drawRoundedRectangle(bounds, cornerSize, 1.0f);

    const auto iconColour = getToggleState() ? Theme::accentText
                                              : (shouldDrawButtonAsHighlighted ? Theme::textPrimary : Theme::textSecondary);
    if (iconPainter)
        iconPainter(g, bounds.reduced(5.0f), iconColour, getToggleState());
}

} // namespace cuereel
