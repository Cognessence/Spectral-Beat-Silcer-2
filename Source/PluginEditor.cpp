#include "PluginEditor.h"

using namespace sbs;

namespace
{
const juce::Colour kBg      { 0xff0e1116 };
const juce::Colour kPanel   { 0xff171c24 };
const juce::Colour kLine    { 0xff2a3340 };
const juce::Colour kAccent  { 0xff3fe0c5 };
const juce::Colour kHot     { 0xffff5d8f };
const juce::Colour kText    { 0xffd7dde6 };
const juce::Colour kDim     { 0xff7d8896 };

juce::Colour modeColour (int m)
{
    switch (m)
    {
        case Repeat:   return juce::Colour (0xff3fa7ff);
        case Reverse:  return juce::Colour (0xffb06bff);
        case Pitch:    return juce::Colour (0xffffb13f);
        case TapeStop: return juce::Colour (0xffff7a3f);
        case Scatter:  return juce::Colour (0xff4fe07a);
        case Gate:     return juce::Colour (0xffe6e04a);
        case Burst:    return juce::Colour (0xffff4f6e);
        default:       return juce::Colour (0xff3a4452);
    }
}
}

SpectralBeatSlicerEditor::SpectralBeatSlicerEditor (SpectralBeatSlicerProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    lnf.setColour (juce::Slider::rotarySliderFillColourId, kAccent);
    lnf.setColour (juce::Slider::rotarySliderOutlineColourId, kLine);
    lnf.setColour (juce::Slider::thumbColourId, kText);
    lnf.setColour (juce::Slider::textBoxTextColourId, kText);
    lnf.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    lnf.setColour (juce::Slider::trackColourId, kAccent);
    lnf.setColour (juce::Slider::backgroundColourId, kLine);
    lnf.setColour (juce::Label::textColourId, kText);
    lnf.setColour (juce::ComboBox::backgroundColourId, kPanel);
    lnf.setColour (juce::ComboBox::textColourId, kText);
    lnf.setColour (juce::ComboBox::outlineColourId, kLine);
    lnf.setColour (juce::ComboBox::arrowColourId, kAccent);
    lnf.setColour (juce::PopupMenu::backgroundColourId, kPanel);
    lnf.setColour (juce::PopupMenu::textColourId, kText);
    lnf.setColour (juce::PopupMenu::highlightedBackgroundColourId, kAccent.darker (0.5f));
    lnf.setColour (juce::TextButton::buttonColourId, kPanel);
    lnf.setColour (juce::TextButton::textColourOffId, kText);
    lnf.setColour (juce::ToggleButton::textColourId, kText);
    lnf.setColour (juce::ToggleButton::tickColourId, kAccent);
    setLookAndFeel (&lnf);

    addKnob (kMix, "mix", "Mix");
    addKnob (kOut, "out", "Output", " dB");
    addKnob (kSwing, "swing", "Swing");
    addKnob (kDeclick, "declick", "Declick", " ms");
    addKnob (kVar, "variation", "Variation");
    addKnob (kSeed, "seed", "Seed");
    addKnob (kSpecChance, "specChance", "Spec Chance");
    addKnob (kDecay, "decay", "Rep. Decay", " dB");
    addCombo (cStepSize, "stepSize", "Step Size");
    addCombo (cEvolve, "evolve", "Evolve");

    sPatLen.setSliderStyle (juce::Slider::LinearHorizontal);
    sPatLen.setTextBoxStyle (juce::Slider::TextBoxRight, false, 36, 20);
    addAndMakeVisible (sPatLen);
    aPatLen = std::make_unique<SliderAtt> (proc.apvts, "patLen", sPatLen);
    lPatLen.setText ("Pattern length", juce::dontSendNotification);
    lPatLen.setColour (juce::Label::textColourId, kDim);
    addAndMakeVisible (lPatLen);

    addKnob (kFb, "fbAmt", "Feedback");
    addKnob (kFbTone, "fbTone", "FB Tone", " Hz");
    addKnob (kFbDrive, "fbDrive", "FB Drive");
    addCombo (cFbTime, "fbTime", "FB Time");
    addAndMakeVisible (bSafety);
    aSafety = std::make_unique<ButtonAtt> (proc.apvts, "safety", bSafety);

    addKnob (kSAmount, "sAmount", "Amount");
    addKnob (kSThresh, "sThresh", "Threshold", " dB");
    addKnob (kSFloor, "sFloor", "Floor", " dB");
    addKnob (kSHollow, "sHollow", "Hollow");
    addKnob (kSSmear, "sSmear", "Smear");
    addKnob (kSShift, "sShift", "Bin Shift");
    addCombo (cSMode, "sMode", "Mode");
    addCombo (cSSize, "sSize", "FFT Size");

    addAndMakeVisible (cStepMode.box); addAndMakeVisible (cStepMode.label);
    addAndMakeVisible (cStepRate.box); addAndMakeVisible (cStepRate.label);
    addAndMakeVisible (cStepSpec.box); addAndMakeVisible (cStepSpec.label);
    addAndMakeVisible (kStepAmount.slider); addAndMakeVisible (kStepAmount.label);
    for (auto* l : { &cStepMode.label, &cStepRate.label, &cStepSpec.label, &kStepAmount.label })
    {
        l->setColour (juce::Label::textColourId, kDim);
        l->setJustificationType (juce::Justification::centredLeft);
    }
    cStepMode.label.setText ("Mode", juce::dontSendNotification);
    cStepRate.label.setText ("Slice rate", juce::dontSendNotification);
    cStepSpec.label.setText ("Spectral", juce::dontSendNotification);
    kStepAmount.label.setText ("Amount", juce::dontSendNotification);
    for (int i = 0; i < NumModes; ++i) cStepMode.box.addItem (kModeNames[i], i + 1);
    for (int i = 0; i < kNumRates; ++i) cStepRate.box.addItem (kRates[i].name, i + 1);
    for (int i = 0; i < 3; ++i) cStepSpec.box.addItem (kStepSpecNames[i], i + 1);
    kStepAmount.slider.setSliderStyle (juce::Slider::LinearHorizontal);
    kStepAmount.slider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 44, 20);
    lStepTitle.setFont (juce::FontOptions (16.0f, juce::Font::bold));
    lStepTitle.setColour (juce::Label::textColourId, kAccent);
    addAndMakeVisible (lStepTitle);

    addAndMakeVisible (bRandom);
    addAndMakeVisible (bClear);
    bRandom.onClick = [this] { randomisePattern(); };
    bClear.onClick = [this] { clearPattern(); };

    lStatus.setColour (juce::Label::textColourId, kDim);
    lStatus.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (lStatus);

    selectStep (0);
    setSize (1040, 700);
    startTimerHz (30);
}

