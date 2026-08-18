#include "CueReelLookAndFeel.h"
#include "Theme.h"

namespace cuereel
{

CueReelLookAndFeel::CueReelLookAndFeel()
{
    setColourScheme(getDarkColourScheme());

    setColour(juce::ResizableWindow::backgroundColourId, Theme::windowBackground);
    setColour(juce::DocumentWindow::backgroundColourId, Theme::windowBackground);

    setColour(juce::TextButton::buttonColourId, Theme::panelBackgroundAlt);
    setColour(juce::TextButton::buttonOnColourId, Theme::accent);
    setColour(juce::TextButton::textColourOffId, Theme::textPrimary);
    setColour(juce::TextButton::textColourOnId, Theme::accentText);

    // Slightly-less-than-fully-opaque so juce::PopupMenu's window takes the semi-transparent
    // window path (see its ctor: setOpaque(findColour(backgroundColourId).isOpaque() || ...))
    // instead of the fully-opaque one - otherwise the corners drawPopupMenuBackground() leaves
    // untouched (outside the rounded rect) would show through as undefined content rather than
    // real transparency. The ~0.4% alpha difference from fully opaque is imperceptible; the
    // actual fill colour drawPopupMenuBackground() paints with is plain Theme::panelBackground.
    setColour(juce::PopupMenu::backgroundColourId, Theme::panelBackground.withAlpha(0.996f));
    setColour(juce::PopupMenu::textColourId, Theme::textPrimary);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, Theme::accent);
    setColour(juce::PopupMenu::highlightedTextColourId, Theme::accentText);

    setColour(juce::ScrollBar::thumbColourId, Theme::accentDim);
    setColour(juce::ScrollBar::trackColourId, Theme::panelBackground);

    setColour(juce::TooltipWindow::backgroundColourId, Theme::panelBackground);
    setColour(juce::TooltipWindow::textColourId, Theme::textPrimary);
    setColour(juce::TooltipWindow::outlineColourId, Theme::strokeSubtle);
}

void CueReelLookAndFeel::drawButtonBackground(juce::Graphics& g, juce::Button& button, const juce::Colour& backgroundColour,
                                              bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown)
{
    auto bounds = button.getLocalBounds().toFloat().reduced(0.5f);
    constexpr float cornerSize = 4.0f;

    auto fill = button.getToggleState() ? Theme::accent : backgroundColour;

    if (shouldDrawButtonAsDown)
        fill = fill.brighter(0.15f);
    else if (shouldDrawButtonAsHighlighted)
        fill = fill.brighter(0.08f);

    g.setColour(fill);
    g.fillRoundedRectangle(bounds, cornerSize);

    g.setColour(Theme::strokeSubtle);
    g.drawRoundedRectangle(bounds, cornerSize, 1.0f);
}

juce::Font CueReelLookAndFeel::getTextButtonFont(juce::TextButton&, int buttonHeight)
{
    return Theme::uiFont(juce::jmin(13.0f, static_cast<float>(buttonHeight) * 0.5f), true);
}

juce::Font CueReelLookAndFeel::getPopupMenuFont()
{
    return Theme::uiFont(14.0f);
}

// juce::PopupMenu::Window calls the WithOptions() variants of these (see juce_PopupMenu.cpp);
// LookAndFeel_V2's default WithOptions() implementations just forward to the plain overrides
// below (LookAndFeel_V4 only overrides the plain drawPopupMenuItem, not either WithOptions
// variant), so overriding the plain ones here is enough - no need to duplicate for WithOptions.

void CueReelLookAndFeel::drawPopupMenuBackground(juce::Graphics& g, int width, int height)
{
    constexpr float cornerSize = 6.0f;
    auto bounds = juce::Rectangle<float>(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height)).reduced(0.5f);

    g.setColour(Theme::panelBackground);
    g.fillRoundedRectangle(bounds, cornerSize);

    g.setColour(Theme::strokeSubtle);
    g.drawRoundedRectangle(bounds, cornerSize, 1.0f);
}

int CueReelLookAndFeel::getPopupMenuBorderSize()
{
    return 6;
}

void CueReelLookAndFeel::drawPopupMenuItem(juce::Graphics& g, const juce::Rectangle<int>& area, bool isSeparator,
                                           bool isActive, bool isHighlighted, bool isTicked, bool hasSubMenu,
                                           const juce::String& text, const juce::String& shortcutKeyText,
                                           const juce::Drawable* icon, const juce::Colour* textColourToUse)
{
    if (isSeparator)
    {
        auto r = area.reduced(10, 0);
        r.removeFromTop(juce::roundToInt((static_cast<float>(r.getHeight()) * 0.5f) - 0.5f));
        g.setColour(Theme::strokeSubtle);
        g.fillRect(r.removeFromTop(1));
        return;
    }

    const bool showAsActiveHighlight = isHighlighted && isActive;

    // Pill-shaped highlight inset within the row, rather than a plain edge-to-edge rectangle.
    if (showAsActiveHighlight)
    {
        g.setColour(Theme::accent);
        g.fillRoundedRectangle(area.reduced(4, 1).toFloat(), 4.0f);
    }

    const auto textColour = textColourToUse != nullptr
        ? *textColourToUse
        : (showAsActiveHighlight ? Theme::accentText : Theme::textPrimary.withMultipliedAlpha(isActive ? 1.0f : 0.4f));

    auto r = area.reduced(juce::jmin(8, area.getWidth() / 20), 0);

    auto font = getPopupMenuFont();
    const float maxFontHeight = static_cast<float>(r.getHeight()) / 1.3f;
    if (font.getHeight() > maxFontHeight)
        font.setHeight(maxFontHeight);
    g.setFont(font);

    auto iconArea = r.removeFromLeft(juce::roundToInt(maxFontHeight)).toFloat();

    if (icon != nullptr)
    {
        icon->drawWithin(g, iconArea, juce::RectanglePlacement::centred | juce::RectanglePlacement::onlyReduceInSize, 1.0f);
        r.removeFromLeft(juce::roundToInt(maxFontHeight * 0.5f));
    }
    else if (isTicked)
    {
        // A dot, not a checkmark - our menus are single-select preset lists (e.g. frame rate),
        // closer to a radio choice than a checkbox.
        g.setColour(showAsActiveHighlight ? Theme::accentText : Theme::accent);
        const float dotSize = iconArea.getWidth() * 0.32f;
        g.fillEllipse(iconArea.withSizeKeepingCentre(dotSize, dotSize));
    }

    if (hasSubMenu)
    {
        const float arrowH = 0.6f * getPopupMenuFont().getAscent();
        const float x = static_cast<float>(r.removeFromRight(static_cast<int>(arrowH)).getX());
        const float halfH = static_cast<float>(r.getCentreY());

        juce::Path arrow;
        arrow.startNewSubPath(x, halfH - arrowH * 0.5f);
        arrow.lineTo(x + arrowH * 0.6f, halfH);
        arrow.lineTo(x, halfH + arrowH * 0.5f);

        g.setColour(textColour);
        g.strokePath(arrow, juce::PathStrokeType(2.0f));
    }

    r.removeFromRight(3);
    g.setColour(textColour);
    g.drawFittedText(text, r, juce::Justification::centredLeft, 1);

    if (shortcutKeyText.isNotEmpty())
    {
        auto shortcutFont = font;
        shortcutFont.setHeight(shortcutFont.getHeight() * 0.75f);
        g.setFont(shortcutFont);
        g.setColour(textColour.withMultipliedAlpha(0.7f));
        g.drawText(shortcutKeyText, r, juce::Justification::centredRight, true);
    }
}

} // namespace cuereel
