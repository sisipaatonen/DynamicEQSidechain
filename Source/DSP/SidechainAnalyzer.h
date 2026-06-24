#pragma once
#include <JuceHeader.h>
#include <atomic>
#include <array>

class SidechainAnalyzer
{
public:
    static constexpr int fftOrder = 11;
    static constexpr int fftSize  = 1 << fftOrder;
    static constexpr int numBins  = fftSize / 2 + 1;
    static constexpr int MAX_PEAKS = 8;

    struct PeakInfo
    {
        float frequency = 0.0f;
        float q = 1.5f;
        float magnitudeDb = -100.0f;
    };

    SidechainAnalyzer();

    void prepare(double sampleRate);
    void reset();

    void pushSample(float sample);

    // GUI thread
    bool isNewDataAvailable() const { return newDataReady.load(); }
    void getSpectrumData(float* dest, int count) const;
    float getPeakDb() const { return currentPeakDb.load(); }
    float getFloorDb() const { return currentFloorDb.load(); }
    double getSampleRate() const { return sr; }

    // Audio thread reads (written by audio thread in performFFT)
    int getNumDetectedPeaks() const { return numDetectedPeaks; }
    PeakInfo getDetectedPeak(int index) const;

private:
    void performFFT();
    void detectPeaks();

    double sr = 44100.0;
    juce::dsp::FFT forwardFFT;
    juce::dsp::WindowingFunction<float> window;

    std::array<float, fftSize> fifo {};
    std::array<float, fftSize * 2> fftData {};
    int fifoIndex = 0;

    std::array<float, numBins> displaySpectrum {};
    std::atomic<bool> newDataReady { false };
    std::atomic<float> currentPeakDb { -100.0f };
    std::atomic<float> currentFloorDb { -100.0f };

    // Rolling average spectrum for peak detection
    std::array<float, numBins> rollingSpectrum {};
    bool rollingInitialized = false;

    // Auto-detected peaks
    std::array<PeakInfo, MAX_PEAKS> detectedPeaks {};
    int numDetectedPeaks = 0;
    int framesSinceDetection = 0;
    static constexpr int detectionInterval = 15;
};