SpectralBeatSlicerEditor::~SpectralBeatSlicerEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void SpectralBeatSlicerEditor::addKnob (Knob& k, const juce::String& id, const juce::String& name, const juce::String& suffix)
{
    k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 16);
    k.slider.setTextValueSuffix (suffix);
    k.label.setText (name, juce::dontSendNotification);
    k.label.setJustificationType (juce::Justification::centred);
    k.label.setColour (juce::Label::textColourId, kDim);
    addAndMakeVisible (k.slider);
    addAndMakeVisible (k.label);
    k.att = std::make_unique<SliderAtt> (proc.apvts, id, k.slider);
}

void SpectralBeatSlicerEditor::addCombo (Combo& c, const juce::String& id, const juce::String& name)
{
    c.label.setText (name, juce::dontSendNotification);
    c.label.setColour (juce::Label::textColourId, kDim);
    addAndMakeVisible (c.box);
    addAndMakeVisible (c.label);
    if (auto* par = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id)))
        c.box.addItemList (par->choices, 1);
    c.att = std::make_unique<ComboAtt> (proc.apvts, id, c.box);
}

void SpectralBeatSlicerEditor::selectStep (int idx)
{
    selected = juce::jlimit (0, kMaxSteps - 1, idx);
    const auto s = juce::String (selected);
    cStepMode.att.reset(); cStepRate.att.reset(); cStepSpec.att.reset(); kStepAmount.att.reset();
    cStepMode.att = std::make_unique<ComboAtt> (proc.apvts, "m" + s, cStepMode.box);
    cStepRate.att = std::make_unique<ComboAtt> (proc.apvts, "r" + s, cStepRate.box);
    cStepSpec.att = std::make_unique<ComboAtt> (proc.apvts, "s" + s, cStepSpec.box);
    kStepAmount.att = std::make_unique<SliderAtt> (proc.apvts, "a" + s, kStepAmount.slider);
    lStepTitle.setText ("STEP " + juce::String (selected + 1), juce::dontSendNotification);
    repaint();
}

void SpectralBeatSlicerEditor::setParam (const juce::String& id, float v)
{
    if (auto* p = proc.apvts.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (v));
        p->endChangeGesture();
    }
}

