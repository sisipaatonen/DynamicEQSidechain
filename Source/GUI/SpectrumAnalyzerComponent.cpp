#include "SpectrumAnalyzerComponent.h"

// Sofa color palette
namespace SofaColors
{
    const juce::Colour cream     (0xFFF3EDE4);
    const juce::Colour beige     (0xFFE2D6C6);
    const juce::Colour olive     (0xFF4A4E46);
    const juce::Colour grayGreen (0xFF7A7F73);
    const juce::Colour teal      (0xFF89B8C2);
    const juce::Colour lavender  (0xFFB998C8);
    const juce::Colour gold      (0xFFE8B86D);
}

SpectrumAnalyzerComponent::SpectrumAnalyzerComponent(SidechainAnalyzer& analyzerRef,
                                                     juce::AudioProcessorValueTreeState& apvtsRef)
    : analyzer(analyzerRef), apvts(apvtsRef)
{
    startTimerHz(30);
}

SpectrumAnalyzerComponent::~SpectrumAnalyzerComponent()
{
    stopTimer();
}

void SpectrumAnalyzerComponent::timerCallback()
{
    if (analyzer.isNewDataAvailable())
        analyzer.getSpectrumData(spectrumData.data(), spectrumSize);

    float peak = analyzer.getPeakDb();
    float floor = analyzer.getFloorDb();

    smoothedPeak = smoothedPeak * 0.93f + peak * 0.07f;
    smoothedFloor = smoothedFloor * 0.93f + floor * 0.07f;

    dbCeiling = juce::jmin(0.0f, smoothedPeak + 6.0f);
    dbFloor = juce::jmax(-100.0f, smoothedFloor - 10.0f);
    if (dbCeiling - dbFloor < 40.0f)
        dbFloor = dbCeiling - 40.0f;

    repaint();
}

void SpectrumAnalyzerComponent::updateBandData(
    const SofaProcessor::BandDisplayInfo* bands, int numActive, int totalBands)
{
    numActiveBands = numActive;
    for (int i = 0; i < juce::jmin(totalBands, maxBands); ++i)
        bandInfo[static_cast<size_t>(i)] = bands[i];
}

void SpectrumAnalyzerComponent::updateFilterFrequencies(float lowCutHz, float highCutHz)
{
    scLowCutFreq = lowCutHz;
    scHighCutFreq = highCutHz;
}

float SpectrumAnalyzerComponent::frequencyToX(float freq, float width) const
{
    float minLog = std::log10(20.0f);
    float maxLog = std::log10(20000.0f);
    float freqLog = std::log10(juce::jlimit(20.0f, 20000.0f, freq));
    return ((freqLog - minLog) / (maxLog - minLog)) * width;
}

float SpectrumAnalyzerComponent::xToFrequency(float x, float width) const
{
    float minLog = std::log10(20.0f);
    float maxLog = std::log10(20000.0f);
    float frac = juce::jlimit(0.0f, 1.0f, x / width);
    return std::pow(10.0f, minLog + frac * (maxLog - minLog));
}

float SpectrumAnalyzerComponent::dbToY(float dB, float height) const
{
    float clamped = juce::jlimit(dbFloor, dbCeiling, dB);
    float normalized = (clamped - dbFloor) / (dbCeiling - dbFloor);
    return height * (1.0f - normalized);
}

float SpectrumAnalyzerComponent::grToY(float grDb, float height) const
{
    float maxGr = -24.0f;
    float normalized = grDb / maxGr;
    normalized = juce::jlimit(0.0f, 1.0f, normalized);
    return normalized * height * 0.45f;
}

