#pragma once

#include <juce_data_structures/juce_data_structures.h>

namespace vidvst
{

/** ValueTree-backed list of video clips freely placed on a single timeline track - each clip
    has its own timelineStartSeconds and is not constrained to butt up against its neighbours,
    so gaps (silence/blank video - e.g. a clip that starts a few seconds into the timeline) are
    a normal, first-class arrangement, not an error case. This is the single source of truth
    for the plugin's persisted state (see PluginProcessor::getStateInformation) and the only
    class that understands the mapping between "global timeline seconds" and "(clip index,
    seconds within that clip)".

    List order (the ValueTree child order, changed via moveClip) no longer determines temporal
    position - it's just the order clips are listed/iterated in the UI. Two clips MAY overlap in
    time if placed that way; globalTimeToClip resolves an overlap by preferring the clip with
    the lower list index (first in, first served) - overlapping placement is allowed but not a
    primary use case, so this tie-break is deliberately simple rather than a full compositing
    model.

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
        double frameRateFps = 0.0;
        double timelineStartSeconds = 0.0; // this clip's position on the GLOBAL timeline

        double getTrimmedDuration() const { return juce::jmax(0.0, outPointSeconds - inPointSeconds); }
        double getTimelineEndSeconds() const { return timelineStartSeconds + getTrimmedDuration(); }
    };

    struct Position
    {
        int clipIndex = -1;          // -1 if globalSeconds falls in a gap, or there are no clips
        double localTimeSeconds = 0.0;
    };

    ClipTimeline();

    int getNumClips() const;
    ClipInfo getClip(int index) const;

    /** Appends a clip to the list, placed by default immediately after the current rightmost
        clip (i.e. getTotalDuration()), so simply adding clips one after another still produces
        the familiar back-to-back arrangement - callers reposition afterward via setClipStart if
        they want a gap/delay or a different order in time. sourceDurationSeconds must be
        supplied by the caller (typically probed via VideoEngine/VideoDecoder before calling
        this) since ClipTimeline itself never touches FFmpeg. The clip is added untrimmed
        (in = 0, out = sourceDurationSeconds). */
    void addClip(const juce::File& file, double sourceDurationSeconds, double frameRateFps = 0.0,
                 juce::UndoManager* undoManager = nullptr);

    void removeClip(int index, juce::UndoManager* undoManager = nullptr);

    /** Reorders the clip at fromIndex so it ends up at toIndex in the list, shifting the
        others. Does NOT change any clip's timelineStartSeconds (temporal position) - list
        order and timeline position are independent; this only affects UI listing order and
        the overlap tie-break in globalTimeToClip. */
    void moveClip(int fromIndex, int toIndex, juce::UndoManager* undoManager = nullptr);

    /** Clamps to [0, sourceDurationSeconds] and ensures inPoint < outPoint. */
    void setTrimPoints(int index, double inPointSeconds, double outPointSeconds, juce::UndoManager* undoManager = nullptr);

    /** Moves the clip freely to a new position on the global timeline. Clamped to >= 0; no
        other constraint - a gap before/after/between clips (delay, or silence at the end) and
        overlapping another clip are both allowed placements. */
    void setClipStart(int index, double newStartSeconds, juce::UndoManager* undoManager = nullptr);

    /** The rightmost extent of the arrangement: the end time of whichever clip ends latest, or
        0.0 if there are no clips. NOT the sum of clip durations once clips have gaps between
        them - use this only for "how wide does the timeline/UI need to be", not for iterating
        clip positions. */
    double getTotalDuration() const;

    /** Maps a position in global timeline seconds to a specific clip + local offset within it.
        Returns { -1, 0.0 } if there are no clips, globalSeconds is negative, or globalSeconds
        falls in a gap between/before clips (silence/blank video - this is a normal outcome,
        not an error). A globalSeconds past the end of the whole arrangement clamps to the end
        of whichever clip ends last. */
    Position globalTimeToClip(double globalSeconds) const;

    /** Inverse of globalTimeToClip: the position in localTimeSeconds within the given clip,
        expressed in global timeline seconds. Returns 0.0 if clipIndex is out of range. */
    double clipToGlobalTime(int clipIndex, double localTimeSeconds) const;

    /** Returns the index of the clip that starts soonest at or after clipIndex's own end (i.e.
        the clip playback should preload next), or -1 if clipIndex is invalid or no clip
        follows it in time. List order is irrelevant here - this is purely about
        timelineStartSeconds, since clips are no longer necessarily adjacent in the list. */
    int findNextClipInTime(int clipIndex) const;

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
    static const juce::Identifier PROP_FRAME_RATE;
    static const juce::Identifier PROP_TIMELINE_START;

private:
    juce::ValueTree state;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ClipTimeline)
};

} // namespace vidvst
