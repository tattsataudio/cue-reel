#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>

namespace vidvst
{

/** Small debugging overlay showing the current timeline position, useful for confirming
    host sync without needing to eyeball the video frame. Not required for the plugin to
    function - purely a diagnostic aid. */
class TransportOverlay final : public juce::Component, private juce::Timer
{
public:
    TransportOverlay();

    std::function<double()> getTimelineSeconds;

    void paint(juce::Graphics&) override;

private:
    void timerCallback() override;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TransportOverlay)
};

} // namespace vidvst
