#pragma once

#include <juce_graphics/juce_graphics.h>

namespace cuereel::Icons
{

/** Hand-drawn vector icons (juce::Path, not raster/SVG assets or an icon font) for toolbar
    IconButtons - kept intentionally simple so they read clearly at small (~24px) button sizes
    and pick up theme colours directly instead of shipping pre-coloured image assets. Signature
    matches IconButton::IconPainter: (Graphics&, icon bounds, draw colour, button's toggle
    state) - the toggle-state flag is only meaningful to drawSpeaker (mute), drawClock ignores
    it. */

void drawClock(juce::Graphics& g, juce::Rectangle<float> bounds, juce::Colour colour, bool toggledOn);
void drawSpeaker(juce::Graphics& g, juce::Rectangle<float> bounds, juce::Colour colour, bool muted);

} // namespace cuereel::Icons
