#pragma once

#include <juce_graphics/juce_graphics.h>

namespace cuereel
{

/** A single decoded, presentation-ready video frame. Written by the decode thread,
    read by the message thread via FrameCache::getLatestVideoFrame(). juce::Image is
    internally reference-counted, so copying this struct is cheap. */
struct VideoFramePayload
{
    juce::Image image;
    double presentationTimeSeconds = 0.0;
    bool isValid() const { return image.isValid(); }
};

} // namespace cuereel
