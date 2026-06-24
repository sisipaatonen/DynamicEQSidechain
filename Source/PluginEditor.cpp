#include "PluginEditor.h"

// Sofa color palette (shared with SpectrumAnalyzerComponent)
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

// --- Custom LookAndFeel ---

SofaLookAndFeel::SofaLookAndFeel()
{
    using namespace SofaColors;

    // Use a light colour scheme so all default text is dark
    setColourScheme({
        cream,                          // windowBackground
        beige,                          // widgetBackground
        beige,                          // menuBackground
        olive.withAlpha(0.15f),         // outline
        olive,                          // defaultText
        beige.withAlpha(0.4f),          // defaultFill
        olive,                          // highlightedText
        teal.withAlpha(0.3f),           // highlightedFill
        olive                           // menuText
    });

    setColour(juce::Slider::textBoxTextColourId, olive);
    setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour(juce::Slider::textBoxBackgroundColourId, beige.withAlpha(0.4f));
    setColour(juce::Label::textColourId, olive);
    setColour(juce::Label::textWhenEditingColourId, olive);
    setColour(juce::TextEditor::textColourId, olive);
    setColour(juce::TextEditor::backgroundColourId, cream);
    setColour(juce::TextEditor::highlightColourId, teal.withAlpha(0.3f));
    setColour(juce::TextEditor::highlightedTextColourId, olive);
}