void SpectrumAnalyzerComponent::paint(juce::Graphics& g)
{
    using namespace SofaColors;
    auto bounds = getLocalBounds().toFloat();
    float w = bounds.getWidth();
    float h = bounds.getHeight();

    // Warm inset background
    g.setColour(beige.withAlpha(0.5f));
    g.fillRoundedRectangle(bounds, 10.0f);

    // Inner area slightly lighter
    auto inner = bounds.reduced(1.0f);
    juce::ColourGradient bgGrad(cream.darker(0.02f), 0, 0,
                                 beige.withAlpha(0.6f), 0, h, false);
    g.setGradientFill(bgGrad);
    g.fillRoundedRectangle(inner, 9.0f);

    // Subtle inner shadow (top edge)
    g.setColour(olive.withAlpha(0.06f));
    g.drawHorizontalLine(static_cast<int>(bounds.getY() + 2), bounds.getX() + 12, bounds.getRight() - 12);

    auto drawArea = bounds.reduced(4.0f);
    float dw = drawArea.getWidth();
    float dh = drawArea.getHeight();
    float dx = drawArea.getX();
    float dy = drawArea.getY();

    // Frequency grid
    g.setFont(juce::FontOptions("Manrope", 9.0f, juce::Font::plain));
    for (float freq : {100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f})
    {
        float x = dx + frequencyToX(freq, dw);
        g.setColour(olive.withAlpha(0.08f));
        g.drawVerticalLine(static_cast<int>(x), dy, dy + dh);

        g.setColour(olive.withAlpha(0.7f));
        juce::String label = (freq >= 1000.0f)
            ? juce::String(static_cast<int>(freq / 1000)) + "k"
            : juce::String(static_cast<int>(freq));
        g.drawText(label, static_cast<int>(x) - 12, static_cast<int>(dy + dh) - 14, 24, 12,
                   juce::Justification::centred);
    }

    // dB grid
    float dbRange = dbCeiling - dbFloor;
    float dbStep = (dbRange > 60.0f) ? 20.0f : (dbRange > 30.0f) ? 10.0f : 5.0f;
    float dbLine = std::ceil(dbFloor / dbStep) * dbStep;
    while (dbLine <= dbCeiling)
    {
        float y = dy + dbToY(dbLine, dh);
        g.setColour(olive.withAlpha(0.06f));
        g.drawHorizontalLine(static_cast<int>(y), dx, dx + dw);
        g.setColour(olive.withAlpha(0.65f));
        g.drawText(juce::String(static_cast<int>(dbLine)),
                   static_cast<int>(dx) + 4, static_cast<int>(y) - 6, 28, 12,
                   juce::Justification::left);
        dbLine += dbStep;
    }

    float binWidth = static_cast<float>(analyzer.getSampleRate()) /
                     static_cast<float>(SidechainAnalyzer::fftSize);

    // --- Sidechain spectrum (teal) ---
    {
        juce::Path specPath;
        bool started = false;
        for (int i = 1; i < spectrumSize; ++i)
        {
            float freq = static_cast<float>(i) * binWidth;
            if (freq < 20.0f || freq > 20000.0f) continue;

            float x = dx + frequencyToX(freq, dw);
            float y = dy + dbToY(spectrumData[static_cast<size_t>(i)], dh);

            if (!started) { specPath.startNewSubPath(x, y); started = true; }
            else specPath.lineTo(x, y);
        }

        if (started)
        {
            juce::Path fillPath(specPath);
            fillPath.lineTo(dx + dw, dy + dh);
            fillPath.lineTo(dx, dy + dh);
            fillPath.closeSubPath();

            juce::ColourGradient fillGrad(
                teal.withAlpha(0.25f), 0, dy,
                teal.withAlpha(0.04f), 0, dy + dh, false);
            g.setGradientFill(fillGrad);
            g.fillPath(fillPath);

            g.setColour(teal.withAlpha(0.65f));
            g.strokePath(specPath, juce::PathStrokeType(1.5f));
        }
    }

    // --- Gain reduction curve (lavender) ---
    if (numActiveBands > 0)
    {
        juce::Path grPath;
        bool started = false;

        for (float px = 0; px < dw; px += 1.5f)
        {
            float frac = px / dw;
            float minLog = std::log10(20.0f);
            float maxLog = std::log10(20000.0f);
            float freq = std::pow(10.0f, minLog + frac * (maxLog - minLog));

            float totalGrDb = 0.0f;

            for (int b = 0; b < numActiveBands; ++b)
            {
                const auto& bi = bandInfo[static_cast<size_t>(b)];
                if (bi.gainReductionDb >= -0.05f) continue;

                float logRatio = std::log2(freq / bi.frequency);
                float bellWidth = 1.0f / juce::jmax(0.3f, bi.q);
                float bellResp = std::exp(-2.0f * std::pow(logRatio / bellWidth, 2.0f));
                totalGrDb += bi.gainReductionDb * bellResp;
            }

            totalGrDb = juce::jmax(totalGrDb, -24.0f);
            float x = dx + px;
            float y = dy + grToY(totalGrDb, dh);

            if (!started) { grPath.startNewSubPath(x, y); started = true; }
            else grPath.lineTo(x, y);
        }

        if (started)
        {
            juce::Path grFill(grPath);
            grFill.lineTo(dx + dw, dy);
            grFill.lineTo(dx, dy);
            grFill.closeSubPath();

            juce::ColourGradient grGrad(
                lavender.withAlpha(0.2f), 0, dy,
                lavender.withAlpha(0.05f), 0, dy + dh * 0.5f, false);
            g.setGradientFill(grGrad);
            g.fillPath(grFill);

            g.setColour(lavender.withAlpha(0.7f));
            g.strokePath(grPath, juce::PathStrokeType(2.0f));
        }

        // Band dots (gold)
        for (int b = 0; b < numActiveBands; ++b)
        {
            const auto& bi = bandInfo[static_cast<size_t>(b)];
            if (bi.frequency < 20.0f || bi.frequency > 20000.0f) continue;

            float x = dx + frequencyToX(bi.frequency, dw);
            float y = dy + grToY(bi.gainReductionDb, dh);

            // Glow
            g.setColour(gold.withAlpha(0.2f));
            g.fillEllipse(x - 7.0f, y - 7.0f, 14.0f, 14.0f);

            // Dot
            g.setColour(gold);
            g.fillEllipse(x - 3.5f, y - 3.5f, 7.0f, 7.0f);

            // GR label
            if (bi.gainReductionDb < -0.5f)
            {
                g.setColour(olive);
                g.setFont(juce::FontOptions("Manrope", 9.0f, juce::Font::plain));
                g.drawText(juce::String(bi.gainReductionDb, 1),
                           static_cast<int>(x) - 18, static_cast<int>(y) + 9, 36, 11,
                           juce::Justification::centred);
            }
        }
    }

    // --- Sidechain filter zone overlay ---
    {
        float lowX  = dx + frequencyToX(scLowCutFreq, dw);
        float highX = dx + frequencyToX(scHighCutFreq, dw);

        // Shaded regions outside filter range (dimmed-out zones)
        // Left zone: below low cut
        if (lowX > dx)
        {
            juce::Rectangle<float> leftZone(dx, dy, lowX - dx, dh);
            g.setColour(beige.withAlpha(0.45f));
            g.fillRect(leftZone);
        }

        // Right zone: above high cut
        if (highX < dx + dw)
        {
            juce::Rectangle<float> rightZone(highX, dy, (dx + dw) - highX, dh);
            g.setColour(beige.withAlpha(0.45f));
            g.fillRect(rightZone);
        }

        // Vertical line at low cut position
        if (scLowCutFreq > 20.0f)
        {
            // Soft glow
            g.setColour(gold.withAlpha(0.12f));
            g.fillRect(lowX - 3.0f, dy, 6.0f, dh);

            // Line
            g.setColour(gold.withAlpha(0.6f));
            g.drawVerticalLine(static_cast<int>(lowX), dy, dy + dh);

            // Label
            g.setColour(olive.withAlpha(0.8f));
            g.setFont(juce::FontOptions("Manrope", 8.5f, juce::Font::bold));
            juce::String lcLabel = (scLowCutFreq >= 1000.0f)
                ? juce::String(scLowCutFreq / 1000.0f, 1) + "k"
                : juce::String(static_cast<int>(scLowCutFreq));
            g.drawText(lcLabel, static_cast<int>(lowX) - 20, static_cast<int>(dy) + 2, 40, 12,
                       juce::Justification::centred);
        }

        // Vertical line at high cut position
        if (scHighCutFreq < 20000.0f)
        {
            // Soft glow
            g.setColour(gold.withAlpha(0.12f));
            g.fillRect(highX - 3.0f, dy, 6.0f, dh);

            // Line
            g.setColour(gold.withAlpha(0.6f));
            g.drawVerticalLine(static_cast<int>(highX), dy, dy + dh);

            // Label
            g.setColour(olive.withAlpha(0.8f));
            g.setFont(juce::FontOptions("Manrope", 8.5f, juce::Font::bold));
            juce::String hcLabel = (scHighCutFreq >= 1000.0f)
                ? juce::String(scHighCutFreq / 1000.0f, 1) + "k"
                : juce::String(static_cast<int>(scHighCutFreq));
            g.drawText(hcLabel, static_cast<int>(highX) - 20, static_cast<int>(dy) + 2, 40, 12,
                       juce::Justification::centred);
        }
    }
}

