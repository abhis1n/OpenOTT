/*
  ==============================================================================

    OpenOTTAudioProcessor — Xfer Records OTT reconstruction in JUCE.

  ==============================================================================
*/

#include "PluginProcessor.h"
#include "PluginEditor.h"

//==============================================================================
OpenOTTAudioProcessor::OpenOTTAudioProcessor()
#ifndef JucePlugin_PreferredChannelConfigurations
     : AudioProcessor (BusesProperties()
                     #if ! JucePlugin_IsMidiEffect
                      #if ! JucePlugin_IsSynth
                       .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                      #endif
                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                     #endif
                       ),
#else
     :
#endif
       apvts (*this, nullptr, "OpenOTTState", ott::createParameterLayout())
{
    const auto& table = ott::getParamTable();
    for (const auto& info : table)
        rawParams[static_cast<size_t> (info.index)] = apvts.getRawParameterValue (info.id);

    setLatencySamples (2);
}

OpenOTTAudioProcessor::~OpenOTTAudioProcessor()
{
}

//==============================================================================
const juce::String OpenOTTAudioProcessor::getName() const
{
    return JucePlugin_Name;
}

bool OpenOTTAudioProcessor::acceptsMidi() const
{
   #if JucePlugin_WantsMidiInput
    return true;
   #else
    return false;
   #endif
}

bool OpenOTTAudioProcessor::producesMidi() const
{
   #if JucePlugin_ProducesMidiOutput
    return true;
   #else
    return false;
   #endif
}

bool OpenOTTAudioProcessor::isMidiEffect() const
{
   #if JucePlugin_IsMidiEffect
    return true;
   #else
    return false;
   #endif
}

double OpenOTTAudioProcessor::getTailLengthSeconds() const
{
    return 0.0;
}

juce::AudioProcessorParameter* OpenOTTAudioProcessor::getBypassParameter() const
{
    return apvts.getParameter (ott::ParamIDs::bypass);
}

int OpenOTTAudioProcessor::getNumPrograms()
{
    return 1;
}

int OpenOTTAudioProcessor::getCurrentProgram()
{
    return 0;
}

void OpenOTTAudioProcessor::setCurrentProgram (int /*index*/)
{
}

const juce::String OpenOTTAudioProcessor::getProgramName (int /*index*/)
{
    return "Default";
}

void OpenOTTAudioProcessor::changeProgramName (int /*index*/, const juce::String& /*newName*/)
{
}

//==============================================================================
void OpenOTTAudioProcessor::prepareToPlay (double sampleRate, int /*samplesPerBlock*/)
{
    engine.prepare (sampleRate, readParamSnapshot());
    setLatencySamples (2);
}

void OpenOTTAudioProcessor::releaseResources()
{
    engine.reset();
}

#ifndef JucePlugin_PreferredChannelConfigurations
bool OpenOTTAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
  #if JucePlugin_IsMidiEffect
    juce::ignoreUnused (layouts);
    return true;
  #else
    const auto& mainIn  = layouts.getMainInputChannelSet();
    const auto& mainOut = layouts.getMainOutputChannelSet();

    if (mainOut != juce::AudioChannelSet::mono()
     && mainOut != juce::AudioChannelSet::stereo())
        return false;

    if (mainIn != juce::AudioChannelSet::mono()
     && mainIn != juce::AudioChannelSet::stereo())
        return false;

    return mainIn == mainOut || (mainIn == juce::AudioChannelSet::mono() && mainOut == juce::AudioChannelSet::stereo());
  #endif
}
#endif

void OpenOTTAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused (midiMessages);
    juce::ScopedNoDenormals noDenormals;

    const auto totalNumInputChannels  = getTotalNumInputChannels();
    const auto totalNumOutputChannels = getTotalNumOutputChannels();

    if (totalNumOutputChannels == 0 || buffer.getNumChannels() == 0)
        return;

    for (auto i = totalNumInputChannels; i < totalNumOutputChannels; ++i)
        buffer.clear (i, 0, buffer.getNumSamples());

    if (totalNumInputChannels == 1 && totalNumOutputChannels == 2)
        buffer.copyFrom (1, 0, buffer, 0, 0, buffer.getNumSamples());

    const auto params = readParamSnapshot();
    if (params[ott::kBypass] > 0.5f)
        return;

    engine.updateParameters (params);

    const int numSamples = buffer.getNumSamples();
    float* left = buffer.getWritePointer (0);
    float* right = (totalNumOutputChannels > 1) ? buffer.getWritePointer (1) : nullptr;

    for (int i = 0; i < numSamples; ++i)
    {
        const float inL = left[i];
        const float inR = (right != nullptr) ? right[i] : inL;
        float outL = 0.0f;
        float outR = 0.0f;

        engine.processStereoSample (inL, inR, outL, outR);

        left[i] = outL;
        if (right != nullptr)
            right[i] = outR;
    }

    for (size_t b = 0; b < 3; ++b)
    {
        bandMeterRmsLin[b].store (engine.getBandMeterRmsLin (b), std::memory_order_relaxed);
        bandGainReductionLin[b].store (engine.getBandGainReductionLin (b), std::memory_order_relaxed);
    }
}

//==============================================================================
bool OpenOTTAudioProcessor::hasEditor() const
{
    return true;
}

juce::AudioProcessorEditor* OpenOTTAudioProcessor::createEditor()
{
    return new OpenOTTAudioProcessorEditor (*this);
}

//==============================================================================
void OpenOTTAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void OpenOTTAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState (getXmlFromBinary (data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName (apvts.state.getType()))
        apvts.replaceState (juce::ValueTree::fromXml (*xmlState));
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new OpenOTTAudioProcessor();
}
