#pragma once

#include <juce_data_structures/juce_data_structures.h>

namespace vidvst
{

/** ValueTree-backed ordered list of video clips arranged sequentially on a single timeline
    track. This is the single source of truth for the plugin's persisted state
    (see PluginProcessor::getStateInformation) and the only class that understands the
    mapping between "global timeline seconds" and "(clip index, seconds within that clip)".

    Pure logic, no FFmpeg/decode dependency, so it is fully unit-testable (see Tests/).
    Not real-time safe to mutate (uses juce::ValueTree, which allocates) — only ever
    mutated from the message thread. The decode thread only reads a snapshot (see
    VideoEngine) under a lightweight lock that the audio thread never touches.
*/
class ClipTimeline
{
public:
    struct ClipInfo
    {
        juce::String filePath;
        double sourceDurationSeconds = 0.0;
        double inPointSeconds = 0.0;
        double outPointSeconds = 0.0;

        double getTrimmedDuration() const { return juce::jmax(0.0, outPointSeconds - inPointSeconds); }
    };

    struct Position
    {
        int clipIndex = -1;          // -1 if globalSeconds is before the first clip or there are no clips
        double localTimeSeconds = 0.0;
    };

    ClipTimeline();

    int getNumClips() const;
    ClipInfo getClip(int index) const;

    /** Appends a clip to the end of the timeline. sourceDurationSeconds must be supplied by
        the caller (typically probed via VideoEngine/VideoDecoder before calling this) since
        ClipTimeline itself never touches FFmpeg. The clip is added untrimmed
        (in = 0, out = sourceDurationSeconds). */
    void addClip(const juce::File& file, double sourceDurationSeconds, juce::UndoManager* undoManager = nullptr);

    void removeClip(int index, juce::UndoManager* undoManager = nullptr);

    /** Moves the clip at fromIndex so it ends up at toIndex, shifting the others. */
    void moveClip(int fromIndex, int toIndex, juce::UndoManager* undoManager = nullptr);

    /** Clamps to [0, sourceDurationSeconds] and ensures inPoint < outPoint. */
    void setTrimPoints(int index, double inPointSeconds, double outPointSeconds, juce::UndoManager* undoManager = nullptr);

    double getTotalDuration() const;

    /** Maps a position in global timeline seconds to a specific clip + local offset within it.
        Returns { -1, 0.0 } if there are no clips or globalSeconds is negative.
        A globalSeconds past the end of the last clip clamps to the end of the last clip. */
    Position globalTimeToClip(double globalSeconds) const;

    /** Inverse of globalTimeToClip: the position in localTimeSeconds within the given clip,
        expressed in global timeline seconds. Returns 0.0 if clipIndex is out of range. */
    double clipToGlobalTime(int clipIndex, double localTimeSeconds) const;

    /** Direct access for persistence (PluginProcessor XML round-trip) and for the decode
        thread to add a ValueTree::Listener / take a locked snapshot copy. */
    juce::ValueTree& getState() { return state; }
    const juce::ValueTree& getState() const { return state; }
    void replaceState(const juce::ValueTree& newState);

    static const juce::Identifier ID_TIMELINE;
    static const juce::Identifier ID_CLIP;
    static const juce::Identifier PROP_FILE_PATH;
    static const juce::Identifier PROP_SOURCE_DURATION;
    static const juce::Identifier PROP_IN_POINT;
    static const juce::Identifier PROP_OUT_POINT;

private:
    juce::ValueTree state;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ClipTimeline)
};

} // namespace vidvst