void SpectralBeatSlicerEditor::randomisePattern()
{
    juce::Random rng;
    const int len = (int) proc.apvts.getRawParameterValue ("patLen")->load();
    for (int i = 0; i < kMaxSteps; ++i)
    {
        const auto s = juce::String (i);
        const bool active = i < len && rng.nextFloat() < 0.6f;
        const int mode = active ? kRandModes[rng.nextInt (kNumRandModes)] : (int) Pass;
        setParam ("m" + s, (float) mode);
        setParam ("r" + s, (float) kRandRates[rng.nextInt (kNumRandRates)]);
        setParam ("a" + s, rng.nextFloat());
        setParam ("s" + s, active && rng.nextFloat() < 0.3f ? (rng.nextFloat() < 0.3f ? 2.0f : 1.0f) : 0.0f);
    }
}

void SpectralBeatSlicerEditor::clearPattern()
{
    for (int i = 0; i < kMaxSteps; ++i)
    {
        const auto s = juce::String (i);
        setParam ("m" + s, 0.0f); setParam ("r" + s, 0.0f); setParam ("a" + s, 0.5f); setParam ("s" + s, 0.0f);
    }
}

juce::Rectangle<int> SpectralBeatSlicerEditor::cellRect (int i) const
{
    const int cols = 16, gap = 4;
    const int cw = (gridArea.getWidth() - gap * (cols - 1)) / cols;
    const int ch = (gridArea.getHeight() - gap) / 2;
    const int col = i % cols, row = i / cols;
    return { gridArea.getX() + col * (cw + gap), gridArea.getY() + row * (ch + gap), cw, ch };
}

void SpectralBeatSlicerEditor::mouseDown (const juce::MouseEvent& e)
{
    for (int i = 0; i < kMaxSteps; ++i)
        if (cellRect (i).contains (e.getPosition()))
        {
            selectStep (i);
            return;
        }
}

void SpectralBeatSlicerEditor::timerCallback()
{
    const int s = proc.engine.displayStep.load();
    const bool sync = proc.hostSynced.load();
    lStatus.setText (juce::String (sync ? "HOST SYNC" : "TRANSPORT STOPPED (free-run)") + "   "
                         + juce::String (proc.bpmShown.load(), 1) + " BPM   latency "
                         + juce::String (proc.getLatencySamples()) + " smp",
                     juce::dontSendNotification);
    if (s != playing) playing = s;
    repaint (gridArea.expanded (4));
}

void SpectralBeatSlicerEditor::paint (juce::Graphics& g)
{
    g.fillAll (kBg);

    g.setColour (kText);
    g.setFont (juce::FontOptions (26.0f, juce::Font::bold));
    g.drawText ("SPECTRAL BEAT SLICER", 20, 10, 500, 34, juce::Justification::centredLeft);

    auto panel = [&] (juce::Rectangle<int> r, const juce::String& title)
    {
        g.setColour (kPanel);
        g.fillRoundedRectangle (r.toFloat(), 8.0f);
        g.setColour (kLine);
        g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 8.0f, 1.0f);
        g.setColour (kAccent);
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawText (title, r.getX() + 12, r.getY() + 6, 300, 16, juce::Justification::centredLeft);
    };
    panel (stepPanel, "");
    panel (globalPanel, "TIMING AND VARIATION");
    panel (fbPanel, "SYNCED FEEDBACK");
    panel (spectralPanel, "SPECTRAL ENGINE (hollow denoiser)");

    const int len = (int) proc.apvts.getRawParameterValue ("patLen")->load();
    for (int i = 0; i < kMaxSteps; ++i)
    {
        const auto r = cellRect (i).toFloat();
        const auto si = juce::String (i);
        const int mode = (int) proc.apvts.getRawParameterValue ("m" + si)->load();
        const int rate = (int) proc.apvts.getRawParameterValue ("r" + si)->load();
        const int spec = (int) proc.apvts.getRawParameterValue ("s" + si)->load();
        const bool inPat = i < len;

        auto c = modeColour (mode);
        g.setColour (inPat ? c.withAlpha (mode == Pass ? 0.35f : 0.85f) : kPanel);
        g.fillRoundedRectangle (r, 5.0f);

        if (spec > 0 && inPat)
        {
            g.setColour (spec == 2 ? juce::Colours::white : kAccent);
            auto bar = r;
            g.fillRoundedRectangle (bar.removeFromBottom (6.0f).reduced (3.0f, 0.0f), 2.0f);
        }
        const auto rr = cellRect (i).toFloat();
        if (i == playing && inPat)
        {
            g.setColour (juce::Colours::white);
            g.drawRoundedRectangle (rr.reduced (1.0f), 5.0f, 2.5f);
        }
        else if (i == selected)
        {
            g.setColour (kHot);
            g.drawRoundedRectangle (rr.reduced (1.0f), 5.0f, 2.0f);
        }
        g.setColour (inPat ? juce::Colours::black.withAlpha (0.85f) : kDim);
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.drawText (juce::String (i + 1), rr.toNearestInt().removeFromTop (16), juce::Justification::centred);
        if (inPat)
        {
            g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
            g.drawText (kModeShort[juce::jlimit (0, (int) NumModes - 1, mode)],
                        rr.toNearestInt().withTrimmedTop (16), juce::Justification::centredTop);
            if (mode != Pass)
            {
                g.setFont (juce::FontOptions (10.0f));
                g.drawText (kRates[juce::jlimit (0, kNumRates - 1, rate)].name,
                            rr.toNearestInt().withTrimmedTop (32), juce::Justification::centredTop);
            }
        }
    }
}

