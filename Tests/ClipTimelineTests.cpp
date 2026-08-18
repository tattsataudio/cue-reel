#include "EditModel/ClipTimeline.h"
#include <juce_core/juce_core.h>

using namespace cuereel;

class ClipTimelineTests final : public juce::UnitTest
{
public:
    ClipTimelineTests() : juce::UnitTest("ClipTimeline", "cuereel") {}

    void runTest() override
    {
        beginTest("Empty timeline");
        {
            ClipTimeline timeline;
            expectEquals(timeline.getNumClips(), 0);
            expectEquals(timeline.getTotalDuration(), 0.0);
            expectEquals(timeline.globalTimeToClip(0.0).clipIndex, -1);
        }

        beginTest("Loading a video maps timeline positions within it");
        {
            ClipTimeline timeline;
            timeline.addClip(juce::File("/tmp/a.mp4"), 10.0);
            expectEquals(timeline.getNumClips(), 1);
            expectWithinAbsoluteError(timeline.getTotalDuration(), 10.0, 1e-6);

            auto pos = timeline.globalTimeToClip(5.0);
            expectEquals(pos.clipIndex, 0);
            expectWithinAbsoluteError(pos.localTimeSeconds, 5.0, 1e-6);
        }

        beginTest("Selecting a new video replaces the previously loaded one");
        {
            ClipTimeline timeline;
            timeline.addClip(juce::File("/tmp/a.mp4"), 10.0);
            timeline.addClip(juce::File("/tmp/b.mp4"), 5.0);

            // Still only ever one video loaded, positioned at the start of the timeline.
            expectEquals(timeline.getNumClips(), 1);
            expectWithinAbsoluteError(timeline.getTotalDuration(), 5.0, 1e-6);
            expectEquals(timeline.getClip(0).filePath, juce::File("/tmp/b.mp4").getFullPathName());
            expectWithinAbsoluteError(timeline.getClip(0).timelineStartSeconds, 0.0, 1e-6);
        }

        beginTest("Position past the end clamps to the loaded video's end");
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
            expectWithinAbsoluteError(timeline.getClip(0).frameRateFps, 0.0, 1e-6);
        }
    }
};

static ClipTimelineTests clipTimelineTests;
