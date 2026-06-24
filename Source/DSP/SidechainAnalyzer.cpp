#include "SidechainAnalyzer.h"
#include <algorithm>
#include <cmath>

SidechainAnalyzer::SidechainAnalyzer()
    : forwardFFT(fftOrder),
      window(static_cast<size_t>(fftSize), juce::dsp::WindowingFunction<float>::hann)
{
}

void SidechainAnalyzer::prepare(double sampleRate)
{
    sr = sampleRate;
    reset();
}

void SidechainAnalyzer::reset()
{
    fifo.fill(0.0f);
    fftData.fill(0.0f);
    displaySpectrum.fill(0.0f);
    rollingSpectrum.fill(0.0f);
    rollingInitialized = false;
    fifoIndex = 0;
    numDetectedPeaks = 0;
    framesSinceDetection = 0;
    newDataReady.store(false);
    currentPeakDb.store(-100.0f);
    currentFloorDb.store(-100.0f);
}

void SidechainAnalyzer::pushSample(float sample)
{
    fifo[static_cast<size_t>(fifoIndex++)] = sample;

    if (fifoIndex >= fftSize)
    {
        fifoIndex = 0;
        performFFT();
    }
}

SidechainAnalyzer::PeakInfo SidechainAnalyzer::getDetectedPeak(int index) const
{
    if (index >= 0 && index < numDetectedPeaks)
        return detectedPeaks[static_cast<size_t>(index)];
    return {};
}

void SidechainAnalyzer::performFFT()
{
    std::copy(fifo.begin(), fifo.end(), fftData.begin());
    std::fill(fftData.begin() + fftSize, fftData.end(), 0.0f);

    window.multiplyWithWindowingTable(fftData.data(), static_cast<size_t>(fftSize));
    forwardFFT.performFrequencyOnlyForwardTransform(fftData.data());

    float peakVal = -100.0f;
    float floorVal = 0.0f;
    constexpr float rollingAlpha = 0.05f;

    for (size_t i = 0; i < static_cast<size_t>(numBins); ++i)
    {
        float mag = fftData[i];

        // Display spectrum: fast attack, slower release
        float prev = displaySpectrum[i];
        if (mag > prev)
            displaySpectrum[i] = prev * 0.3f + mag * 0.7f;
        else
            displaySpectrum[i] = prev * 0.85f + mag * 0.15f;

        // Rolling average for peak detection
        if (!rollingInitialized)
            rollingSpectrum[i] = mag;
        else
            rollingSpectrum[i] = rollingAlpha * mag + (1.0f - rollingAlpha) * rollingSpectrum[i];

        // Track peak/floor for auto-scaling
        float dbVal = juce::Decibels::gainToDecibels(displaySpectrum[i], -100.0f);
        if (dbVal > peakVal) peakVal = dbVal;
        if (i > 1 && dbVal < floorVal && dbVal > -99.0f) floorVal = dbVal;
    }

    rollingInitialized = true;
    currentPeakDb.store(peakVal);
    currentFloorDb.store(floorVal);
    newDataReady.store(true);

    // Auto-detect peaks periodically
    if (++framesSinceDetection >= detectionInterval)
    {
        framesSinceDetection = 0;
        detectPeaks();
    }
}

void SidechainAnalyzer::getSpectrumData(float* dest, int count) const
{
    int n = juce::jmin(count, numBins);
    for (int i = 0; i < n; ++i)
        dest[i] = juce::Decibels::gainToDecibels(displaySpectrum[static_cast<size_t>(i)], -100.0f);
}

void SidechainAnalyzer::detectPeaks()
{
    float binWidth = static_cast<float>(sr) / static_cast<float>(fftSize);

    std::array<float, numBins> specDb {};
    for (size_t i = 0; i < static_cast<size_t>(numBins); ++i)
        specDb[i] = juce::Decibels::gainToDecibels(rollingSpectrum[i], -100.0f);

    int minBin = juce::jmax(2, static_cast<int>(80.0f / binWidth));
    int maxBin = juce::jmin(static_cast<int>(10000.0f / binWidth), numBins - 2);

    // Smooth to reduce noise
    std::array<float, numBins> smoothed {};
    for (int i = minBin; i <= maxBin; ++i)
    {
        size_t idx = static_cast<size_t>(i);
        smoothed[idx] = (specDb[idx - 1] + specDb[idx] * 2.0f + specDb[idx + 1]) / 4.0f;
    }

    struct RawPeak { int bin; float db; };
    std::vector<RawPeak> rawPeaks;

    for (int i = minBin + 1; i < maxBin; ++i)
    {
        size_t idx = static_cast<size_t>(i);
        if (smoothed[idx] > smoothed[idx - 1] &&
            smoothed[idx] > smoothed[idx + 1] &&
            smoothed[idx] > -70.0f)
        {
            float farAvg = (smoothed[static_cast<size_t>(juce::jmax(minBin, i - 4))] +
                            smoothed[static_cast<size_t>(juce::jmin(maxBin, i + 4))]) * 0.5f;
            if (smoothed[idx] - farAvg > 2.0f)
                rawPeaks.push_back({ i, smoothed[idx] });
        }
    }

    std::sort(rawPeaks.begin(), rawPeaks.end(),
              [](const RawPeak& a, const RawPeak& b) { return a.db > b.db; });

    int count = 0;
    PeakInfo newPeaks[MAX_PEAKS];

    for (const auto& rp : rawPeaks)
    {
        if (count >= MAX_PEAKS) break;

        float freq = static_cast<float>(rp.bin) * binWidth;

        bool tooClose = false;
        for (int j = 0; j < count; ++j)
        {
            float r = freq / newPeaks[j].frequency;
            if (r < 1.26f && r > 0.794f)
            {
                tooClose = true;
                break;
            }
        }
        if (tooClose) continue;

        float peakDb = smoothed[static_cast<size_t>(rp.bin)];
        float thresh = peakDb - 3.0f;

        int loBin = rp.bin;
        while (loBin > minBin && smoothed[static_cast<size_t>(loBin)] > thresh) --loBin;
        int hiBin = rp.bin;
        while (hiBin < maxBin && smoothed[static_cast<size_t>(hiBin)] > thresh) ++hiBin;

        float bw = static_cast<float>(hiBin - loBin) * binWidth;
        float q = (bw > 0.0f) ? (freq / bw) : 2.0f;
        q = juce::jlimit(0.5f, 6.0f, q);

        newPeaks[count++] = { freq, q, rp.db };
    }

    std::sort(newPeaks, newPeaks + count,
              [](const PeakInfo& a, const PeakInfo& b) { return a.frequency < b.frequency; });

    for (int i = 0; i < count; ++i)
        detectedPeaks[static_cast<size_t>(i)] = newPeaks[i];
    numDetectedPeaks = count;
}