void SofaLookAndFeel::drawRotarySlider(juce::Graphics& g, int x, int y,
                                        int width, int height,
                                        float sliderPos,
                                        float rotaryStartAngle,
                                        float rotaryEndAngle,
                                        juce::Slider&)
{
    using namespace SofaColors;

    float diameter = static_cast<float>(juce::jmin(width, height)) * 0.72f;
    float radius = diameter * 0.5f;
    float cx = static_cast<float>(x) + static_cast<float>(width) * 0.5f;
    float cy = static_cast<float>(y) + static_cast<float>(height) * 0.5f - 4.0f;
    float arcThickness = 3.0f;

    float startAngle = rotaryStartAngle;
    float endAngle = rotaryEndAngle;
    float angle = startAngle + sliderPos * (endAngle - startAngle);

    // Track background - warm beige
    juce::Path bgArc;
    bgArc.addCentredArc(cx, cy, radius, radius, 0.0f, startAngle, endAngle, true);
    g.setColour(beige);
    g.strokePath(bgArc, juce::PathStrokeType(arcThickness + 2.0f,
                 juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Active arc - gold gradient
    if (sliderPos > 0.001f)
    {
        juce::Path activeArc;
        activeArc.addCentredArc(cx, cy, radius, radius, 0.0f, startAngle, angle, true);

        juce::ColourGradient arcGrad(
            gold, cx - radius, cy,
            gold.brighter(0.3f), cx + radius, cy, false);
        g.setGradientFill(arcGrad);
        g.strokePath(activeArc, juce::PathStrokeType(arcThickness,
                     juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // Indicator dot at current position
    float dotRadius = 4.5f;
    float dotX = cx + (radius + 1.0f) * std::cos(angle - juce::MathConstants<float>::halfPi);
    float dotY = cy + (radius + 1.0f) * std::sin(angle - juce::MathConstants<float>::halfPi);

    // Glow
    g.setColour(gold.withAlpha(0.2f));
    g.fillEllipse(dotX - dotRadius * 2.0f, dotY - dotRadius * 2.0f,
                  dotRadius * 4.0f, dotRadius * 4.0f);

    // Dot
    g.setColour(olive);
    g.fillEllipse(dotX - dotRadius, dotY - dotRadius,
                  dotRadius * 2.0f, dotRadius * 2.0f);
}

// --- Editor ---

SofaEditor::SofaEditor(SofaProcessor& p)
    : AudioProcessorEditor(&p),
      processorRef(p),
      spectrumAnalyzer(p.getAnalyzer(), p.getAPVTS())
{
    setLookAndFeel(&customLookAndFeel);

    using namespace SofaColors;

    // Title
    titleLabel.setText("sofa", juce::dontSendNotification);
    titleLabel.setFont(juce::FontOptions("Sora", 26.0f, juce::Font::bold));
    titleLabel.setColour(juce::Label::textColourId, olive);
    titleLabel.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(titleLabel);

    addAndMakeVisible(spectrumAnalyzer);

    // Main creative controls
    setupKnob(amountSlider,    amountLabel,    "AMOUNT",   "%");
    setupKnob(speedSlider,     speedLabel,     "SPEED",    "%");
    setupKnob(focusSlider,     focusLabel,     "FOCUS",    "%");

    // Sidechain filter controls
    setupKnob(scLowCutSlider,  scLowCutLabel,  "LOW CUT",  " Hz");
    setupKnob(scHighCutSlider, scHighCutLabel, "HIGH CUT", " Hz");

    // Mix
    setupKnob(mixSlider,       mixLabel,       "MIX",      "%");

    auto& apvts = processorRef.getAPVTS();
    amountAttach    = std::make_unique<Attachment>(apvts, "amount",      amountSlider);
    speedAttach     = std::make_unique<Attachment>(apvts, "speed",       speedSlider);
    focusAttach     = std::make_unique<Attachment>(apvts, "focus",       focusSlider);
    scLowCutAttach  = std::make_unique<Attachment>(apvts, "sc_low_cut",  scLowCutSlider);
    scHighCutAttach = std::make_unique<Attachment>(apvts, "sc_high_cut", scHighCutSlider);
    mixAttach       = std::make_unique<Attachment>(apvts, "mix",         mixSlider);

    startTimerHz(30);
    setSize(800, 460);
}

SofaEditor::~SofaEditor()
{
    setLookAndFeel(nullptr);
    stopTimer();
}

void SofaEditor::setupKnob(juce::Slider& slider, juce::Label& label,
                              const juce::String& text, const juce::String& suffix)
{
    using namespace SofaColors;

    slider.setLookAndFeel(&customLookAndFeel);
    slider.setColour(juce::Slider::textBoxTextColourId, olive);
    slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 60, 16);
    slider.setTextValueSuffix(suffix);
    addAndMakeVisible(slider);

    label.setText(text, juce::dontSendNotification);
    label.setFont(juce::FontOptions("Manrope", 10.0f, juce::Font::bold));
    label.setColour(juce::Label::textColourId, olive);
    label.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(label);
}

void SofaEditor::timerCallback()
{
    bool scNow = processorRef.isSidechainConnected();
    if (scNow != sidechainActive)
    {
        sidechainActive = scNow;

        amountSlider.setEnabled(sidechainActive);
        speedSlider.setEnabled(sidechainActive);
        focusSlider.setEnabled(sidechainActive);
        scLowCutSlider.setEnabled(sidechainActive);
        scHighCutSlider.setEnabled(sidechainActive);
        mixSlider.setEnabled(sidechainActive);
        spectrumAnalyzer.setEnabled(sidechainActive);

        repaint();
    }

    if (sidechainActive)
    {
        auto info = processorRef.getBandDisplayInfo();
        spectrumAnalyzer.updateBandData(info.data(),
                                         processorRef.getNumActiveBands(),
                                         SofaProcessor::NUM_BANDS);

        auto& apvts = processorRef.getAPVTS();
        float lowCut  = apvts.getRawParameterValue("sc_low_cut")->load();
        float highCut = apvts.getRawParameterValue("sc_high_cut")->load();
        spectrumAnalyzer.updateFilterFrequencies(lowCut, highCut);
    }
}

void SofaEditor::paint(juce::Graphics& g)
{
    using namespace SofaColors;

    // Main background - warm cream
    g.fillAll(cream);

    // Subtle gradient overlay for depth
    juce::ColourGradient bgGrad(cream, 0, 0,
                                 cream.darker(0.04f), 0,
                                 static_cast<float>(getHeight()), false);
    g.setGradientFill(bgGrad);
    g.fillAll();

    // Subtle divider line above controls
    auto dividerY = getHeight() - 148;
    g.setColour(beige);
    g.drawHorizontalLine(dividerY, 20.0f, static_cast<float>(getWidth()) - 20.0f);

    // Subtitle
    g.setColour(grayGreen);
    g.setFont(juce::FontOptions("Manrope", 9.0f, juce::Font::plain));
    g.drawText("SIDECHAIN DYNAMIC EQ", 0, 36, getWidth(), 14, juce::Justification::centred);

    // Separator dots between control groups
    int controlY = getHeight() - 132;
    float dotCenterY = static_cast<float>(controlY) + 52.0f;

    // Dot between Focus and Low Cut
    float dotX1 = static_cast<float>(getWidth()) * 0.5f - 30.0f;
    g.setColour(beige.darker(0.1f));
    g.fillEllipse(dotX1 - 2.0f, dotCenterY - 2.0f, 4.0f, 4.0f);

    // Dot between High Cut and Mix
    float dotX2 = static_cast<float>(getWidth()) * 0.5f + 26.0f;
    g.fillEllipse(dotX2 - 2.0f, dotCenterY - 2.0f, 4.0f, 4.0f);

}

void SofaEditor::paintOverChildren(juce::Graphics& g)
{
    using namespace SofaColors;

    if (!sidechainActive)
    {
        // Semi-transparent overlay covering everything
        g.setColour(cream.withAlpha(0.92f));
        g.fillAll();

        // Title still visible
        g.setColour(olive);
        g.setFont(juce::FontOptions("Sora", 26.0f, juce::Font::bold));
        g.drawText("sofa", 0, 30, getWidth(), 36, juce::Justification::centred);

        g.setColour(grayGreen);
        g.setFont(juce::FontOptions("Manrope", 9.0f, juce::Font::plain));
        g.drawText("SIDECHAIN DYNAMIC EQ", 0, 36, getWidth(), 14, juce::Justification::centred);

        float cx = static_cast<float>(getWidth()) * 0.5f;
        float cy = static_cast<float>(getHeight()) * 0.5f - 10.0f;

        // Card
        auto cardBounds = juce::Rectangle<float>(cx - 190.0f, cy - 70.0f, 380.0f, 160.0f);
        g.setColour(beige.withAlpha(0.75f));
        g.fillRoundedRectangle(cardBounds, 14.0f);
        g.setColour(olive.withAlpha(0.12f));
        g.drawRoundedRectangle(cardBounds, 14.0f, 1.0f);

        int cardX = static_cast<int>(cardBounds.getX());
        int cardY = static_cast<int>(cardBounds.getY());
        int cardW = static_cast<int>(cardBounds.getWidth());

        // Arrow icon
        g.setColour(gold);
        juce::Path arrow;
        float arrowCx = cx;
        float arrowCy = static_cast<float>(cardY) + 30.0f;
        arrow.addArrow({arrowCx - 16.0f, arrowCy, arrowCx + 16.0f, arrowCy}, 2.5f, 8.0f, 6.0f);
        g.fillPath(arrow);

        // Main message
        g.setColour(olive);
        g.setFont(juce::FontOptions("Manrope", 16.0f, juce::Font::bold));
        g.drawText("Select a sidechain input",
                   cardX, cardY + 46, cardW, 24, juce::Justification::centred);

        // Instructions
        g.setColour(grayGreen);
        g.setFont(juce::FontOptions("Manrope", 12.0f, juce::Font::plain));
        g.drawText("Route your vocal or lead track to this",
                   cardX, cardY + 78, cardW, 18, juce::Justification::centred);
        g.drawText("plugin's sidechain input to begin processing.",
                   cardX, cardY + 98, cardW, 18, juce::Justification::centred);

        // DAW hints
        g.setColour(grayGreen.withAlpha(0.7f));
        g.setFont(juce::FontOptions("Manrope", 10.0f, juce::Font::plain));
        g.drawText("Logic: Side Chain menu  \xC2\xB7  Ableton: Sidechain section in plugin",
                   cardX, cardY + 124, cardW, 14, juce::Justification::centred);
    }
}

void SofaEditor::resized()
{
    auto area = getLocalBounds();

    // Title
    titleLabel.setBounds(area.removeFromTop(40));

    // Subtitle takes 14px (drawn in paint)
    area.removeFromTop(14);

    // Bottom: controls area (148px)
    auto controlArea = area.removeFromBottom(148);

    // Spectrum gets the rest
    auto specArea = area.reduced(12, 4);
    spectrumAnalyzer.setBounds(specArea);

    // Layout 6 knobs: [Amount Speed Focus] · [LowCut HighCut] · [Mix]
    int knobW = 90;
    int knobH = 88;
    int labelH = 16;
    int gapInGroup = 6;
    int gapBetweenGroups = 32;

    // Calculate total width
    int group1W = knobW * 3 + gapInGroup * 2;          // Amount, Speed, Focus
    int group2W = knobW * 2 + gapInGroup;               // Low Cut, High Cut
    int group3W = knobW;                                  // Mix
    int totalW = group1W + gapBetweenGroups + group2W + gapBetweenGroups + group3W;

    int startX = (controlArea.getWidth() - totalW) / 2;
    int knobY = controlArea.getY() + 16;

    auto placeKnob = [&](juce::Slider& slider, juce::Label& label, int x)
    {
        label.setBounds(x, knobY, knobW, labelH);
        slider.setBounds(x, knobY + labelH, knobW, knobH);
    };

    // Group 1: creative controls
    int x = startX;
    placeKnob(amountSlider, amountLabel, x);
    x += knobW + gapInGroup;
    placeKnob(speedSlider, speedLabel, x);
    x += knobW + gapInGroup;
    placeKnob(focusSlider, focusLabel, x);

    // Group 2: sidechain filters
    x += knobW + gapBetweenGroups;
    placeKnob(scLowCutSlider, scLowCutLabel, x);
    x += knobW + gapInGroup;
    placeKnob(scHighCutSlider, scHighCutLabel, x);

    // Group 3: mix
    x += knobW + gapBetweenGroups;
    placeKnob(mixSlider, mixLabel, x);
}
