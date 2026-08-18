#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "../UI/PlayerView.h"
#include "../UI/CueReelLookAndFeel.h"

namespace cuereel
{

class CueReelAudioProcessorEditor final : public juce::AudioProcessorEditor
{
public:
    explicit CueReelAudioProcessorEditor(CueReelAudioProcessor&);
    ~CueReelAudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    CueReelLookAndFeel lookAndFeel;
    PlayerView playerView;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CueReelAudioProcessorEditor)
};

} // namespace cuereel
