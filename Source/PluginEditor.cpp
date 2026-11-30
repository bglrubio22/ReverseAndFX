#include "PluginEditor.h"
#include "UI/Palette.h"
#include "UI/Logo.h"
#include "UI/Knob.h"
#include "UI/PillToggle.h"
#include "UI/SegmentedSelector.h"
#include "UI/ValueChip.h"
#include "UI/WaveformDisplay.h"
#include "UI/TransportBar.h"

using namespace jeyb;

namespace
{
using APVTS = juce::AudioProcessorValueTreeState;

//==============================================================================
// Layout (base size 620 x 800)
constexpr int kMargin = 24;
constexpr int kContentW = ReverseAndFXEditor::baseWidth - kMargin * 2; // 572

const juce::Rectangle<int> kLogoBounds      { 22, 18, 220, 46 };
const juce::Rectangle<int> kBpmChipBounds   { 250, 22, 78, 42 };
const juce::Rectangle<int> kTsChipBounds    { 334, 22, 78, 42 };
const juce::Rectangle<int> kModeBounds      { 420, 25, 176, 36 };
const juce::Rectangle<int> kDisplayBounds   { kMargin, 84, kContentW, 170 };
const juce::Rectangle<int> kTransportBounds { kMargin, 268, kContentW, 58 };
const juce::Rectangle<int> kPanelBounds     { kMargin, 342, kContentW, 362 };
const juce::Rectangle<float> kHintBounds    { 24.0f, 712.0f, 572.0f, 26.0f };
const juce::Rectangle<float> kFooterBounds  { 0.0f, 756.0f, 620.0f, 44.0f };

// Cards inside a panel (panel coordinates)
const juce::Rectangle<float> kBigCard   { 0.0f, 0.0f, 572.0f, 156.0f };
const juce::Rectangle<float> kLeftCard  { 0.0f, 170.0f, 334.0f, 192.0f };
const juce::Rectangle<float> kRightCard { 346.0f, 170.0f, 226.0f, 192.0f };

void drawCardTitle(juce::Graphics& g, JeyBLookAndFeel& lnf, const juce::String& text, juce::Rectangle<float> card)
{
    g.setColour(Palette::darkPurple);
    g.setFont(lnf.makeFont(10.0f, false, 0.24f));
    g.drawText(text, juce::Rectangle<float>(card.getX() + 20.0f, card.getY() + 14.0f, 200.0f, 14.0f),
               juce::Justification::centredLeft, false);
}

void drawSmallLabel(juce::Graphics& g, JeyBLookAndFeel& lnf, const juce::String& text,
                    juce::Rectangle<float> area, bool enabled = true)
{
    g.setColour(Palette::darkPurple.withAlpha(0.72f * (enabled ? 1.0f : Palette::disabledAlphaVal)));
    g.setFont(lnf.makeFont(8.5f, false, 0.16f));
    g.drawText(text, area, juce::Justification::centredLeft, false);
}

void setupChoiceBox(juce::ComboBox& box, APVTS& apvts, const juce::String& paramId,
                    std::unique_ptr<APVTS::ComboBoxAttachment>& attachment)
{
    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(apvts.getParameter(paramId)))
        box.addItemList(choice->choices, 1);

    box.setJustificationType(juce::Justification::centredLeft);
    attachment = std::make_unique<APVTS::ComboBoxAttachment>(apvts, paramId, box);
}

//==============================================================================
class ReversePanel : public juce::Component
{
public:
    ReversePanel(APVTS& apvts, JeyBLookAndFeel& l)
        : lnf(l),
          typeSelector(apvts, "revType", { "VOCAL", "INSTRUMENT" }, l, 8.5f),
          size(apvts, "revSize", "Size", l, "%", 0),
          tone(apvts, "revTone", "Tone", l, "", 0, true),
          width(apvts, "revWidth", "Width", l, "%", 0),
          tremActive(apvts, "tremActive", "Active", l),
          tremDepth(apvts, "tremDepth", "Depth", l, "%", 0),
          lowCut(apvts, "revLowCut", "Low Cut", l),
          output(apvts, "revOutput", "Output", l, "dB", 1),
          tremActiveParam(apvts.getRawParameterValue("tremActive"))
    {
        setupChoiceBox(lengthBox, apvts, "revLength", lengthAttachment);
        setupChoiceBox(tremRateBox, apvts, "tremRate", tremRateAttachment);

        for (auto* c : std::initializer_list<juce::Component*> { &typeSelector, &lengthBox, &size, &tone, &width,
                                                                 &tremActive, &tremRateBox, &tremDepth,
                                                                 &lowCut, &output })
            addAndMakeVisible(c);

        updateEnablement();
    }

