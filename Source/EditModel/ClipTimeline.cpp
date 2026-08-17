#include "ClipTimeline.h"

namespace vidvst
{

const juce::Identifier ClipTimeline::ID_TIMELINE("CLIP_TIMELINE");
const juce::Identifier ClipTimeline::ID_CLIP("CLIP");
const juce::Identifier ClipTimeline::PROP_FILE_PATH("filePath");
const juce::Identifier ClipTimeline::PROP_SOURCE_DURATION("sourceDuration");
const juce::Identifier ClipTimeline::PROP_IN_POINT("inPoint");
const juce::Identifier ClipTimeline::PROP_OUT_POINT("outPoint");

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
    return info;
}

void ClipTimeline::addClip(const juce::File& file, double sourceDurationSeconds, juce::UndoManager* undoManager)
{
    juce::ValueTree clip(ID_CLIP);
    clip.setProperty(PROP_FILE_PATH, file.getFullPathName(), undoManager);
    clip.setProperty(PROP_SOURCE_DURATION, sourceDurationSeconds, undoManager);
    clip.setProperty(PROP_IN_POINT, 0.0, undoManager);
    clip.setProperty(PROP_OUT_POINT, sourceDurationSeconds, undoManager);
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

double ClipTimeline::getTotalDuration() const
{
    double total = 0.0;
    for (int i = 0; i < state.getNumChildren(); ++i)
        total += getClip(i).getTrimmedDuration();
    return total;
}

ClipTimeline::Position ClipTimeline::globalTimeToClip(double globalSeconds) const
{
    Position pos;
    if (state.getNumChildren() == 0 || globalSeconds < 0.0)
        return pos;

    double cursor = 0.0;
    for (int i = 0; i < state.getNumChildren(); ++i)
    {
        const auto clip = getClip(i);
        const double duration = clip.getTrimmedDuration();

        if (globalSeconds < cursor + duration || i == state.getNumChildren() - 1)
        {
            pos.clipIndex = i;
            const double offsetWithinClip = juce::jlimit(0.0, duration, globalSeconds - cursor);
            pos.localTimeSeconds = clip.inPointSeconds + offsetWithinClip;
            return pos;
        }

        cursor += duration;
    }

    return pos;
}

double ClipTimeline::clipToGlobalTime(int clipIndex, double localTimeSeconds) const
{
    if (! juce::isPositiveAndBelow(clipIndex, state.getNumChildren()))
        return 0.0;

    double cursor = 0.0;
    for (int i = 0; i < clipIndex; ++i)
        cursor += getClip(i).getTrimmedDuration();

    const auto clip = getClip(clipIndex);
    const double offsetWithinClip = juce::jlimit(0.0, clip.getTrimmedDuration(), localTimeSeconds - clip.inPointSeconds);
    return cursor + offsetWithinClip;
}

void ClipTimeline::replaceState(const juce::ValueTree& newState)
{
    if (newState.hasType(ID_TIMELINE))
        state = newState;
}

} // namespace vidvst
