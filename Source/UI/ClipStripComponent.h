#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "ClipStripLayout.h"
#include "../EditModel/ClipTimeline.h"
#include "../EditModel/EditCommands.h"
#include "../VideoEngine/ThumbnailGenerator.h"
#include <map>
#include <vector>

namespace vidvst
{

/** The Instagram/CapCut-style horizontal filmstrip: one track, clips freely placed at their
    own timelineStartSeconds (see ClipTimeline) rather than packed end-to-end - a clip can
    start with a delay/gap after the previous one, or (if dragged that way) overlap another.
    Left/right edges trim in/out points live (with a live decoded thumbnail preview while
    dragging); dragging a clip's body repositions it anywhere on the timeline; clicking selects
    a clip; Delete/Backspace or the selected clip's "x" affordance removes it. Each clip tiles
    several evenly-spaced decoded frames across its width (a real filmstrip, not one stretched
    thumbnail) so clips are identifiable at a glance, and keeps showing its nearest previously-
    decoded frames while being trimmed/resized rather than going blank until the new exact
    frames finish decoding. Adaptive vertical grid lines (same interval as the ruler above) are
    drawn behind the clips.

    Mutates ClipTimeline only via EditCommands, same as the rest of the editor. Owns no
    threads itself - thumbnail decoding happens on the ThumbnailGenerator it's given, which the
    container (TimelineEditorComponent) owns.
*/
class ClipStripComponent final : public juce::Component
{
public:
    ClipStripComponent(ClipTimeline& timelineIn, EditCommands& editCommandsIn, ThumbnailGenerator& thumbnailGeneratorIn);
    ~ClipStripComponent() override;

    /** Call when the clip count or order changes (ValueTree child added/removed/reordered).
        Recomputes layout, drops stale selection/cache entries, and requests filmstrip frames
        for any clip that doesn't have them cached yet. */
    void rebuildFromModel();

    /** Call when a clip's trim points/position (or other property) change, so the strip's
        layout updates immediately without waiting for a full rebuild. */
    void notifyModelPropertyChanged();

    /** Sets the current zoom level (must match TimeRulerComponent's, so grid lines line up)
        and repaints. Does not by itself re-request filmstrip frames - call
        refreshFilmstripsForZoom() once resized() has applied the new width, since frame count
        per clip depends on on-screen pixel width. */
    void setPixelsPerSecond(double pixelsPerSecondIn);

    /** Call after a zoom change has been applied (component resized to the new width) to
        request any additional filmstrip frames now visible at the new zoom level. Cheap/no-op
        for frames already cached. */
    void refreshFilmstripsForZoom();

    void resized() override;
    void paint(juce::Graphics&) override;

    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override;
    bool keyPressed(const juce::KeyPress& key) override;

private:
    enum class GestureMode { none, trimLeft, trimRight, move };

    void recomputeLayout();
    int findModelIndexAtX(int x) const;
    juce::Rectangle<int> deleteAffordanceBounds(const juce::Rectangle<int>& clipBounds) const;

    /** How many filmstrip tiles a clip of the given on-screen width should show, and at what
        in-clip timestamps (evenly spaced across the clip's trimmed in/out range). */
    static int filmstripFrameCountFor(int clipWidthPx);
    std::vector<double> filmstripTimestampsFor(const ClipTimeline::ClipInfo& info, int clipWidthPx) const;

    void requestFilmstripFramesFor(int modelIndex);
    /** Nearest cached frame (by timestamp) for filePath, or nullptr if none cached yet - used
        so a clip being actively trimmed/resized keeps showing its last-known frames instead of
        blanking out while new exact-match frames are still decoding. */
    const juce::Image* findNearestCachedFrame(const juce::String& filePath, double timestampSeconds) const;
    void handleThumbnailReady(const juce::String& filePath, double timestampSeconds, juce::Image image, bool isLivePreview);
    void updateCursorForPosition(juce::Point<int> position);

    ClipTimeline& timeline;
    EditCommands& editCommands;
    ThumbnailGenerator& thumbnailGenerator;

    int numClips = 0;
    std::vector<juce::Rectangle<int>> layout; // indexed directly by model clip index

    struct CachedFrame
    {
        double timestampSeconds = 0.0;
        juce::Image image;
    };
    // Keyed by file path (not clip index - indices are stable per-clip here, but a clip has no
    // identity beyond its file/position, and two clips can share a file). Each file keeps a
    // small set of decoded frames at various timestamps; paint() picks the nearest one to each
    // desired timestamp rather than requiring an exact match, so trimming/resizing a clip keeps
    // showing its previous frames while fresh ones decode instead of going blank.
    std::map<juce::String, std::vector<CachedFrame>> frameThumbnails;

    double pixelsPerSecond = 40.0;

    GestureMode gestureMode = GestureMode::none;
    int gestureModelIndex = -1;
    int selectedModelIndex = -1;
    bool dragMoved = false; // false until a "move" drag has moved past the click threshold

    int dragStartMouseX = 0;
    double dragStartInPoint = 0.0;
    double dragStartOutPoint = 0.0;
    double dragStartSourceDuration = 0.0;
    double dragStartTimelineStart = 0.0;
    juce::Rectangle<int> dragStartBounds;

    juce::Image liveDragThumbnail;
    int liveDragThumbnailAnchorX = 0;
    bool showLiveDragThumbnail = false;

    static constexpr int kEdgeHitZonePx = 12;
    static constexpr int kMoveDragThresholdPx = 4;
    static constexpr double kMinClipSeconds = 0.05;
    static constexpr int kMinClipWidthPx = 24;
    static constexpr int kDeleteAffordanceSizePx = 18;
    static constexpr int kLiveDragThumbnailSizePx = 96;

    // Frame tile width is intentionally narrow and the per-clip cap generously high, so the
    // number of visible frames genuinely tracks zoom level (more screen space per clip -> more
    // distinct frames, not just a few frames stretched wider) rather than plateauing quickly.
    static constexpr int kFilmstripTileWidthPx = 36;
    static constexpr int kMaxFilmstripFramesPerClip = 80;
    static constexpr int kMaxCachedFramesPerFile = 128;
    static constexpr double kFrameReuseToleranceSeconds = 0.75;

    // Real-filmstrip styling: a perforated strip along the top/bottom of the frame area and a
    // border frame around it and between individual tiles.
    static constexpr int kSprocketStripHeightPx = 8;
    static constexpr int kSprocketHoleSizePx = 4;
    static constexpr int kSprocketHoleSpacingPx = 10;
    static constexpr int kFilmBorderThicknessPx = 2;
    static constexpr int kFrameDividerThicknessPx = 2;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ClipStripComponent)
};

} // namespace vidvst