    void updateEnablement()
    {
        const bool on = tremActiveParam != nullptr && tremActiveParam->load() > 0.5f;
        if (tremRateBox.isEnabled() != on || tremDepth.isEnabled() != on)
        {
            tremRateBox.setEnabled(on);
            tremDepth.setEnabled(on);
            repaint();
        }
    }

    void resized() override
    {
        typeSelector.setBounds(572 - 20 - 176, 12, 176, 26);
        lengthBox.setBounds(20, 70, 150, 30);
        size.setBounds(214, 40, 100, 108);
        tone.setBounds(330, 40, 100, 108);
        width.setBounds(446, 40, 100, 108);

        tremActive.setBounds(14, 212, 80, 46);
        tremRateBox.setBounds(20, 290, 140, 30);
        tremDepth.setBounds(196, 222, 110, 110);

        lowCut.setBounds(354, 212, 80, 46);
        output.setBounds(454, 222, 104, 110);
    }

    void paint(juce::Graphics& g) override
    {
        JeyBLookAndFeel::drawCard(g, kBigCard);
        JeyBLookAndFeel::drawCard(g, kLeftCard);
        JeyBLookAndFeel::drawCard(g, kRightCard);

        drawCardTitle(g, lnf, "REVERB", kBigCard);
        drawCardTitle(g, lnf, "TREMOLO", kLeftCard);
        drawCardTitle(g, lnf, "OUTPUT", kRightCard);

        drawSmallLabel(g, lnf, "LENGTH", { 22.0f, 54.0f, 120.0f, 12.0f });
        drawSmallLabel(g, lnf, "RATE", { 22.0f, 274.0f, 120.0f, 12.0f }, tremRateBox.isEnabled());
    }

private:
    JeyBLookAndFeel& lnf;
    SegmentedSelector typeSelector;
    juce::ComboBox lengthBox;
    Knob size, tone, width;
    PillToggle tremActive;
    juce::ComboBox tremRateBox;
    Knob tremDepth;
    PillToggle lowCut;
    Knob output;

    std::unique_ptr<APVTS::ComboBoxAttachment> lengthAttachment, tremRateAttachment;
    std::atomic<float>* tremActiveParam = nullptr;
};

//==============================================================================
class FxPanel : public juce::Component
{
public:
    FxPanel(APVTS& apvts, JeyBLookAndFeel& l)
        : lnf(l),
          repeats(apvts, "stRepeats", "Repeats", l, "", 0),
          build(apvts, "stBuild", "Build", l, "%", 0),
          gate(apvts, "stGate", "Gate", l, "%", 0),
          fadeIn(apvts, "stFadeIn", "Fade In", l, "%", 0),
          filter(apvts, "stFilter", "Filter", l, "%", 0),
          phone(apvts, "stPhone", "Phone", l),
          pan(apvts, "stPan", "Pan", l, "%", 0),
          pitch(apvts, "stPitch", "Pitch", l, "st", 1, false, true),
          lowCut(apvts, "fxLowCut", "Low Cut", l),
          swell(apvts, "fxSwell", "Swell", l, "%", 0),
          output(apvts, "fxOutput", "Output", l, "dB", 1)
    {
        setupChoiceBox(rateBox, apvts, "stRate", rateAttachment);
        setupChoiceBox(reverseBox, apvts, "stReverse", reverseAttachment);

        for (auto* c : std::initializer_list<juce::Component*> { &rateBox, &repeats, &build, &gate, &fadeIn, &filter,
                                                                 &phone, &reverseBox, &pan, &pitch,
                                                                 &lowCut, &swell, &output })
            addAndMakeVisible(c);
    }

