#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "GUI/SpectrumAnalyzerComponent.h"

class SofaLookAndFeel : public juce::LookAndFeel_V4
{
public:
    SofaLookAndFeel();

    void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                          float sliderPosProportional, float rotaryStartAngle,
                          float rotaryEndAngle, juce::Slider& slider) override;
};

class SofaEditor : public juce::AudioProcessorEditor,
                    public juce::Timer
{
public:
    explicit SofaEditor(SofaProcessor&);
    ~SofaEditor() override;

    void paint(juce::Graphics&) override;
    void paintOverChildren(juce::Graphics&) override;
    void resized() override;
    void timerCallback() override;

private:
    SofaProcessor& processorRef;
    SofaLookAndFeel customLookAndFeel;

    SpectrumAnalyzerComponent spectrumAnalyzer;

    juce::Slider amountSlider, speedSlider, focusSlider;
    juce::Slider scLowCutSlider, scHighCutSlider;
    juce::Slider mixSlider;

    juce::Label amountLabel, speedLabel, focusLabel;
    juce::Label scLowCutLabel, scHighCutLabel;
    juce::Label mixLabel;
    juce::Label titleLabel;

    using Attachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    std::unique_ptr<Attachment> amountAttach, speedAttach, focusAttach;
    std::unique_ptr<Attachment> scLowCutAttach, scHighCutAttach;
    std::unique_ptr<Attachment> mixAttach;

    void setupKnob(juce::Slider& slider, juce::Label& label, const juce::String& text,
                   const juce::String& suffix);

    bool sidechainActive = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SofaEditor)
};
