#pragma once

#include <juce_graphics/juce_graphics.h>
#include <cmath>
#include <iterator>
#include <vector>

namespace vidvst
{

/** Pure layout/conversion math for ClipStripComponent's horizontal filmstrip. No JUCE
    Component, FFmpeg, or threading dependency - safe to unit test directly (see
    Tests/ClipStripLayoutTests.cpp). Header-only since it's a handful of small pure functions.
*/
struct ClipStripLayout
{
    /** Places each clip at its own absolute position on the strip - x = timelineStartSeconds *
        pixelsPerSecond, width = trimmedDurationSeconds * pixelsPerSecond (floored to
        minClipWidthPx so a very short/trimmed clip stays visible and hit-testable) - unlike
        the old end-to-end packed layout, clips are NOT redistributed to avoid gaps or overlaps:
        a gap between clips (a delay before playback starts, or silence between clips) and an
        overlap (two clips covering the same instant) are both valid, unconstrained placements
        that this function reproduces as-is. Returns one Rectangle per input clip, in the same
        order, each spanning [0, totalHeightPx) vertically. pixelsPerSecond <= 0 returns an
        empty-width Rectangle at x=0 for every clip (degenerate zoom, not expected in practice
        but must not divide by zero or return nonsense positions). */
    static std::vector<juce::Rectangle<int>> computeAbsoluteClipBounds(const std::vector<double>& timelineStartsSeconds,
                                                                         const std::vector<double>& durationsSeconds,
                                                                         double pixelsPerSecond, int totalHeightPx,
                                                                         int minClipWidthPx)
    {
        const int numClips = static_cast<int>(durationsSeconds.size());
        std::vector<juce::Rectangle<int>> result(static_cast<size_t>(numClips));

        for (int i = 0; i < numClips; ++i)
        {
            if (pixelsPerSecond <= 0.0)
            {
                result[static_cast<size_t>(i)] = juce::Rectangle<int>(0, 0, 0, totalHeightPx);
                continue;
            }

            const double start = timelineStartsSeconds[static_cast<size_t>(i)];
            const double duration = juce::jmax(0.0, durationsSeconds[static_cast<size_t>(i)]);

            const int x = static_cast<int>(std::round(start * pixelsPerSecond));
            const int width = juce::jmax(minClipWidthPx, static_cast<int>(std::round(duration * pixelsPerSecond)));

            result[static_cast<size_t>(i)] = juce::Rectangle<int>(x, 0, width, totalHeightPx);
        }

        return result;
    }

    /** Converts a horizontal pixel drag delta to a seconds delta at the given zoom level.
        Unlike the old proportional layout, position/width now share one global
        pixels-per-second scale, so this is a plain unit conversion. Returns 0.0 if
        pixelsPerSecond <= 0. */
    static double pixelDeltaToSecondsDelta(int pixelDeltaPx, double pixelsPerSecond)
    {
        if (pixelsPerSecond <= 0.0)
            return 0.0;

        return static_cast<double>(pixelDeltaPx) / pixelsPerSecond;
    }

    /** Picks a "nice" adaptive grid interval (in seconds) for ruler ticks/grid lines at the
        given zoom level, so ticks never crowd closer together than minPixelSpacingPx however
        far in or out the user zooms. Shared by TimeRulerComponent and ClipStripComponent so
        their grid lines always land on the same timestamps. Returns the smallest candidate
        interval whose on-screen spacing (candidate * pixelsPerSecond) is at least
        minPixelSpacingPx, or the largest candidate if even that isn't enough (extremely
        zoomed out). pixelsPerSecond <= 0 returns the largest candidate. */
    static double chooseGridIntervalSeconds(double pixelsPerSecond, double minPixelSpacingPx = 56.0)
    {
        static constexpr double candidates[] = { 0.1, 0.2, 0.5, 1.0, 2.0, 5.0, 10.0, 15.0,
                                                   30.0, 60.0, 120.0, 300.0, 600.0, 900.0, 1800.0, 3600.0 };
        if (pixelsPerSecond <= 0.0)
            return candidates[std::size(candidates) - 1];

        for (double candidate : candidates)
            if (candidate * pixelsPerSecond >= minPixelSpacingPx)
                return candidate;

        return candidates[std::size(candidates) - 1];
    }
};

} // namespace vidvst