    void resized() override
    {
        rateBox.setBounds(20, 70, 130, 30);
        const int knobW = 78;
        const int knobX0 = 166;
        repeats.setBounds(knobX0 + 0 * 80, 40, knobW, 108);
        build.setBounds  (knobX0 + 1 * 80, 40, knobW, 108);
        gate.setBounds   (knobX0 + 2 * 80, 40, knobW, 108);
        fadeIn.setBounds (knobX0 + 3 * 80, 40, knobW, 108);
        filter.setBounds (knobX0 + 4 * 80, 40, knobW, 108);

        phone.setBounds(14, 212, 80, 46);
        reverseBox.setBounds(20, 290, 140, 30);
        pan.setBounds(172, 222, 76, 110);
        pitch.setBounds(250, 222, 76, 110);

        lowCut.setBounds(350, 212, 72, 46);
        swell.setBounds(422, 222, 72, 110);
        output.setBounds(494, 222, 74, 110);
    }

    void paint(juce::Graphics& g) override
    {
        JeyBLookAndFeel::drawCard(g, kBigCard);
        JeyBLookAndFeel::drawCard(g, kLeftCard);
        JeyBLookAndFeel::drawCard(g, kRightCard);

        drawCardTitle(g, lnf, "STUTTER", kBigCard);
        drawCardTitle(g, lnf, "COLOR", kLeftCard);
        drawCardTitle(g, lnf, "OUTPUT", kRightCard);

        drawSmallLabel(g, lnf, "RATE", { 22.0f, 54.0f, 120.0f, 12.0f });
        drawSmallLabel(g, lnf, "REVERSE", { 22.0f, 274.0f, 120.0f, 12.0f });
    }

private:
    JeyBLookAndFeel& lnf;
    juce::ComboBox rateBox;
    Knob repeats, build, gate, fadeIn, filter;
    PillToggle phone;
    juce::ComboBox reverseBox;
    Knob pan, pitch;
    PillToggle lowCut;
    Knob swell, output;

    std::unique_ptr<APVTS::ComboBoxAttachment> rateAttachment, reverseAttachment;
};

