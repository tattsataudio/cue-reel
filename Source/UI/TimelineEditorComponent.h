#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "ClipStripComponent.h"
#include "TimeRulerComponent.h"
#include "PlayheadOverlayComponent.h"
#include "VideoFrameComponent.h"
#include "../EditModel/ClipTimeline.h"
#include "../EditModel/EditCommands.h"
#include "../VideoEngine/VideoEngine.h"
#include "../VideoEngine/ThumbnailGenerator.h"

namespace vidvst
{

/** The multi-clip sequential timeline editor ("mini NLE"). Hosts a live VideoFrameComponent
    preview, a TimeRulerComponent, and a ClipStripComponent filmstrip (drag edges to trim, drag
    body to reorder, click to select, Delete to remove) with a PlayheadOverlayComponent drawn
    over the ruler+strip showing where playback currently is - the ruler, strip, and overlay are
    stacked inside a single horizontally-scrolling Viewport so all three scroll in sync. Also
    has zoom in/out buttons, an "Add Clip..." button that opens a juce::FileChooser to append a
    new clip, and a "Done" button. Mutates ClipTimeline only via EditCommands - never touches
    VideoEngine/VideoDecoder decode internals directly. Owns the ThumbnailGenerator used for the
    strip's preview thumbnails.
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
    void addClipFromFile(const juce::File& file);
    void zoomIn();
    void zoomOut();

    /** The strip content's width is driven by total (trimmed) duration at the current zoom
        (pixelsPerSecond), plus a trailing buffer so there's always room to scroll past the
        last clip. Lays out the ruler, clip strip, and playhead overlay within stripContent and
        syncs all three to the current zoom. Must run before
        clipStrip.rebuildFromModel()/notifyModelPropertyChanged(), which read the strip's
        current width. */
    void updateStripLayout();

    // juce::ValueTree::Listener
    void valueTreeChildAdded(juce::ValueTree&, juce::ValueTree&) override { updateStripLayout(); clipStrip.rebuildFromModel(); }
    void valueTreeChildRemoved(juce::ValueTree&, juce::ValueTree&, int) override { updateStripLayout(); clipStrip.rebuildFromModel(); }
    void valueTreeChildOrderChanged(juce::ValueTree&, int, int) override { updateStripLayout(); clipStrip.rebuildFromModel(); }
    void valueTreePropertyChanged(juce::ValueTree&, const juce::Identifier&) override { updateStripLayout(); clipStrip.notifyModelPropertyChanged(); }

    ClipTimeline& timeline;
    EditCommands& editCommands;
    VideoEngine& engine;

    ThumbnailGenerator thumbnailGenerator;

    VideoFrameComponent videoPreview;

    juce::TextButton doneButton { "Done" };
    juce::TextButton addClipButton { "Add Clip..." };
    juce::TextButton zoomInButton { "+" };
    juce::TextButton zoomOutButton { juce::CharPointer_UTF8("\xe2\x88\x92") }; // minus sign

    juce::Viewport stripViewport;
    juce::Component stripContent; // holds ruler + clipStrip + playheadOverlay, scrolls as one unit
    TimeRulerComponent ruler;
    ClipStripComponent clipStrip;
    PlayheadOverlayComponent playheadOverlay; // added last so it paints on top of ruler+strip

    double pixelsPerSecond = kDefaultPixelsPerSecond;

    std::unique_ptr<juce::FileChooser> fileChooser;

    static constexpr double kDefaultPixelsPerSecond = 40.0;
    static constexpr double kMinPixelsPerSecond = 5.0;
    static constexpr double kMaxPixelsPerSecond = 400.0;
    static constexpr double kZoomFactor = 1.25;
    static constexpr int kStripHeight = 96;
    static constexpr int kVideoPreviewHeight = 180;

    // Extra always-scrollable space kept past the rightmost clip, so there's room to scroll
    // over and drop a newly-added clip near the right edge instead of it landing right at the
    // scroll limit. At least a full viewport's width, and at least this many seconds' worth.
    static constexpr double kTrailingBufferSeconds = 30.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TimelineEditorComponent)
};

} // namespace vidvst
