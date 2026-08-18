#pragma once

#include <juce_data_structures/juce_data_structures.h>

namespace cuereel
{

/** ValueTree-backed holder of the single loaded video. There is no interactive editing
    (trim/move/reorder/delete) - the only mutation is addClip, which replaces whatever video is
    currently loaded (there is never more than one). This is the single source of truth for the
    plugin's persisted state (see PluginProcessor::getStateInformation) and the only class that
    understands the mapping between "global timeline seconds" and "seconds within the loaded
    video". Internally still modelled as a (max one-element) list of clips - see getNumClips/
    getClip - since VideoEngine's decode-thread mapping code (globalTimeToClip etc.) is written
    against that shape; there is no user-facing concept of multiple clips.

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

    /** Replaces whatever video is currently loaded with the given file - there is only ever
        one video loaded at a time. sourceDurationSeconds must be supplied by the caller
        (typically probed via VideoEngine/VideoDecoder before calling this) since ClipTimeline
        itself never touches FFmpeg. The video is loaded untrimmed (in = 0, out =
        sourceDurationSeconds). */
    void addClip(const juce::File& file, double sourceDurationSeconds, double frameRateFps = 0.0,
                 juce::UndoManager* undoManager = nullptr);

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

} // namespace cuereel
