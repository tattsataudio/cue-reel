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

        beginTest("Frame rate round-trips through the ValueTree");
        {
            ClipTimeline timeline;
            timeline.addClip(juce::File("/tmp/a.mp4"), 10.0, 29.97);
            expectWithinAbsoluteError(timeline.getClip(0).frameRateFps, 29.97, 1e-6);

            // Default (unspecified) frame rate stays 0.0 rather than some uninitialised value.
            timeline.addClip(juce::File("/tmp/b.mp4"), 5.0);
            expectWithinAbsoluteError(timeline.getClip(1).frameRateFps, 0.0, 1e-6);
        }

        beginTest("A clip repositioned to start with a delay produces silence/no-clip before it");
        {
            ClipTimeline timeline;
            timeline.addClip(juce::File("/tmp/a.mp4"), 10.0);
            timeline.setClipStart(0, 5.0);

            expectWithinAbsoluteError(timeline.getClip(0).timelineStartSeconds, 5.0, 1e-6);

            // Before the delayed start - a gap, not clip 0's content.
            expectEquals(timeline.globalTimeToClip(0.0).clipIndex, -1);
            expectEquals(timeline.globalTimeToClip(4.9).clipIndex, -1);

            // At and after the delayed start - normal mapping, offset by the delay.
            auto pos = timeline.globalTimeToClip(7.0);
            expectEquals(pos.clipIndex, 0);
            expectWithinAbsoluteError(pos.localTimeSeconds, 2.0, 1e-6);
            expectWithinAbsoluteError(timeline.clipToGlobalTime(0, 2.0), 7.0, 1e-6);

            // getTotalDuration reflects the rightmost extent, including the delay.
            expectWithinAbsoluteError(timeline.getTotalDuration(), 15.0, 1e-6);
        }

        beginTest("A gap between two independently-placed clips produces silence, not the previous clip's tail");
        {
            ClipTimeline timeline;
            timeline.addClip(juce::File("/tmp/a.mp4"), 5.0);   // defaults to start=0, [0,5)
            timeline.addClip(juce::File("/tmp/b.mp4"), 5.0);   // defaults to start=5, [5,10)
            timeline.setClipStart(1, 10.0);                     // move clip 1 out to [10,15) - a 5s gap

            expectEquals(timeline.globalTimeToClip(4.0).clipIndex, 0);
            expectEquals(timeline.globalTimeToClip(7.0).clipIndex, -1); // in the gap
            auto pos = timeline.globalTimeToClip(12.0);
            expectEquals(pos.clipIndex, 1);
            expectWithinAbsoluteError(pos.localTimeSeconds, 2.0, 1e-6);

            // Past everything clamps to whichever clip ends last (clip 1, ending at 15).
            auto past = timeline.globalTimeToClip(999.0);
            expectEquals(past.clipIndex, 1);
            expectWithinAbsoluteError(past.localTimeSeconds, 5.0, 1e-6);
        }

        beginTest("setClipStart clamps negative positions to zero");
        {
            ClipTimeline timeline;
            timeline.addClip(juce::File("/tmp/a.mp4"), 10.0);
            timeline.setClipStart(0, -3.0);
            expectWithinAbsoluteError(timeline.getClip(0).timelineStartSeconds, 0.0, 1e-6);
        }

        beginTest("findNextClipInTime follows timeline position, not list order");
        {
            ClipTimeline timeline;
            timeline.addClip(juce::File("/tmp/a.mp4"), 5.0);  // list index 0, default start=0
            timeline.addClip(juce::File("/tmp/b.mp4"), 5.0);  // list index 1, default start=5
            timeline.addClip(juce::File("/tmp/c.mp4"), 5.0);  // list index 2, default start=10

            // Reorder the LIST so c comes before b, but leave their timeline positions as-is -
            // the temporally-next clip after a must still be found by position (b, start=5),
            // not by list adjacency (which would now suggest c).
            timeline.moveClip(2, 1); // list order is now: a, c, b - b is now at list index 2

            expectEquals(timeline.findNextClipInTime(0), 2); // -> b, still starting right at a's end (5), despite c now sitting next to a in the list
        }
    }
};

static ClipTimelineTests clipTimelineTests;
