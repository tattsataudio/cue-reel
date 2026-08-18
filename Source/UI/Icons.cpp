#include "Icons.h"

namespace cuereel::Icons
{

void drawClock(juce::Graphics& g, juce::Rectangle<float> bounds, juce::Colour colour, bool /*toggledOn*/)
{
    const float size = juce::jmin(bounds.getWidth(), bounds.getHeight());
    const auto b = bounds.withSizeKeepingCentre(size, size);
    const auto centre = b.getCentre();

    g.setColour(colour);
    g.drawEllipse(b, 1.5f);

    // Hour + minute hands, fixed at a recognisable "ten past ten" angle.
    g.drawLine(centre.x, centre.y, centre.x, b.getY() + size * 0.26f, 1.5f);
    g.drawLine(centre.x, centre.y, centre.x + size * 0.24f, centre.y - size * 0.06f, 1.5f);
    g.fillEllipse(juce::Rectangle<float>(2.2f, 2.2f).withCentre(centre));
}

void drawSpeaker(juce::Graphics& g, juce::Rectangle<float> bounds, juce::Colour colour, bool muted)
{
    const float w = bounds.getWidth();
    const float h = bounds.getHeight();
    const float x = bounds.getX();
    const float y = bounds.getY();

    // Coordinates below are in a 24x24 reference grid (the classic "speaker" glyph silhouette),
    // mapped into the actual icon bounds - this is the same shape/proportions used by most
    // icon sets (e.g. Feather's volume-2/volume-x), just hand-reproduced as a juce::Path
    // instead of an imported SVG.
    const auto map = [&](float vx, float vy)
    {
        return juce::Point<float>(x + (vx / 24.0f) * w, y + (vy / 24.0f) * h);
    };

    // Body + cone as a single closed polygon, not two separately-filled shapes, so there's no
    // antialiasing seam where they'd otherwise meet.
    juce::Path body;
    body.startNewSubPath(map(11.0f, 5.0f));
    body.lineTo(map(6.0f, 9.0f));
    body.lineTo(map(2.0f, 9.0f));
    body.lineTo(map(2.0f, 15.0f));
    body.lineTo(map(6.0f, 15.0f));
    body.lineTo(map(11.0f, 19.0f));
    body.closeSubPath();

    g.setColour(colour);
    g.fillPath(body);

    const float strokeWidth = juce::jmax(1.4f, w * 0.09f);
    const juce::PathStrokeType stroke(strokeWidth, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);

    if (muted)
    {
        juce::Path cross;
        cross.startNewSubPath(map(23.0f, 9.0f));
        cross.lineTo(map(16.0f, 15.5f));
        cross.startNewSubPath(map(16.0f, 9.0f));
        cross.lineTo(map(23.0f, 15.5f));
        g.strokePath(cross, stroke);
    }
    else
    {
        // Two nested sound-wave curves to the right of the cone.
        juce::Path waveInner;
        waveInner.startNewSubPath(map(15.0f, 8.5f));
        waveInner.quadraticTo(map(19.0f, 12.0f), map(15.0f, 15.5f));

        juce::Path waveOuter;
        waveOuter.startNewSubPath(map(18.0f, 5.0f));
        waveOuter.quadraticTo(map(23.5f, 12.0f), map(18.0f, 19.0f));

        g.strokePath(waveInner, stroke);
        g.strokePath(waveOuter, stroke);
    }
}

} // namespace cuereel::Icons