void SpectralBeatSlicerEditor::resized()
{
    auto area = getLocalBounds().reduced (16);
    area.removeFromTop (34);
    lStatus.setBounds (getWidth() - 520, 14, 504, 24);

    gridArea = area.removeFromTop (140);
    area.removeFromTop (10);

    stepPanel = area.removeFromTop (92);
    area.removeFromTop (10);
    auto topRow = area.removeFromTop (190);
    area.removeFromTop (10);
    auto bottomRow = area;

    globalPanel = topRow.removeFromLeft (topRow.getWidth() * 62 / 100);
    topRow.removeFromLeft (10);
    fbPanel = topRow;
    spectralPanel = bottomRow;

    // selected-step panel
    {
        auto r = stepPanel.reduced (14, 10);
        lStepTitle.setBounds (r.removeFromLeft (90).withHeight (24));
        auto col = [&] (int w) { auto c = r.removeFromLeft (w); r.removeFromLeft (14); return c; };
        auto c1 = col (160); cStepMode.label.setBounds (c1.removeFromTop (18)); cStepMode.box.setBounds (c1.removeFromTop (28));
        auto c2 = col (130); cStepRate.label.setBounds (c2.removeFromTop (18)); cStepRate.box.setBounds (c2.removeFromTop (28));
        auto c3 = col (130); cStepSpec.label.setBounds (c3.removeFromTop (18)); cStepSpec.box.setBounds (c3.removeFromTop (28));
        auto c4 = col (260); kStepAmount.label.setBounds (c4.removeFromTop (18)); kStepAmount.slider.setBounds (c4.removeFromTop (28));
        auto c5 = r.removeFromRight (120);
        bRandom.setBounds (c5.removeFromTop (30)); c5.removeFromTop (6); bClear.setBounds (c5.removeFromTop (30));
    }

    auto place = [] (juce::Rectangle<int> r, std::initializer_list<Knob*> ks)
    {
        const int w = r.getWidth() / (int) ks.size();
        for (auto* k : ks)
        {
            auto c = r.removeFromLeft (w);
            k->label.setBounds (c.removeFromTop (16));
            k->slider.setBounds (c);
        }
    };
    auto placeCombo = [] (juce::Rectangle<int> r, Combo& c)
    {
        c.label.setBounds (r.removeFromTop (16));
        c.box.setBounds (r.removeFromTop (26));
    };

    // timing / variation panel
    {
        auto r = globalPanel.reduced (12, 24);
        auto left = r.removeFromLeft (170);
        placeCombo (left.removeFromTop (46), cStepSize);
        left.removeFromTop (6);
        placeCombo (left.removeFromTop (46), cEvolve);
        left.removeFromTop (6);
        lPatLen.setBounds (left.removeFromTop (16));
        sPatLen.setBounds (left.removeFromTop (22));
        r.removeFromLeft (10);
        auto rowA = r.removeFromTop (r.getHeight() / 2);
        place (rowA, { &kMix, &kOut, &kSwing, &kDeclick });
        place (r, { &kVar, &kSeed, &kSpecChance, &kDecay });
    }

    // feedback panel
    {
        auto r = fbPanel.reduced (12, 24);
        auto top = r.removeFromTop (r.getHeight() * 58 / 100);
        place (top, { &kFb, &kFbTone, &kFbDrive });
        r.removeFromTop (4);
        auto left = r.removeFromLeft (r.getWidth() / 2);
        placeCombo (left.reduced (4, 0), cFbTime);
        bSafety.setBounds (r.reduced (4, 14));
    }

    // spectral panel
    {
        auto r = spectralPanel.reduced (12, 24);
        auto combos = r.removeFromRight (190);
        placeCombo (combos.removeFromTop (46), cSMode);
        combos.removeFromTop (10);
        placeCombo (combos.removeFromTop (46), cSSize);
        place (r, { &kSAmount, &kSThresh, &kSFloor, &kSHollow, &kSSmear, &kSShift });
    }
}