SpectrumAnalyzerComponent::DragTarget SpectrumAnalyzerComponent::hitTest(float mouseX) const
{
    auto drawArea = getLocalBounds().toFloat().reduced(4.0f);
    float dx = drawArea.getX();
    float dw = drawArea.getWidth();

    float lowX  = dx + frequencyToX(scLowCutFreq, dw);
    float highX = dx + frequencyToX(scHighCutFreq, dw);

    float distToLow  = std::abs(mouseX - lowX);
    float distToHigh = std::abs(mouseX - highX);

    // Prioritize whichever line is closer when both are within range
    if (distToLow < dragHitZone && distToHigh < dragHitZone)
        return (distToLow <= distToHigh) ? DragTarget::LowCut : DragTarget::HighCut;

    if (distToLow < dragHitZone || mouseX < lowX)
        return DragTarget::LowCut;

    if (distToHigh < dragHitZone || mouseX > highX)
        return DragTarget::HighCut;

    return DragTarget::None;
}

void SpectrumAnalyzerComponent::mouseMove(const juce::MouseEvent& event)
{
    auto drawArea = getLocalBounds().toFloat().reduced(4.0f);
    float dx = drawArea.getX();
    float dw = drawArea.getWidth();

    float lowX  = dx + frequencyToX(scLowCutFreq, dw);
    float highX = dx + frequencyToX(scHighCutFreq, dw);
    float mx = static_cast<float>(event.x);

    if (std::abs(mx - lowX) < dragHitZone || std::abs(mx - highX) < dragHitZone)
        setMouseCursor(juce::MouseCursor::LeftRightResizeCursor);
    else if (mx < lowX || mx > highX)
        setMouseCursor(juce::MouseCursor::LeftRightResizeCursor);
    else
        setMouseCursor(juce::MouseCursor::NormalCursor);
}

