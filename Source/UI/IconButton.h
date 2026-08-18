#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>

namespace cuereel
{

/** A themed, toggle-capable icon-only button - the toolbar's alternative to juce::TextButton
    for controls better represented by a small vector glyph (see Icons.h) than a text label.
    Paints its own background rather than going through CueReelLookAndFeel::drawButtonBackground,
    so each instance can pick its own "active" fill colour (e.g. the brand accent for a plain
    on/off toggle, a warning red for the mute button) instead of always using the shared
    accent. */
class IconButton final : public juce::Button
{
public:
    using IconPainter = std::function<void(juce::Graphics&, juce::Rectangle<float> iconBounds,
                                            juce::Colour colour, bool toggledOn)>;

    IconButton(const juce::String& name, IconPainter iconPainterIn, juce::Colour activeFillColourIn);

    void paintButton(juce::Graphics&, bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;

private:
    IconPainter iconPainter;
    juce::Colour activeFillColour;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(IconButton)
};

} // namespace cuereel
