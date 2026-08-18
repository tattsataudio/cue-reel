#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../VideoEngine/VideoEngine.h"

namespace cuereel
{

/** Thin transparent overlay drawn on top of the ruler + clip strip, inside the same
    horizontally-scrolling content component as both, so it stays aligned with them as the
    editor scrolls. Shows a vertical line + handle at the current playback position, so the
    user can see where the audio/video is playing relative to the clips while editing.

    Polls VideoEngine::getCurrentPlayheadSeconds() on a juce::Timer, the same pattern
    VideoFrameComponent uses for the decoded video frame - this is message-thread-only polling
    of an atomic the audio thread already writes every block, not a new cross-thread channel.
*/
class PlayheadOverlayComponent final : public juce::Component, private juce::Timer
{
public:
    explicit PlayheadOverlayComponent(VideoEngine& engineIn);
    ~PlayheadOverlayComponent() override;

    /** Must match FilmstripComponent/TimeRulerComponent's current zoom so the playhead lines
        up with the same timestamps. */
    void setPixelsPerSecond(double pixelsPerSecondIn);

    void paint(juce::Graphics&) override;

private:
    void timerCallback() override;

    VideoEngine& engine;
    double pixelsPerSecond = 40.0;
    double playheadSeconds = -1.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PlayheadOverlayComponent)
};

} // namespace cuereel
