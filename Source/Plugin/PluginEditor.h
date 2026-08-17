#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "../UI/PlayerView.h"
#include "../UI/TimelineEditorComponent.h"

namespace vidvst
{

class VidVSTAudioProcessorEditor final : public juce::AudioProcessorEditor
{
public:
    explicit VidVSTAudioProcessorEditor(VidVSTAudioProcessor&);
    ~VidVSTAudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void showTimelineEditor();
    void showPlayerView();

    PlayerView playerView;
    TimelineEditorComponent timelineEditor;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VidVSTAudioProcessorEditor)
};

} // namespace vidvst
