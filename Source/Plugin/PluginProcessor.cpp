#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "../Util/TimeConversion.h"

namespace cuereel
{

CueReelAudioProcessor::CueReelAudioProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      editCommands(clipTimeline, undoManager),
      videoEngine(clipTimeline)
{
}

CueReelAudioProcessor::~CueReelAudioProcessor() = default;

void CueReelAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    videoEngine.prepareToPlay(sampleRate, samplesPerBlock, getTotalNumOutputChannels());
}

void CueReelAudioProcessor::releaseResources()
{
    videoEngine.releaseResources();
}

bool CueReelAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
        || layouts.getMainOutputChannelSet() == juce::AudioChannelSet::mono();
}

void CueReelAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    double timelineSeconds = 0.0;
    if (auto* playHead = getPlayHead())
    {
        if (auto position = playHead->getPosition())
        {
            if (auto seconds = position->getTimeInSeconds())
                timelineSeconds = *seconds;
        }
    }

    videoEngine.requestPosition(timelineSeconds);

    const int numChannels = buffer.getNumChannels();
    const int numSamples = buffer.getNumSamples();

    const bool gotAudio = videoEngine.getAudioForBlock(buffer.getArrayOfWritePointers(), numChannels, numSamples);
    if (! gotAudio || videoEngine.isAudioMuted())
        buffer.clear();
}

juce::AudioProcessorEditor* CueReelAudioProcessor::createEditor()
{
    return new CueReelAudioProcessorEditor(*this);
}

void CueReelAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    juce::ValueTree root("CUEREEL_STATE");
    root.appendChild(clipTimeline.getState().createCopy(), nullptr);
    root.appendChild(displaySettings.getState().createCopy(), nullptr);

    if (auto xml = root.createXml())
        copyXmlToBinary(*xml, destData);
}

void CueReelAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary(data, sizeInBytes))
    {
        auto root = juce::ValueTree::fromXml(*xml);
        if (! root.isValid())
            return;

        if (auto timelineState = root.getChildWithName(ClipTimeline::ID_TIMELINE); timelineState.isValid())
            clipTimeline.replaceState(timelineState);

        if (auto displayState = root.getChildWithName(DisplaySettings::ID_DISPLAY_SETTINGS); displayState.isValid())
            displaySettings.replaceState(displayState);

        // Mirror the persisted mute flag into VideoEngine's audio-thread-safe atomic - the
        // audio thread must never read displaySettings' ValueTree directly (see its class
        // comment), so this is the one place that bridges a loaded project's mute state across.
        videoEngine.setAudioMuted(displaySettings.isAudioMuted());
    }
}

} // namespace cuereel

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new cuereel::CueReelAudioProcessor();
}
