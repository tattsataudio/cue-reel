#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "FilmstripLayout.h"
#include "../EditModel/ClipTimeline.h"
#include "../VideoEngine/ThumbnailGenerator.h"
#include <map>
#include <vector>

namespace cuereel
{

/** Read-only horizontal filmstrip display: one track, clips placed at their own
    timelineStartSeconds (see ClipTimeline). Purely a viewer - no trimming, reordering, moving,
    or deleting; the only way clips get onto the timeline is FilmstripPanel's "Add Clip..."
    button. Each clip tiles several evenly-spaced decoded frames across its width (a real
    filmstrip, not one stretched thumbnail) so clips are identifiable at a glance. Adaptive
    vertical grid lines (same interval as the ruler above) are drawn behind the clips.

    Owns no threads itself - thumbnail decoding happens on the ThumbnailGenerator it's given,
    which the container (FilmstripPanel) owns.
*/
class FilmstripComponent final : public juce::Component
{
public:
    FilmstripComponent(ClipTimeline& timelineIn, ThumbnailGenerator& thumbnailGeneratorIn);
    ~FilmstripComponent() override;

    /** Call when the clip count changes (ValueTree child added). Recomputes layout, drops
        stale cache entries, and requests filmstrip frames for any clip that doesn't have them
        cached yet. */
    void rebuildFromModel();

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

private:
    void recomputeLayout();

    /** How many filmstrip tiles a clip of the given on-screen width should show, and at what
        in-clip timestamps (evenly spaced across the clip's trimmed in/out range). */
    static int filmstripFrameCountFor(int clipWidthPx);
    std::vector<double> filmstripTimestampsFor(const ClipTimeline::ClipInfo& info, int clipWidthPx) const;

    void requestFilmstripFramesFor(int modelIndex);
    /** Nearest cached frame (by timestamp) for filePath, or nullptr if none cached yet. */
    const juce::Image* findNearestCachedFrame(const juce::String& filePath, double timestampSeconds) const;
    void handleThumbnailReady(const juce::String& filePath, double timestampSeconds, juce::Image image);

    ClipTimeline& timeline;
    ThumbnailGenerator& thumbnailGenerator;

    int numClips = 0;
    std::vector<juce::Rectangle<int>> layout; // indexed directly by model clip index

    struct CachedFrame
    {
        double timestampSeconds = 0.0;
        juce::Image image;
    };
    // Keyed by file path (not clip index - a clip has no identity beyond its file/position, and
    // two clips can share a file). Each file keeps a small set of decoded frames at various
    // timestamps; paint() picks the nearest one to each desired timestamp rather than requiring
    // an exact match.
    std::map<juce::String, std::vector<CachedFrame>> frameThumbnails;

    double pixelsPerSecond = 40.0;

    static constexpr int kMinClipWidthPx = 24;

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

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(FilmstripComponent)
};

} // namespace cuereel
