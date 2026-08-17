#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../EditModel/ClipTimeline.h"
#include "../EditModel/EditCommands.h"
#include "../VideoEngine/VideoEngine.h"

namespace vidvst
{

/** The multi-clip sequential timeline editor ("mini NLE"). Lists clips in playback order;
    each row exposes trim in/out points, reorder (up/down), and remove. An "Add Clip"
    button opens a juce::FileChooser to append a new clip. Mutates ClipTimeline only via
    EditCommands - never touches VideoEngine/VideoDecoder decode internals directly.
*/
class TimelineEditorComponent final : public juce::Component,
                                       private juce::ValueTree::Listener
{
public:
    TimelineEditorComponent(ClipTimeline& timelineIn, EditCommands& editCommandsIn, VideoEngine& engineIn);
    ~TimelineEditorComponent() override;

    void resized() override;
    void paint(juce::Graphics&) override;

    std::function<void()> onDoneButtonClicked;

private:
    class ClipRow;

    void rebuildRows();
    void addClipFromFile(const juce::File& file);

    // juce::ValueTree::Listener
    void valueTreeChildAdded(juce::ValueTree&, juce::ValueTree&) override { rebuildRows(); }
    void valueTreeChildRemoved(juce::ValueTree&, juce::ValueTree&, int) override { rebuildRows(); }
    void valueTreeChildOrderChanged(juce::ValueTree&, int, int) override { rebuildRows(); }
    void valueTreePropertyChanged(juce::ValueTree&, const juce::Identifier&) override { repaint(); }

    ClipTimeline& timeline;
    EditCommands& editCommands;
    VideoEngine& engine;

    juce::TextButton doneButton { "Done" };
    juce::TextButton addClipButton { "Add Clip..." };
    juce::Viewport rowsViewport;
    juce::Component rowsContainer;
    juce::OwnedArray<ClipRow> rows;

    std::unique_ptr<juce::FileChooser> fileChooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TimelineEditorComponent)
};

} // namespace vidvst
