#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "VideoFrameComponent.h"
#include "TransportOverlay.h"
#include "../VideoEngine/VideoEngine.h"

namespace vidvst
{

/** The plugin's default view: the video frame at the current playhead position, filling
    the available area, with a top-right "Edit" button that switches to
    TimelineEditorComponent. */
class PlayerView final : public juce::Component
{
public:
    explicit PlayerView(VideoEngine& engineIn);

    void resized() override;

    std::function<void()> onEditButtonClicked;

private:
    VideoFrameComponent videoFrame;
    TransportOverlay transportOverlay;
    juce::TextButton editButton { "Edit" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PlayerView)
};

} // namespace vidvst
