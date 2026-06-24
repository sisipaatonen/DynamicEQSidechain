#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cstring>

SofaProcessor::SofaProcessor()
    : AudioProcessor(BusesProperties()
                     .withInput("Input",     juce::AudioChannelSet::stereo(), true)
                     .withInput("Sidechain", juce::AudioChannelSet::mono(),   false)
                     .withOutput("Output",   juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "PARAMETERS", createParameterLayout())
{
}

SofaProcessor::~SofaProcessor() {}

juce::AudioProcessorValueTreeState::ParameterLayout
SofaProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("amount", 1), "Amount",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 50.0f));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("speed", 1), "Speed",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 50.0f));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("focus", 1), "Focus",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 50.0f));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("sc_low_cut", 1), "SC Low Cut",
        juce::NormalisableRange<float>(20.0f, 2000.0f, 1.0f, 0.3f), 80.0f));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("sc_high_cut", 1), "SC High Cut",
        juce::NormalisableRange<float>(1000.0f, 20000.0f, 1.0f, 0.3f), 12000.0f));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("mix", 1), "Mix",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 100.0f));

    return { params.begin(), params.end() };
}

void SofaProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;

    sidechainConnected.store(false);
    scSilentSampleCount = 0;

    for (auto& band : bands)
        band.prepare(sampleRate);

    analyzer.prepare(sampleRate);

    auto hpCoeffs = juce::dsp::IIR::Coefficients<float>::makeHighPass(sampleRate, 80.0f);
    auto lpCoeffs = juce::dsp::IIR::Coefficients<float>::makeLowPass(sampleRate, 12000.0f);

    for (int ch = 0; ch < 2; ++ch)
    {
        scHighPass[ch].coefficients = hpCoeffs;
        scLowPass[ch].coefficients = lpCoeffs;
        scHighPass[ch].reset();
        scLowPass[ch].reset();
    }

    juce::ignoreUnused(samplesPerBlock);
}

void SofaProcessor::releaseResources()
{
    for (auto& band : bands)
        band.reset();
    analyzer.reset();
}

bool SofaProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;
    if (layouts.getMainInputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

    auto scLayout = layouts.getChannelSet(true, 1);
    if (scLayout != juce::AudioChannelSet::mono() &&
        scLayout != juce::AudioChannelSet::stereo() &&
        scLayout != juce::AudioChannelSet::disabled())
        return false;

    return true;
}

void SofaProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    int numSamples = buffer.getNumSamples();

    // Use getBusBuffer for safe, bounds-checked access to each bus
    auto mainBuf = getBusBuffer(buffer, true,  0);  // main input
    auto scBuf   = getBusBuffer(buffer, true,  1);  // sidechain input
    auto outBuf  = getBusBuffer(buffer, false, 0);  // output

    int mainChannels = mainBuf.getNumChannels();
    int scChannels   = scBuf.getNumChannels();

    // --- Sidechain presence detection ---
    // Many hosts allocate sidechain channels even with no source selected
    // and some (e.g. Logic) mirror the main input to the sidechain bus.
    // We detect both silence and mirrored input to determine true connection.
    bool hasBus = (scChannels > 0);

    if (hasBus)
    {
        float scPeak = 0.0f;
        for (int ch = 0; ch < scChannels; ++ch)
            scPeak = juce::jmax(scPeak, scBuf.getMagnitude(ch, 0, numSamples));

        bool isUsable = false;

        if (scPeak > 1e-6f)
        {
            // Sidechain has audio — check it's not just mirroring the main input
            const float* mainCh0 = mainBuf.getReadPointer(0);
            const float* scCh0   = scBuf.getReadPointer(0);

            bool isMirror = (mainCh0 == scCh0)
                || (std::memcmp(mainCh0, scCh0,
                                sizeof(float) * static_cast<size_t>(numSamples)) == 0);

            isUsable = !isMirror;
        }

        if (isUsable)
        {
            scSilentSampleCount = 0;
            sidechainConnected.store(true);
        }
        else
        {
            scSilentSampleCount += numSamples;
            if (scSilentSampleCount > static_cast<int>(currentSampleRate * 1.5))
                sidechainConnected.store(false);
        }
    }
    else
    {
        scSilentSampleCount = 0;
        sidechainConnected.store(false);
    }

    // No active sidechain → clean passthrough
    if (!sidechainConnected.load())
    {
        for (int ch = mainChannels; ch < buffer.getNumChannels(); ++ch)
            buffer.clear(ch, 0, numSamples);
        return;
    }

    // Build a stereo sidechain buffer from whatever the host gave us (mono or stereo)
    juce::AudioBuffer<float> scStereo(2, numSamples);
    scStereo.copyFrom(0, 0, scBuf, 0, 0, numSamples);
    if (scChannels >= 2)
        scStereo.copyFrom(1, 0, scBuf, 1, 0, numSamples);
    else
        scStereo.copyFrom(1, 0, scBuf, 0, 0, numSamples); // mono → duplicate

    // Dry signal for mix
    juce::AudioBuffer<float> dryBuffer(mainChannels, numSamples);
    for (int ch = 0; ch < mainChannels; ++ch)
        dryBuffer.copyFrom(ch, 0, mainBuf, ch, 0, numSamples);

    // SC pre-filters - user adjustable
    float scLowCut  = apvts.getRawParameterValue("sc_low_cut")->load();
    float scHighCut = apvts.getRawParameterValue("sc_high_cut")->load();

    auto hpCoeffs = juce::dsp::IIR::Coefficients<float>::makeHighPass(currentSampleRate, scLowCut);
    auto lpCoeffs = juce::dsp::IIR::Coefficients<float>::makeLowPass(currentSampleRate, scHighCut);

    for (int ch = 0; ch < 2; ++ch)
    {
        scHighPass[ch].coefficients = hpCoeffs;
        scLowPass[ch].coefficients = lpCoeffs;
    }

    for (int ch = 0; ch < 2; ++ch)
    {
        auto* scData = scStereo.getWritePointer(ch);
        for (int s = 0; s < numSamples; ++s)
        {
            scData[s] = scHighPass[ch].processSample(scData[s]);
            scData[s] = scLowPass[ch].processSample(scData[s]);
        }
    }

    // Feed analyzer
    for (int s = 0; s < numSamples; ++s)
    {
        float scMono = (scStereo.getSample(0, s) + scStereo.getSample(1, s)) * 0.5f;
        analyzer.pushSample(scMono);
    }

    updateBandsFromAnalyzer();
    applyParamsToBands();

    // Process main audio through dynamic EQ bands
    for (int s = 0; s < numSamples; ++s)
    {
        float scMono = (scStereo.getSample(0, s) + scStereo.getSample(1, s)) * 0.5f;
        float mainL = mainBuf.getSample(0, s);
        float mainR = (mainChannels > 1) ? mainBuf.getSample(1, s) : mainL;

        for (auto& band : bands)
            band.processSample(mainL, mainR, scMono);

        mainBuf.setSample(0, s, mainL);
        if (mainChannels > 1)
            mainBuf.setSample(1, s, mainR);
    }

    // Mix
    float mixPct = apvts.getRawParameterValue("mix")->load();
    float wet = mixPct / 100.0f;
    float dry = 1.0f - wet;

    for (int ch = 0; ch < mainChannels; ++ch)
    {
        auto* out = mainBuf.getWritePointer(ch);
        auto* dryData = dryBuffer.getReadPointer(ch);
        for (int s = 0; s < numSamples; ++s)
            out[s] = out[s] * wet + dryData[s] * dry;
    }

    // Clear sidechain channels in the output so they don't leak
    for (int ch = mainChannels; ch < buffer.getNumChannels(); ++ch)
        buffer.clear(ch, 0, numSamples);
}

