#pragma once
#include <cmath>

class EnvelopeFollower
{
public:
    EnvelopeFollower() = default;

    void prepare(double sampleRate)
    {
        sr = sampleRate;
        envelope = 0.0;
        recalcCoeffs();
    }

    void setAttackMs(double ms)
    {
        attackMs = ms;
        recalcCoeffs();
    }

    void setReleaseMs(double ms)
    {
        releaseMs = ms;
        recalcCoeffs();
    }

    double process(double input)
    {
        double rectified = std::abs(input);
        if (rectified > envelope)
            envelope = attackCoeff * (envelope - rectified) + rectified;
        else
            envelope = releaseCoeff * (envelope - rectified) + rectified;
        return envelope;
    }

    void reset() { envelope = 0.0; }

private:
    void recalcCoeffs()
    {
        if (sr <= 0.0) return;
        attackCoeff  = std::exp(-1.0 / (sr * attackMs * 0.001));
        releaseCoeff = std::exp(-1.0 / (sr * releaseMs * 0.001));
    }

    double sr = 44100.0;
    double attackMs = 5.0;
    double releaseMs = 50.0;
    double attackCoeff = 0.0;
    double releaseCoeff = 0.0;
    double envelope = 0.0;
};
