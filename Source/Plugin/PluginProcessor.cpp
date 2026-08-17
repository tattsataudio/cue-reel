#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "../Util/TimeConversion.h"

namespace vidvst
{

VidVSTAudioProcessor::VidVSTAudioProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      editCommands(clipTimeline, undoManager),
      videoEngine(clipTimeline)
{
}

VidVSTAudioProcessor::~VidVSTAudioProcessor() = default;

void VidVSTAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    videoEngine.prepareToPlay(sampleRate, samplesPerBlock, getTotalNumOutputChannels());
}

void VidVSTAudioProcessor::releaseResources()
{
    videoEngine.releaseResources();
}

bool VidVSTAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
        || layouts.getMainOutputChannelSet() == juce::AudioChannelSet::mono();
}

void VidVSTAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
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

    if (! videoEngine.getAudioForBlock(buffer.getArrayOfWritePointers(), numChannels, numSamples))
        buffer.clear();
}

juce::AudioProcessorEditor* VidVSTAudioProcessor::createEditor()
{
    return new VidVSTAudioProcessorEditor(*this);
}

void VidVSTAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    if (auto xml = clipTimeline.getState().createXml())
        copyXmlToBinary(*xml, destData);
}

void VidVSTAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary(data, sizeInBytes))
    {
        auto newState = juce::ValueTree::fromXml(*xml);
        if (newState.isValid())
            clipTimeline.replaceState(newState);
    }
}

} // namespace vidvst

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new vidvst::VidVSTAudioProcessor();
}
