#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../VideoEngine/VideoEngine.h"
#include "../EditModel/ClipTimeline.h"

namespace cuereel
{

/** Displays the latest decoded video frame via a plain juce::Image blit (not OpenGL - see
    CLAUDE.md for why). Polls VideoEngine::getCurrentVideoFrame() on a juce::Timer from the
    message thread; the frame it reads is written by the decode thread through a lock-free
    (SpinLock-guarded) path, so this never blocks on decode. Also draws the loaded video's file
    path as a small watermark along the bottom edge. */
class VideoFrameComponent final : public juce::Component, private juce::Timer
{
public:
    VideoFrameComponent(VideoEngine& engineIn, ClipTimeline& timelineIn);
    ~VideoFrameComponent() override;

    void paint(juce::Graphics&) override;

    /** Fired from the message thread the first time a decoded frame's pixel dimensions are
        seen, and again whenever they change (i.e. a different video was selected). Used by
        PlayerView/PluginEditor to size the plugin window to the loaded video's aspect ratio. */
    std::function<void(int width, int height)> onVideoSizeKnown;

private:
    void timerCallback() override;
    void paintWatermark(juce::Graphics&) const;

    VideoEngine& engine;
    ClipTimeline& timeline;
    juce::Image currentFrame;

    int lastKnownWidth = 0;
    int lastKnownHeight = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VideoFrameComponent)
};

} // namespace cuereel
