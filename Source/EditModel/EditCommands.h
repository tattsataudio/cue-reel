#pragma once

#include "ClipTimeline.h"

namespace cuereel
{

/** Thin wrapper that routes clip loading through a shared juce::UndoManager, so adding a clip
    is undoable for free via ValueTree's built-in undo support. FilmstripPanel should call this
    instead of calling ClipTimeline's mutators directly.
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

private:
    ClipTimeline& timeline;
    juce::UndoManager& undoManager;
};

} // namespace cuereel
