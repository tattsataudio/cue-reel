#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "../EditModel/ClipTimeline.h"
#include "../EditModel/EditCommands.h"
#include "../EditModel/DisplaySettings.h"
#include "../VideoEngine/VideoEngine.h"

namespace cuereel
{

class CueReelAudioProcessor final : public juce::AudioProcessor
{
public:
    CueReelAudioProcessor();
    ~CueReelAudioProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    ClipTimeline& getClipTimeline() { return clipTimeline; }
    EditCommands& getEditCommands() { return editCommands; }
    VideoEngine& getVideoEngine() { return videoEngine; }
    DisplaySettings& getDisplaySettings() { return displaySettings; }

private:
    ClipTimeline clipTimeline;
    juce::UndoManager undoManager;
    EditCommands editCommands;
    VideoEngine videoEngine;
    DisplaySettings displaySettings;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CueReelAudioProcessor)
};

} // namespace cuereel
