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

        beginTest("Trim points shift mapping");
        {
            ClipTimeline timeline;
            timeline.addClip(juce::File("/tmp/a.mp4"), 10.0);
            timeline.setTrimPoints(0, 2.0, 8.0);
            expectWithinAbsoluteError(timeline.getTotalDuration(), 6.0, 1e-6);

            expectWithinAbsoluteError(timeline.globalTimeToClip(0.0).localTimeSeconds, 2.0, 1e-6);
            expectWithinAbsoluteError(timeline.globalTimeToClip(6.0).localTimeSeconds, 8.0, 1e-6);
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

        beginTest("Reorder");
        {
            ClipTimeline timeline;
            timeline.addClip(juce::File("/tmp/a.mp4"), 10.0);
            timeline.addClip(juce::File("/tmp/b.mp4"), 5.0);
            timeline.moveClip(1, 0);

            expect(timeline.getClip(0).filePath == "/tmp/b.mp4");
        }

        beginTest("Out-of-range trim clamps to source duration");
        {
            ClipTimeline timeline;
            timeline.addClip(juce::File("/tmp/a.mp4"), 10.0);
            timeline.setTrimPoints(0, -5.0, 100.0);
            auto clip = timeline.getClip(0);
            expectWithinAbsoluteError(clip.inPointSeconds, 0.0, 1e-6);
            expectWithinAbsoluteError(clip.outPointSeconds, 10.0, 1e-6);
        }

        beginTest("Position past the end clamps to the last clip's end");
        {
            ClipTimeline timeline;
            timeline.addClip(juce::File("/tmp/a.mp4"), 10.0);
            auto pos = timeline.globalTimeToClip(9999.0);
            expectEquals(pos.clipIndex, 0);
            expectWithinAbsoluteError(pos.localTimeSeconds, 10.0, 1e-6);
        }
    }
};

static ClipTimelineTests clipTimelineTests;