//==============================================================================
class MainContent : public juce::Component,
                    private juce::Timer
{
public:
    MainContent(ReverseAndFXProcessor& p, JeyBLookAndFeel& l)
        : processor(p),
          lnf(l),
          logo(l),
          bpmChip(p, l, ValueChip::Kind::Bpm),
          tsChip(p, l, ValueChip::Kind::TimeSig),
          modeSelector(p.getAPVTS(), "mode", { "REVERSE", "FX" }, l, 10.0f),
          display(p, l),
          transport(p, l),
          reversePanel(p.getAPVTS(), l),
          fxPanel(p.getAPVTS(), l)
    {
        setLookAndFeel(&lnf);

        for (auto* c : std::initializer_list<juce::Component*> { &logo, &bpmChip, &tsChip, &modeSelector,
                                                                 &display, &transport })
            addAndMakeVisible(c);

        showingFx = processor.isFxModeActive();
        addChildComponent(reversePanel);
        addChildComponent(fxPanel);
        reversePanel.setVisible(! showingFx);
        fxPanel.setVisible(showingFx);

        updateHint();
        startTimerHz(30);
    }

    ~MainContent() override
    {
        stopTimer();
        auto& animator = juce::Desktop::getInstance().getAnimator();
        animator.cancelAnimation(&reversePanel, false);
        animator.cancelAnimation(&fxPanel, false);
        setLookAndFeel(nullptr);
    }

    void resized() override
    {
        logo.setBounds(kLogoBounds);
        bpmChip.setBounds(kBpmChipBounds);
        tsChip.setBounds(kTsChipBounds);
        modeSelector.setBounds(kModeBounds);
        display.setBounds(kDisplayBounds);
        transport.setBounds(kTransportBounds);
        reversePanel.setBounds(kPanelBounds);
        fxPanel.setBounds(kPanelBounds);
    }

    void paint(juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();

        // Lavender background
        g.setGradientFill(juce::ColourGradient(Palette::lavenderTop, 0.0f, 0.0f,
                                               Palette::lavenderBottom, 0.0f, b.getBottom(), false));
        g.fillAll();

        // Soft white light at the top
        g.setGradientFill(juce::ColourGradient(Palette::white.withAlpha(0.55f), b.getCentreX(), -120.0f,
                                               Palette::white.withAlpha(0.0f), b.getCentreX(), 260.0f, true));
        g.fillRect(b);

        // Hint text
        g.setColour(Palette::darkPurple.withAlpha(0.7f));
        g.setFont(lnf.makeFont(9.5f, false, 0.03f));
        g.drawText(hintText, kHintBounds, juce::Justification::centred, false);

        // Footer bar
        g.setColour(Palette::nightPurple);
        g.fillRect(kFooterBounds);
        g.setColour(Palette::white);
        g.setFont(lnf.makeFont(15.0f, false, 0.12f));
        g.drawText("JEYB REVERSE & FX", kFooterBounds, juce::Justification::centred, false);
    }

private:
    void timerCallback() override
    {
        bpmChip.refresh();
        tsChip.refresh();
        reversePanel.updateEnablement();

        const bool fx = processor.isFxModeActive();
        if (fx != showingFx)
        {
            showingFx = fx;
            auto& animator = juce::Desktop::getInstance().getAnimator();
            juce::Component& incoming = fx ? static_cast<juce::Component&>(fxPanel) : static_cast<juce::Component&>(reversePanel);
            juce::Component& outgoing = fx ? static_cast<juce::Component&>(reversePanel) : static_cast<juce::Component&>(fxPanel);

            animator.fadeOut(&outgoing, 160);
            animator.fadeIn(&incoming, 220);
        }

        updateHint();
    }

    void updateHint()
    {
        juce::String newHint;
        const auto st = processor.getCaptureState();

        if (st == CaptureBuffer::State::Armed)
            newHint = utf8("CAPTURE armado: dale al play en tu DAW (STOP para cancelar)");
        else if (st == CaptureBuffer::State::Recording)
            newHint = utf8("Grabando\xe2\x80\xa6 pulsa STOP (o deja 1,5 s de silencio)");
        else if (! processor.hasCapture())
            newHint = utf8("Captura una voz o instrumento para crear la reverb invertida o los stutters");
        else if (showingFx)
            newHint = utf8("Arrastra DRAG TO DAW a una pista: el stutter termina justo en el ataque de la palabra");
        else
            newHint = utf8("Arrastra DRAG TO DAW a una pista: el swell termina justo en el ataque");

        if (newHint != hintText)
        {
            hintText = newHint;
            repaint(kHintBounds.toNearestInt());
        }
    }

    ReverseAndFXProcessor& processor;
    JeyBLookAndFeel& lnf;

    Logo logo;
    ValueChip bpmChip, tsChip;
    SegmentedSelector modeSelector;
    WaveformDisplay display;
    TransportBar transport;
    ReversePanel reversePanel;
    FxPanel fxPanel;

    bool showingFx = false;
    juce::String hintText;
};
} // namespace

//==============================================================================
ReverseAndFXEditor::ReverseAndFXEditor(ReverseAndFXProcessor& p)
    : AudioProcessorEditor(&p), processorRef(p)
{
    setLookAndFeel(&lnf);

    content = std::make_unique<MainContent>(processorRef, lnf);
    addAndMakeVisible(*content);

    setResizable(true, true);
    setResizeLimits(baseWidth * 3 / 4, baseHeight * 3 / 4, baseWidth * 3 / 2, baseHeight * 3 / 2);
    if (auto* sizeConstrainer = getConstrainer())
        sizeConstrainer->setFixedAspectRatio(static_cast<double>(baseWidth) / static_cast<double>(baseHeight));

    setSize(baseWidth, baseHeight);
}

ReverseAndFXEditor::~ReverseAndFXEditor()
{
    content.reset();
    setLookAndFeel(nullptr);
}

void ReverseAndFXEditor::paint(juce::Graphics& g)
{
    g.fillAll(jeyb::Palette::lavenderBottom);
}

void ReverseAndFXEditor::resized()
{
    if (content == nullptr)
        return;

    const float scale = static_cast<float>(getWidth()) / static_cast<float>(baseWidth);
    content->setTransform(juce::AffineTransform::scale(scale));
    content->setBounds(0, 0, baseWidth, baseHeight);
}
