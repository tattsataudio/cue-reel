#pragma once

#include <juce_graphics/juce_graphics.h>

namespace cuereel::Fonts
{

/** Poppins, embedded via BinaryData (see CMakeLists.txt's juce_add_binary_data(CueReelFonts...))
    rather than relying on it being installed on the host system - a plugin can't assume any
    particular font is present. Each call returns a cached juce::Typeface::Ptr (the underlying
    font data/rasteriser state, loaded once on first use and reused for the process lifetime);
    build a juce::Font from it with juce::FontOptions(typeface).withHeight(...). Message-thread
    only - never call from the audio thread (Typeface loading allocates and isn't wait-free). */
juce::Typeface::Ptr regular();
juce::Typeface::Ptr medium();
juce::Typeface::Ptr semiBold();
juce::Typeface::Ptr bold();

} // namespace cuereel::Fonts
