#include "UI/ClipStripLayout.h"
#include <juce_core/juce_core.h>

using namespace vidvst;

class ClipStripLayoutTests final : public juce::UnitTest
{
public:
    ClipStripLayoutTests() : juce::UnitTest("ClipStripLayout", "vidvst") {}

    void runTest() override
    {
        beginTest("Empty input produces an empty layout");
        {
            auto bounds = ClipStripLayout::computeAbsoluteClipBounds({}, {}, 40.0, 100, 24);
            expectEquals(static_cast<int>(bounds.size()), 0);
        }

        beginTest("A clip at the timeline origin sits at x=0 with duration*pixelsPerSecond width");
        {
            auto bounds = ClipStripLayout::computeAbsoluteClipBounds({ 0.0 }, { 10.0 }, 40.0, 100, 24);
            expectEquals(static_cast<int>(bounds.size()), 1);
            expectEquals(bounds[0].getX(), 0);
            expectEquals(bounds[0].getWidth(), 400); // 10s * 40px/s
            expectEquals(bounds[0].getHeight(), 100);
        }

        beginTest("A delayed clip start is reflected directly as pixel x-offset");
        {
            // "Video starts with a delay": a clip beginning 5s into the timeline sits 5*40=200px in.
            auto bounds = ClipStripLayout::computeAbsoluteClipBounds({ 5.0 }, { 10.0 }, 40.0, 100, 24);
            expectEquals(bounds[0].getX(), 200);
            expectEquals(bounds[0].getWidth(), 400);
        }

        beginTest("Clips are positioned independently - gaps and overlaps both reproduced as-is");
        {
            // clip0: [0,5) at 40px/s -> x=0,width=200. clip1 starts at 20 (a gap after clip0)
            // -> x=800. Neither clip's bounds are adjusted to close the gap.
            auto bounds = ClipStripLayout::computeAbsoluteClipBounds({ 0.0, 20.0 }, { 5.0, 5.0 }, 40.0, 100, 24);
            expectEquals(bounds[0].getX(), 0);
            expectEquals(bounds[0].getWidth(), 200);
            expectEquals(bounds[1].getX(), 800);
            expectEquals(bounds[1].getWidth(), 200);
            expect(bounds[1].getX() > bounds[0].getRight(), "expected a visible gap between the two clips");
        }

        beginTest("Very short (heavily trimmed) clip still gets the minimum pixel width");
        {
            auto bounds = ClipStripLayout::computeAbsoluteClipBounds({ 0.0 }, { 0.05 }, 40.0, 100, 24);
            expectEquals(bounds[0].getWidth(), 24); // 0.05s*40px/s = 2px, clamped up to the 24px floor
        }

        beginTest("Non-positive pixelsPerSecond degenerates safely instead of dividing by zero");
        {
            auto bounds = ClipStripLayout::computeAbsoluteClipBounds({ 5.0 }, { 10.0 }, 0.0, 100, 24);
            expectEquals(static_cast<int>(bounds.size()), 1);
            expectEquals(bounds[0].getWidth(), 0);
        }

        beginTest("Pixel delta to seconds delta conversion");
        {
            // At 20px/s, 1px == 0.05s.
            expectWithinAbsoluteError(ClipStripLayout::pixelDeltaToSecondsDelta(20, 20.0), 1.0, 1e-9);
            expectWithinAbsoluteError(ClipStripLayout::pixelDeltaToSecondsDelta(-20, 20.0), -1.0, 1e-9);
            expectEquals(ClipStripLayout::pixelDeltaToSecondsDelta(20, 0.0), 0.0);
        }

        beginTest("Adaptive grid interval keeps ticks at least minPixelSpacing apart");
        {
            // Zoomed in: 200px/s comfortably clears 56px at 0.5s (100px) - and 0.2s (40px)
            // doesn't clear it, so 0.5s should win over both finer and coarser candidates.
            expectEquals(ClipStripLayout::chooseGridIntervalSeconds(200.0, 56.0), 0.5);

            // Zoomed out: 1px/s needs a large interval to reach 56px of spacing.
            expectEquals(ClipStripLayout::chooseGridIntervalSeconds(1.0, 56.0), 60.0);

            // Extremely zoomed out, beyond the largest candidate - falls back to it rather
            // than looping forever or returning something smaller than every candidate.
            expectEquals(ClipStripLayout::chooseGridIntervalSeconds(0.001, 56.0), 3600.0);

            // Non-positive pixelsPerSecond is a degenerate input - falls back to the largest
            // candidate rather than dividing by zero or returning something nonsensical.
            expectEquals(ClipStripLayout::chooseGridIntervalSeconds(0.0, 56.0), 3600.0);
        }
    }
};

static ClipStripLayoutTests clipStripLayoutTests;
