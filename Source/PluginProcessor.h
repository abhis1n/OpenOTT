/*
  ==============================================================================

    This file contains the basic framework code for a JUCE plugin processor.

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>
#include "OTTParameters.h"
#include "BandCompressor.h"
#include <array>
#include <atomic>

//==============================================================================
/**
*/
class OpenOTTAudioProcessor  : public juce::AudioProcessor
{
public:
    //==============================================================================
    OpenOTTAudioProcessor();
    ~OpenOTTAudioProcessor() override;

    //==============================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

   #ifndef JucePlugin_PreferredChannelConfigurations
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
   #endif

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    //==============================================================================
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    //==============================================================================
    const juce::String getName() const override;

    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;
    juce::AudioProcessorParameter* getBypassParameter() const override;

    //==============================================================================
    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int index, const juce::String& newName) override;

    //==============================================================================
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==============================================================================
    juce::AudioProcessorValueTreeState& getAPVTS() noexcept { return apvts; }
    const juce::AudioProcessorValueTreeState& getAPVTS() const noexcept { return apvts; }

    float getBandMeterRmsLin (int band) const noexcept
    {
        return (band >= 0 && band < 3) ? bandMeterRmsLin[static_cast<size_t> (band)].load (std::memory_order_relaxed) : 0.0f;
    }

    float getBandGainReductionLin (int band) const noexcept
    {
        return (band >= 0 && band < 3) ? bandGainReductionLin[static_cast<size_t> (band)].load (std::memory_order_relaxed) : 1.0f;
    }

private:
    std::array<float, ott::kNumParams> readParamSnapshot() const noexcept
    {
        std::array<float, ott::kNumParams> values {};
        for (size_t i = 0; i < ott::kNumParams; ++i)
            values[i] = rawParams[i] != nullptr ? rawParams[i]->load (std::memory_order_relaxed) : 0.0f;
        return values;
    }

    juce::AudioProcessorValueTreeState apvts;
    std::array<std::atomic<float>*, ott::kNumParams> rawParams {};

    std::array<std::atomic<float>, 3> bandMeterRmsLin {{ 0.0f, 0.0f, 0.0f }};
    std::array<std::atomic<float>, 3> bandGainReductionLin {{ 1.0f, 1.0f, 1.0f }};

    ott::OTTEngine engine;

    //==============================================================================
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OpenOTTAudioProcessor)
};
