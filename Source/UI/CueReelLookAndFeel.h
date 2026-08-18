#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace cuereel
{

/** The plugin's single shared LookAndFeel: a dark, flat, "rack unit" chrome (see Theme.h for
    the palette) instead of JUCE's default light LookAndFeel_V4 styling. Set once on
    CueReelAudioProcessorEditor and left in place for the lifetime of the editor - every
    juce::Component drawn through the standard paint machinery (TextButton, PopupMenu,
    Viewport's scrollbars, ...) picks it up automatically via getLookAndFeel(). Components that
    paint themselves directly (VideoFrameComponent, FilmstripComponent, TimeRulerComponent, ...)
    don't go through this class - they read Theme.h's colours directly instead. */
class CueReelLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    CueReelLookAndFeel();

    void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour& backgroundColour,
                               bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;

    juce::Font getTextButtonFont(juce::TextButton&, int buttonHeight) override;
    juce::Font getPopupMenuFont() override;

    // Dropdown/menu chrome (e.g. PlayerView's frame-rate preset menu) - rounded panel to match
    // the toolbar buttons, a pill-shaped accent highlight instead of a plain highlight
    // rectangle, and a dot instead of the default checkmark for the selected item (this is a
    // single-select preset list, not a checkbox list). WithOptions() call sites (see
    // juce_PopupMenu.cpp) forward to these plain overrides by default - see this class's .cpp
    // comment above the definitions for why only these need overriding.
    void drawPopupMenuBackground(juce::Graphics&, int width, int height) override;
    void drawPopupMenuItem(juce::Graphics&, const juce::Rectangle<int>& area, bool isSeparator, bool isActive,
                            bool isHighlighted, bool isTicked, bool hasSubMenu, const juce::String& text,
                            const juce::String& shortcutKeyText, const juce::Drawable* icon,
                            const juce::Colour* textColourToUse) override;
    int getPopupMenuBorderSize() override;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CueReelLookAndFeel)
};

} // namespace cuereel
