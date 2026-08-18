#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>

namespace cuereel
{

/** Small overlay showing the current timeline position as a timestamp plus a frame number
    (derived from DisplaySettings' configurable frame rate - not any clip's own probed frame
    rate, since a gap/silence has no clip to ask). Draws nothing when isEnabled returns false,
    so the whole overlay can be toggled off from PlayerView's settings menu. */
class TransportOverlay final : public juce::Component, private juce::Timer
{
public:
    TransportOverlay();

    std::function<double()> getTimelineSeconds;
    std::function<double()> getFrameRateFps;
    std::function<bool()> isEnabled;

    void paint(juce::Graphics&) override;

private:
    void timerCallback() override;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TransportOverlay)
};

} // namespace cuereel
