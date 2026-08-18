#pragma once

#include <juce_graphics/juce_graphics.h>
#include "Fonts.h"

namespace cuereel::Theme
{

// Core surfaces - darkest to lightest, matching the "dark chrome" look of most rack-style
// audio plugins rather than JUCE's default light-grey LookAndFeel_V4 palette.
inline const juce::Colour windowBackground   { 0xff141417 };
inline const juce::Colour panelBackground    { 0xff1c1c21 };
inline const juce::Colour panelBackgroundAlt { 0xff242429 };
inline const juce::Colour strokeSubtle       { 0xff2f2f36 };

// Brand / accent - off-white, used sparingly for the active/toggled state and small brand
// marks so it reads as a deliberate accent rather than noise. Kept a shade warmer/darker than
// textPrimary so the two stay visually distinct (a toggled control shouldn't look identical to
// plain body text).
inline const juce::Colour accent     { 0xffe8e3d6 };
inline const juce::Colour accentDim  { 0xff8c8879 };
inline const juce::Colour accentText { 0xff1a1a18 }; // dark text drawn on top of an accent fill

// Text
inline const juce::Colour textPrimary   { 0xfff0f0f2 };
inline const juce::Colour textSecondary { 0xff9a9aa4 };
inline const juce::Colour textMuted     { 0xff5c5c64 };

// Semantic
inline const juce::Colour playhead { 0xffe0463f };
inline const juce::Colour warning  { 0xffe0463f }; // same hue as playhead - "attention" red, used for the active-mute state

/** The interface's typeface throughout - Poppins, embedded (see Fonts.h) rather than assumed
    to be installed on the host. Picks the Bold cut for bold rather than synthesising a fake
    bold from Regular, since a real bold weight renders more cleanly at small toolbar sizes. */
inline juce::Font uiFont(float height, bool bold = false)
{
    return juce::Font(juce::FontOptions(bold ? Fonts::bold() : Fonts::regular()).withHeight(height));
}

/** Deliberately system-monospace, not Poppins - used only by the LCD timecode readout, where
    digits must hold a fixed width frame-to-frame during playback so the display doesn't jitter
    as the digits change; Poppins is not a tabular-figure typeface. */
inline juce::Font monoFont(float height, bool bold = false)
{
    return juce::Font(juce::FontOptions(juce::Font::getDefaultMonospacedFontName(), height,
                                         bold ? juce::Font::bold : juce::Font::plain));
}

} // namespace cuereel::Theme