void SpectrumAnalyzerComponent::mouseDown(const juce::MouseEvent& event)
{
    currentDrag = hitTest(static_cast<float>(event.x));
}

void SpectrumAnalyzerComponent::mouseDrag(const juce::MouseEvent& event)
{
    if (currentDrag == DragTarget::None) return;

    auto drawArea = getLocalBounds().toFloat().reduced(4.0f);
    float dx = drawArea.getX();
    float dw = drawArea.getWidth();

    float relX = static_cast<float>(event.x) - dx;
    float freq = xToFrequency(relX, dw);

    if (currentDrag == DragTarget::LowCut)
    {
        float clamped = juce::jlimit(20.0f, juce::jmin(2000.0f, scHighCutFreq * 0.95f), freq);
        auto* param = apvts.getParameter("sc_low_cut");
        param->setValueNotifyingHost(param->convertTo0to1(clamped));
        scLowCutFreq = clamped;
    }
    else if (currentDrag == DragTarget::HighCut)
    {
        float clamped = juce::jlimit(juce::jmax(1000.0f, scLowCutFreq * 1.05f), 20000.0f, freq);
        auto* param = apvts.getParameter("sc_high_cut");
        param->setValueNotifyingHost(param->convertTo0to1(clamped));
        scHighCutFreq = clamped;
    }
}

void SpectrumAnalyzerComponent::mouseUp(const juce::MouseEvent&)
{
    currentDrag = DragTarget::None;
}
