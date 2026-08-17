#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace vidvst
{

/** Paints a time ruler (tick marks + mm:ss/seconds labels) above the ClipStripComponent
    filmstrip, at an adaptive interval (see ClipStripLayout::chooseGridIntervalSeconds) so
    ticks never crowd together regardless of zoom level. Purely a painter - owns no state
    beyond what it needs to draw; the container (TimelineEditorComponent) drives its width to
    match the filmstrip's so both scroll in sync inside the same Viewport.
*/
class TimeRulerComponent final : public juce::Component
{
public:
    TimeRulerComponent() = default;

    /** Sets the current zoom level and the timeline's total (trimmed) duration, and repaints.
        pixelsPerSecondIn must match whatever ClipStripComponent is using so tick marks line
        up with the clips below. */
    void setTimeRange(double pixelsPerSecondIn, double totalDurationSecondsIn);

    void paint(juce::Graphics&) override;

    static constexpr int kHeightPx = 22;

private:
    static juce::String formatTimestamp(double seconds);

    double pixelsPerSecond = 40.0;
    double totalDurationSeconds = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TimeRulerComponent)
};

} // namespace vidvst
