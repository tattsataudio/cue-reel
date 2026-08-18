#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "FilmstripComponent.h"
#include "TimeRulerComponent.h"
#include "PlayheadOverlayComponent.h"
#include "../EditModel/ClipTimeline.h"
#include "../EditModel/EditCommands.h"
#include "../VideoEngine/VideoEngine.h"
#include "../VideoEngine/ThumbnailGenerator.h"

namespace cuereel
{

/** The bottom filmstrip panel, toggled in/out of view by PlayerView's Edit button (it does not
    own or duplicate the video preview - PlayerView's VideoFrameComponent stays visible above it
    the whole time, so there's no separate full-screen "edit mode"). Hosts a TimeRulerComponent
    and a read-only FilmstripComponent, with a PlayheadOverlayComponent drawn over the ruler+
    strip showing where playback currently is - the ruler, strip, and overlay are stacked inside
    a single horizontally-scrolling Viewport so all three scroll in sync, and that Viewport
    auto-scrolls to follow the playhead as it moves past the currently visible edge. Also has
    zoom in/out buttons and a button ("Select Video"/"Change Video" - see updateAddClipButtonText)
    that opens a juce::FileChooser and loads the chosen file, replacing whatever video is
    currently loaded - the only mutation this panel (or anything else) makes to ClipTimeline;
    there is only ever one video loaded, and no trim/move/reorder/delete. Owns the
    ThumbnailGenerator used for the strip's preview thumbnails.
*/
class FilmstripPanel final : public juce::Component,
                              private juce::ValueTree::Listener,
                              private juce::Timer
{
public:
    FilmstripPanel(ClipTimeline& timelineIn, EditCommands& editCommandsIn, VideoEngine& engineIn);
    ~FilmstripPanel() override;

    void resized() override;
    void paint(juce::Graphics&) override;

    /** Opens the juce::FileChooser and loads the chosen file, replacing the currently loaded
        video (if any). Public so PlayerView's centre-screen button (shown when no video is
        loaded) can trigger the same flow as this panel's own button. */
    void showAddClipChooser();

    static constexpr int kTopBarHeightPx = 36;
    static constexpr int kStripHeight = 96;
    // Total height PlayerView should reserve at the bottom of its bounds when this panel is
    // shown - top bar (Add Clip/zoom buttons) + ruler + filmstrip.
    static constexpr int kPreferredPanelHeightPx = kTopBarHeightPx + TimeRulerComponent::kHeightPx + kStripHeight;

private:
    void addClipFromFile(const juce::File& file);
    void zoomIn();
    void zoomOut();

    /** "Select Video" when nothing is loaded yet, "Change Video" once a video is loaded (since
        loading again replaces it, not adds to it). */
    void updateAddClipButtonText();

    /** The strip content's width is driven by total (trimmed) duration at the current zoom
        (pixelsPerSecond), plus a trailing buffer so there's always room to scroll past the
        last clip. Lays out the ruler, clip strip, and playhead overlay within stripContent and
        syncs all three to the current zoom. Must run before clipStrip.rebuildFromModel(),
        which reads the strip's current width. */
    void updateStripLayout();

    // juce::Timer - polls the playhead and auto-scrolls stripViewport to keep it in view.
    void timerCallback() override;

    // juce::ValueTree::Listener - addClip is the only mutation possible, so a new child is the
    // only structural change this panel ever needs to react to.
    void valueTreeChildAdded(juce::ValueTree&, juce::ValueTree&) override
    {
        updateStripLayout();
        clipStrip.rebuildFromModel();
        updateAddClipButtonText();
    }

    ClipTimeline& timeline;
    EditCommands& editCommands;
    VideoEngine& engine;

    ThumbnailGenerator thumbnailGenerator;

    juce::TextButton addClipButton { "Select Video" };
    juce::TextButton zoomInButton { "+" };
    juce::TextButton zoomOutButton { juce::CharPointer_UTF8("\xe2\x88\x92") }; // minus sign

    juce::Viewport stripViewport;
    juce::Component stripContent; // holds ruler + clipStrip + playheadOverlay, scrolls as one unit
    TimeRulerComponent ruler;
    FilmstripComponent clipStrip;
    PlayheadOverlayComponent playheadOverlay; // added last so it paints on top of ruler+strip

    double pixelsPerSecond = kDefaultPixelsPerSecond;
    double lastAutoScrollPlayheadSeconds = -1.0;

    std::unique_ptr<juce::FileChooser> fileChooser;

    static constexpr double kDefaultPixelsPerSecond = 40.0;
    static constexpr double kMinPixelsPerSecond = 5.0;
    static constexpr double kMaxPixelsPerSecond = 400.0;
    static constexpr double kZoomFactor = 1.25;

    // Extra always-scrollable space kept past the rightmost clip, so there's room to scroll
    // over and see a newly-added clip near the right edge instead of it landing right at the
    // scroll limit. At least a full viewport's width, and at least this many seconds' worth.
    static constexpr double kTrailingBufferSeconds = 30.0;

    // How far (in px) the auto-scroll keeps the playhead from the viewport's left edge once it
    // has scrolled to follow it, so the playhead doesn't sit flush against the edge.
    static constexpr int kAutoScrollEdgeMarginPx = 40;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(FilmstripPanel)
};

} // namespace cuereel
