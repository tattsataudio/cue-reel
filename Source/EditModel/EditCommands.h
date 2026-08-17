#pragma once

#include "ClipTimeline.h"

namespace vidvst
{

/** Thin wrapper that routes TimelineEditorComponent's user actions through a shared
    juce::UndoManager, so add/remove/reorder/trim are undoable for free via ValueTree's
    built-in undo support. TimelineEditorComponent should call these instead of calling
    ClipTimeline's mutators directly.
*/
class EditCommands
{
public:
    EditCommands(ClipTimeline& timelineIn, juce::UndoManager& undoManagerIn)
        : timeline(timelineIn), undoManager(undoManagerIn)
    {
    }

    void addClip(const juce::File& file, double sourceDurationSeconds, double frameRateFps = 0.0)
    {
        undoManager.beginNewTransaction("Add clip");
        timeline.addClip(file, sourceDurationSeconds, frameRateFps, &undoManager);
    }

    void removeClip(int index)
    {
        undoManager.beginNewTransaction("Remove clip");
        timeline.removeClip(index, &undoManager);
    }

    void moveClip(int fromIndex, int toIndex)
    {
        undoManager.beginNewTransaction("Reorder clips");
        timeline.moveClip(fromIndex, toIndex, &undoManager);
    }

    void setTrimPoints(int index, double inPointSeconds, double outPointSeconds)
    {
        undoManager.beginNewTransaction("Trim clip");
        timeline.setTrimPoints(index, inPointSeconds, outPointSeconds, &undoManager);
    }

    void setClipStart(int index, double newStartSeconds)
    {
        undoManager.beginNewTransaction("Move clip");
        timeline.setClipStart(index, newStartSeconds, &undoManager);
    }

    void undo() { undoManager.undo(); }
    void redo() { undoManager.redo(); }

private:
    ClipTimeline& timeline;
    juce::UndoManager& undoManager;
};

} // namespace vidvst