void SofaProcessor::updateBandsFromAnalyzer()
{
    int peakCount = analyzer.getNumDetectedPeaks();
    numActiveBands = juce::jmin(peakCount, NUM_BANDS);

    float focus = apvts.getRawParameterValue("focus")->load();
    float qMult = juce::jmap(focus, 0.0f, 100.0f, 0.3f, 3.0f);

    for (int i = 0; i < NUM_BANDS; ++i)
    {
        if (i < numActiveBands)
        {
            auto peak = analyzer.getDetectedPeak(i);
            bands[static_cast<size_t>(i)].setFrequency(peak.frequency);
            bands[static_cast<size_t>(i)].setQ(peak.q * qMult);
            bands[static_cast<size_t>(i)].setActive(true);
        }
        else
        {
            bands[static_cast<size_t>(i)].setActive(false);
        }
    }
}

void SofaProcessor::applyParamsToBands()
{
    float amount = apvts.getRawParameterValue("amount")->load();
    float speed  = apvts.getRawParameterValue("speed")->load();

    float threshold = juce::jmap(amount, 0.0f, 100.0f, -15.0f, -55.0f);
    float ratio     = juce::jmap(amount, 0.0f, 100.0f, 2.0f, 8.0f);
    float maxCut    = juce::jmap(amount, 0.0f, 100.0f, 0.0f, -24.0f);

    float attack    = juce::jmap(speed, 0.0f, 100.0f, 80.0f, 1.0f);
    float release   = juce::jmap(speed, 0.0f, 100.0f, 400.0f, 30.0f);

    for (auto& band : bands)
    {
        band.setThresholdDb(threshold);
        band.setRatio(ratio);
        band.setRangeDb(maxCut);
        band.setAttackMs(attack);
        band.setReleaseMs(release);
    }
}

std::array<SofaProcessor::BandDisplayInfo, SofaProcessor::NUM_BANDS>
SofaProcessor::getBandDisplayInfo() const
{
    std::array<BandDisplayInfo, NUM_BANDS> info;
    for (size_t i = 0; i < NUM_BANDS; ++i)
    {
        info[i].frequency = bands[i].getFrequency();
        info[i].q = bands[i].getQ();
        info[i].gainReductionDb = bands[i].getCurrentGainReduction();
    }
    return info;
}

void SofaProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void SofaProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName(apvts.state.getType()))
        apvts.replaceState(juce::ValueTree::fromXml(*xml));
}

juce::AudioProcessorEditor* SofaProcessor::createEditor()
{
    return new SofaEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SofaProcessor();
}
