#pragma once
#include <JuceHeader.h>
#include "EnvelopeFollower.h"

class DynamicEQBand
{
public:
    DynamicEQBand() = default;

    void prepare(double sampleRate);
    void reset();

    void setFrequency(float hz);
    void setQ(float q);
    void setThresholdDb(float dB)   { thresholdDb = dB; }
    void setRatio(float r)          { ratio = r; }
    void setRangeDb(float dB)       { rangeDb = dB; }
    void setAttackMs(float ms)      { envelope.setAttackMs(ms); }
    void setReleaseMs(float ms)     { envelope.setReleaseMs(ms); }
    void setActive(bool on)         { active = on; }

    float getFrequency() const      { return frequency; }
    float getQ() const              { return qFactor; }
    bool  isActive() const          { return active; }
    float getCurrentGainReduction() const { return currentGainReductionDb * activityGain; }

    // Process one sample. Mono sidechain, stereo main in-place.
    void processSample(float& mainL, float& mainR, float scMono);

private:
    float computeGainReduction(float envDb);
    void updateFilters();

    double sr = 44100.0;

    float frequency = 1000.0f;
    float qFactor = 1.5f;
    float thresholdDb = -30.0f;
    float ratio = 4.0f;
    float rangeDb = -12.0f;

    bool active = false;
    float activityGain = 0.0f;
    float activityCoeff = 0.001f;

    // Mono sidechain bandpass + envelope
    juce::dsp::IIR::Filter<float> sidechainBPF;
    EnvelopeFollower envelope;

    // Stereo main filters (separate state per channel)
    std::array<juce::dsp::IIR::Filter<float>, 2> mainFilters;

    float currentGainReductionDb = 0.0f;
    float lastAppliedGainDb = 0.0f;
};
