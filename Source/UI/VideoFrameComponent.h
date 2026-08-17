#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../VideoEngine/VideoEngine.h"

namespace vidvst
{

/** Displays the latest decoded video frame via a plain juce::Image blit (not OpenGL - see
    CLAUDE.md for why). Polls VideoEngine::getCurrentVideoFrame() on a juce::Timer from the
    message thread; the frame it reads is written by the decode thread through a lock-free
    (SpinLock-guarded) path, so this never blocks on decode. */
class VideoFrameComponent final : public juce::Component, private juce::Timer
{
public:
    explicit VideoFrameComponent(VideoEngine& engineIn);
    ~VideoFrameComponent() override;

    void paint(juce::Graphics&) override;

private:
    void timerCallback() override;
    void paintWatermark(juce::Graphics&) const;

    VideoEngine& engine;
    juce::Image currentFrame;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VideoFrameComponent)
};

} // namespace vidvst
