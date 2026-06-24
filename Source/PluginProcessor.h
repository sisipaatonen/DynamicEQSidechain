#pragma once
#include <JuceHeader.h>
#include "DSP/DynamicEQBand.h"
#include "DSP/SidechainAnalyzer.h"

class SofaProcessor : public juce::AudioProcessor
{
public:
    static constexpr int NUM_BANDS = 8;

    SofaProcessor();
    ~SofaProcessor() override;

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

    juce::AudioProcessorValueTreeState& getAPVTS() { return apvts; }
    SidechainAnalyzer& getAnalyzer() { return analyzer; }

    struct BandDisplayInfo
    {
        float frequency = 0.0f;
        float q = 1.5f;
        float gainReductionDb = 0.0f;
    };

    std::array<BandDisplayInfo, NUM_BANDS> getBandDisplayInfo() const;
    int getNumActiveBands() const { return numActiveBands; }

    bool isSidechainConnected() const { return sidechainConnected.load(); }

private:
    juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    juce::AudioProcessorValueTreeState apvts;

    std::array<DynamicEQBand, NUM_BANDS> bands;
    SidechainAnalyzer analyzer;

    juce::dsp::IIR::Filter<float> scHighPass[2];
    juce::dsp::IIR::Filter<float> scLowPass[2];

    void updateBandsFromAnalyzer();
    void applyParamsToBands();

    double currentSampleRate = 44100.0;
    int numActiveBands = 0;
    int lastPeakCount = 0;

    std::atomic<bool> sidechainConnected { false };
    int scSilentSampleCount = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SofaProcessor)
};
