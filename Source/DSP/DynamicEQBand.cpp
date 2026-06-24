#include "DynamicEQBand.h"

void DynamicEQBand::prepare(double sampleRate)
{
    sr = sampleRate;

    sidechainBPF.reset();
    mainFilters[0].reset();
    mainFilters[1].reset();
    envelope.prepare(sampleRate);
    envelope.setAttackMs(5.0);
    envelope.setReleaseMs(50.0);

    activityGain = 0.0f;
    activityCoeff = 1.0f - static_cast<float>(std::exp(-1.0 / (sampleRate * 0.03)));
    currentGainReductionDb = 0.0f;
    lastAppliedGainDb = 0.0f;

    updateFilters();
}

void DynamicEQBand::reset()
{
    sidechainBPF.reset();
    mainFilters[0].reset();
    mainFilters[1].reset();
    envelope.reset();
    currentGainReductionDb = 0.0f;
    lastAppliedGainDb = 0.0f;
    activityGain = 0.0f;
}

void DynamicEQBand::setFrequency(float hz)
{
    if (std::abs(frequency - hz) > 0.5f)
    {
        frequency = hz;
        updateFilters();
    }
}

void DynamicEQBand::setQ(float q)
{
    if (std::abs(qFactor - q) > 0.01f)
    {
        qFactor = q;
        updateFilters();
    }
}

void DynamicEQBand::updateFilters()
{
    if (sr <= 0.0) return;

    float safeFreq = juce::jlimit(20.0f, static_cast<float>(sr * 0.45), frequency);
    float safeQ = juce::jlimit(0.1f, 10.0f, qFactor);

    auto bpCoeffs = juce::dsp::IIR::Coefficients<float>::makeBandPass(sr, safeFreq, safeQ);
    sidechainBPF.coefficients = bpCoeffs;

    // Reset main filter coefficients to unity at current frequency
    auto bellCoeffs = juce::dsp::IIR::Coefficients<float>::makePeakFilter(sr, safeFreq, safeQ, 1.0f);
    mainFilters[0].coefficients = bellCoeffs;
    mainFilters[1].coefficients = bellCoeffs;
    lastAppliedGainDb = 0.0f;
}

void DynamicEQBand::processSample(float& mainL, float& mainR, float scMono)
{
    // Smooth activity ramp
    float target = active ? 1.0f : 0.0f;
    activityGain += (target - activityGain) * activityCoeff;

    // Skip processing if fully inactive
    if (activityGain < 0.001f)
    {
        currentGainReductionDb = 0.0f;
        // Still process through filters to maintain state
        mainL = mainFilters[0].processSample(mainL);
        mainR = mainFilters[1].processSample(mainR);
        return;
    }

    // Bandpass filter the sidechain
    float filteredSC = sidechainBPF.processSample(scMono);

    // Envelope follow
    double envLevel = envelope.process(static_cast<double>(filteredSC));
    float envDb = juce::Decibels::gainToDecibels(static_cast<float>(envLevel), -100.0f);

    // Compute gain reduction
    float grDb = computeGainReduction(envDb) * activityGain;
    currentGainReductionDb = grDb;

    // Only update main filter coefficients when gain changes enough
    if (std::abs(grDb - lastAppliedGainDb) > 0.3f)
    {
        lastAppliedGainDb = grDb;

        float safeFreq = juce::jlimit(20.0f, static_cast<float>(sr * 0.45), frequency);
        float safeQ = juce::jlimit(0.1f, 10.0f, qFactor);

        float linearGain = (std::abs(grDb) < 0.01f) ? 1.0f : juce::Decibels::decibelsToGain(grDb);
        auto bellCoeffs = juce::dsp::IIR::Coefficients<float>::makePeakFilter(sr, safeFreq, safeQ, linearGain);
        mainFilters[0].coefficients = bellCoeffs;
        mainFilters[1].coefficients = bellCoeffs;
    }

    mainL = mainFilters[0].processSample(mainL);
    mainR = mainFilters[1].processSample(mainR);
}

float DynamicEQBand::computeGainReduction(float sidechainLevelDb)
{
    if (sidechainLevelDb <= thresholdDb)
        return 0.0f;

    float overDb = sidechainLevelDb - thresholdDb;
    float reductionDb = -(overDb - overDb / ratio);
    reductionDb = juce::jmax(reductionDb, rangeDb);

    return reductionDb;
}
