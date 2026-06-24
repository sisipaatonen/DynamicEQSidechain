#pragma once
#include <JuceHeader.h>
#include "../DSP/SidechainAnalyzer.h"
#include "../PluginProcessor.h"

class SpectrumAnalyzerComponent : public juce::Component,
                                   public juce::Timer
{
public:
    SpectrumAnalyzerComponent(SidechainAnalyzer& analyzerRef,
                              juce::AudioProcessorValueTreeState& apvtsRef);
    ~SpectrumAnalyzerComponent() override;

    void paint(juce::Graphics& g) override;
    void timerCallback() override;

    void updateBandData(const SofaProcessor::BandDisplayInfo* bands,
                        int numActive, int totalBands);

    void updateFilterFrequencies(float lowCutHz, float highCutHz);

    void mouseMove(const juce::MouseEvent& event) override;
    void mouseDown(const juce::MouseEvent& event) override;
    void mouseDrag(const juce::MouseEvent& event) override;
    void mouseUp(const juce::MouseEvent& event) override;

private:
    float frequencyToX(float freq, float width) const;
    float xToFrequency(float x, float width) const;
    float dbToY(float dB, float height) const;
    float grToY(float grDb, float height) const;

    SidechainAnalyzer& analyzer;
    juce::AudioProcessorValueTreeState& apvts;

    enum class DragTarget { None, LowCut, HighCut };
    DragTarget currentDrag = DragTarget::None;
    static constexpr float dragHitZone = 12.0f;
    DragTarget hitTest(float mouseX) const;

    static constexpr int spectrumSize = SidechainAnalyzer::numBins;
    std::array<float, spectrumSize> spectrumData {};

    static constexpr int maxBands = SofaProcessor::NUM_BANDS;
    std::array<SofaProcessor::BandDisplayInfo, maxBands> bandInfo {};
    int numActiveBands = 0;

    float dbCeiling = 0.0f;
    float dbFloor = -80.0f;
    float smoothedPeak = -60.0f;
    float smoothedFloor = -80.0f;

    float scLowCutFreq = 80.0f;
    float scHighCutFreq = 12000.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SpectrumAnalyzerComponent)
};
