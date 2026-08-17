#include "EditModel/ClipTimeline.h"
#include <juce_core/juce_core.h>

using namespace vidvst;

class ClipTimelineTests final : public juce::UnitTest
{
public:
    ClipTimelineTests() : juce::UnitTest("ClipTimeline", "vidvst") {}

    void runTest() override
    {
        beginTest("Empty timeline");
        {
            ClipTimeline timeline;
            expectEquals(timeline.getNumClips(), 0);
            expectEquals(timeline.getTotalDuration(), 0.0);
            expectEquals(timeline.globalTimeToClip(0.0).clipIndex, -1);
        }

        beginTest("Single clip mapping");
        {
            ClipTimeline timeline;
            timeline.addClip(juce::File("/tmp/a.mp4"), 10.0);
            expectEquals(timeline.getNumClips(), 1);
            expectWithinAbsoluteError(timeline.getTotalDuration(), 10.0, 1e-6);

            auto pos = timeline.globalTimeToClip(5.0);
            expectEquals(pos.clipIndex, 0);
            expectWithinAbsoluteError(pos.localTimeSeconds, 5.0, 1e-6);
        }

        beginTest("Multi-clip sequential mapping");
        {
            ClipTimeline timeline;
            timeline.addClip(juce::File("/tmp/a.mp4"), 10.0);
            timeline.addClip(juce::File("/tmp/b.mp4"), 5.0);

            auto pos = timeline.globalTimeToClip(12.0);
            expectEquals(pos.clipIndex, 1);
            expectWithinAbsoluteError(pos.localTimeSeconds, 2.0, 1e-6);
            expectWithinAbsoluteError(timeline.clipToGlobalTime(1, 2.0), 12.0, 1e-6);
        }

        beginTest("Position past the end clamps to the last clip's end");
        {
            ClipTimeline timeline;
            timeline.addClip(juce::File("/tmp/a.mp4"), 10.0);
            auto pos = timeline.globalTimeToClip(9999.0);
            expectEquals(pos.clipIndex, 0);
            expectWithinAbsoluteError(pos.localTimeSeconds, 10.0, 1e-6);
        }

        beginTest("Frame rate round-trips through the ValueTree");
        {
            ClipTimeline timeline;
            timeline.addClip(juce::File("/tmp/a.mp4"), 10.0, 29.97);
            expectWithinAbsoluteError(timeline.getClip(0).frameRateFps, 29.97, 1e-6);

            // Default (unspecified) frame rate stays 0.0 rather than some uninitialised value.
            timeline.addClip(juce::File("/tmp/b.mp4"), 5.0);
            expectWithinAbsoluteError(timeline.getClip(1).frameRateFps, 0.0, 1e-6);
        }

        beginTest("Clips added one after another sit strictly back-to-back with no gaps");
        {
            ClipTimeline timeline;
            timeline.addClip(juce::File("/tmp/a.mp4"), 5.0);
            timeline.addClip(juce::File("/tmp/b.mp4"), 5.0);
            timeline.addClip(juce::File("/tmp/c.mp4"), 5.0);

            expectWithinAbsoluteError(timeline.getClip(0).timelineStartSeconds, 0.0, 1e-6);
            expectWithinAbsoluteError(timeline.getClip(1).timelineStartSeconds, 5.0, 1e-6);
            expectWithinAbsoluteError(timeline.getClip(2).timelineStartSeconds, 10.0, 1e-6);
            expectWithinAbsoluteError(timeline.getTotalDuration(), 15.0, 1e-6);
        }

        beginTest("findNextClipInTime follows sequential add order");
        {
            ClipTimeline timeline;
            timeline.addClip(juce::File("/tmp/a.mp4"), 5.0);
            timeline.addClip(juce::File("/tmp/b.mp4"), 5.0);
            timeline.addClip(juce::File("/tmp/c.mp4"), 5.0);

            expectEquals(timeline.findNextClipInTime(0), 1);
            expectEquals(timeline.findNextClipInTime(1), 2);
            expectEquals(timeline.findNextClipInTime(2), -1); // nothing follows the last clip
        }
    }
};

static ClipTimelineTests clipTimelineTests;
