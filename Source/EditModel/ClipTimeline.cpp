#include "ClipTimeline.h"
#include <limits>

namespace vidvst
{

const juce::Identifier ClipTimeline::ID_TIMELINE("CLIP_TIMELINE");
const juce::Identifier ClipTimeline::ID_CLIP("CLIP");
const juce::Identifier ClipTimeline::PROP_FILE_PATH("filePath");
const juce::Identifier ClipTimeline::PROP_SOURCE_DURATION("sourceDuration");
const juce::Identifier ClipTimeline::PROP_IN_POINT("inPoint");
const juce::Identifier ClipTimeline::PROP_OUT_POINT("outPoint");
const juce::Identifier ClipTimeline::PROP_FRAME_RATE("frameRate");
const juce::Identifier ClipTimeline::PROP_TIMELINE_START("timelineStart");

ClipTimeline::ClipTimeline() : state(ID_TIMELINE)
{
}

int ClipTimeline::getNumClips() const
{
    return state.getNumChildren();
}

ClipTimeline::ClipInfo ClipTimeline::getClip(int index) const
{
    ClipInfo info;
    auto child = state.getChild(index);
    if (! child.isValid())
        return info;

    info.filePath = child.getProperty(PROP_FILE_PATH).toString();
    info.sourceDurationSeconds = static_cast<double>(child.getProperty(PROP_SOURCE_DURATION));
    info.inPointSeconds = static_cast<double>(child.getProperty(PROP_IN_POINT));
    info.outPointSeconds = static_cast<double>(child.getProperty(PROP_OUT_POINT));
    info.frameRateFps = static_cast<double>(child.getProperty(PROP_FRAME_RATE));
    info.timelineStartSeconds = static_cast<double>(child.getProperty(PROP_TIMELINE_START));
    return info;
}

void ClipTimeline::addClip(const juce::File& file, double sourceDurationSeconds, double frameRateFps,
                            juce::UndoManager* undoManager)
{
    juce::ValueTree clip(ID_CLIP);
    clip.setProperty(PROP_FILE_PATH, file.getFullPathName(), undoManager);
    clip.setProperty(PROP_SOURCE_DURATION, sourceDurationSeconds, undoManager);
    clip.setProperty(PROP_IN_POINT, 0.0, undoManager);
    clip.setProperty(PROP_OUT_POINT, sourceDurationSeconds, undoManager);
    clip.setProperty(PROP_FRAME_RATE, frameRateFps, undoManager);
    clip.setProperty(PROP_TIMELINE_START, getTotalDuration(), undoManager);
    state.appendChild(clip, undoManager);
}

void ClipTimeline::removeClip(int index, juce::UndoManager* undoManager)
{
    if (juce::isPositiveAndBelow(index, state.getNumChildren()))
        state.removeChild(index, undoManager);
}

void ClipTimeline::moveClip(int fromIndex, int toIndex, juce::UndoManager* undoManager)
{
    const int numClips = state.getNumChildren();
    if (! juce::isPositiveAndBelow(fromIndex, numClips) || ! juce::isPositiveAndBelow(toIndex, numClips))
        return;

    state.moveChild(fromIndex, toIndex, undoManager);
}

void ClipTimeline::setTrimPoints(int index, double inPointSeconds, double outPointSeconds, juce::UndoManager* undoManager)
{
    auto child = state.getChild(index);
    if (! child.isValid())
        return;

    const double sourceDuration = static_cast<double>(child.getProperty(PROP_SOURCE_DURATION));
    double clampedIn = juce::jlimit(0.0, sourceDuration, inPointSeconds);
    double clampedOut = juce::jlimit(0.0, sourceDuration, outPointSeconds);

    if (clampedOut <= clampedIn)
        clampedOut = juce::jmin(sourceDuration, clampedIn + 0.001);

    child.setProperty(PROP_IN_POINT, clampedIn, undoManager);
    child.setProperty(PROP_OUT_POINT, clampedOut, undoManager);
}

void ClipTimeline::setClipStart(int index, double newStartSeconds, juce::UndoManager* undoManager)
{
    auto child = state.getChild(index);
    if (! child.isValid())
        return;

    child.setProperty(PROP_TIMELINE_START, juce::jmax(0.0, newStartSeconds), undoManager);
}

double ClipTimeline::getTotalDuration() const
{
    double rightmostEnd = 0.0;
    for (int i = 0; i < state.getNumChildren(); ++i)
        rightmostEnd = juce::jmax(rightmostEnd, getClip(i).getTimelineEndSeconds());
    return rightmostEnd;
}

ClipTimeline::Position ClipTimeline::globalTimeToClip(double globalSeconds) const
{
    Position pos;
    const int numClips = state.getNumChildren();
    if (numClips == 0 || globalSeconds < 0.0)
        return pos;

    int rightmostClipIndex = -1;
    double rightmostEnd = -1.0;

    for (int i = 0; i < numClips; ++i)
    {
        const auto clip = getClip(i);
        const double start = clip.timelineStartSeconds;
        const double end = clip.getTimelineEndSeconds();

        if (globalSeconds >= start && globalSeconds < end)
        {
            pos.clipIndex = i;
            pos.localTimeSeconds = clip.inPointSeconds + (globalSeconds - start);
            return pos;
        }

        if (end > rightmostEnd)
        {
            rightmostEnd = end;
            rightmostClipIndex = i;
        }
    }

    // Past the end of the whole arrangement - clamp to whichever clip ends last, rather than
    // falling silent forever once the timeline is "done" playing.
    if (rightmostClipIndex >= 0 && globalSeconds >= rightmostEnd)
    {
        pos.clipIndex = rightmostClipIndex;
        pos.localTimeSeconds = getClip(rightmostClipIndex).outPointSeconds;
        return pos;
    }

    // Otherwise globalSeconds falls in a gap - before the first clip's (possibly delayed)
    // start, or between two non-adjacent clips. { -1, 0.0 } signals silence/blank video, same
    // as the "no clips at all" case - callers already handle that.
    return pos;
}

double ClipTimeline::clipToGlobalTime(int clipIndex, double localTimeSeconds) const
{
    if (! juce::isPositiveAndBelow(clipIndex, state.getNumChildren()))
        return 0.0;

    const auto clip = getClip(clipIndex);
    const double offsetWithinClip = juce::jlimit(0.0, clip.getTrimmedDuration(), localTimeSeconds - clip.inPointSeconds);
    return clip.timelineStartSeconds + offsetWithinClip;
}

int ClipTimeline::findNextClipInTime(int clipIndex) const
{
    if (! juce::isPositiveAndBelow(clipIndex, state.getNumChildren()))
        return -1;

    const double currentEnd = getClip(clipIndex).getTimelineEndSeconds();

    int bestIndex = -1;
    double bestStart = std::numeric_limits<double>::max();

    for (int i = 0; i < state.getNumChildren(); ++i)
    {
        if (i == clipIndex)
            continue;

        const double start = getClip(i).timelineStartSeconds;
        if (start >= currentEnd && start < bestStart)
        {
            bestStart = start;
            bestIndex = i;
        }
    }

    return bestIndex;
}

void ClipTimeline::replaceState(const juce::ValueTree& newState)
{
    if (newState.hasType(ID_TIMELINE))
        state = newState;
}

} // namespace vidvst
