#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

class SpectralBeatSlicerEditor : public juce::AudioProcessorEditor,
                                 private juce::Timer
{
public:
    explicit SpectralBeatSlicerEditor (SpectralBeatSlicerProcessor&);
    ~SpectralBeatSlicerEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboAtt = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;

    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<SliderAtt> att;
    };
    struct Combo
    {
        juce::ComboBox box;
        juce::Label label;
        std::unique_ptr<ComboAtt> att;
    };

    void timerCallback() override;
    void addKnob (Knob& k, const juce::String& paramId, const juce::String& name, const juce::String& suffix = {});
    void addCombo (Combo& c, const juce::String& paramId, const juce::String& name);
    void selectStep (int idx);
    void randomisePattern();
    void clearPattern();
    juce::Rectangle<int> cellRect (int i) const;
    void setParam (const juce::String& id, float realValue);

    SpectralBeatSlicerProcessor& proc;
    juce::LookAndFeel_V4 lnf;

    int selected = 0;
    int playing = 0;

    juce::Rectangle<int> gridArea, stepPanel, globalPanel, spectralPanel, fbPanel;

    // global
    Knob kMix, kOut, kSwing, kDeclick, kVar, kSeed, kSpecChance, kDecay;
    Combo cStepSize, cEvolve;
    juce::Slider sPatLen;
    juce::Label lPatLen;
    std::unique_ptr<SliderAtt> aPatLen;
    // feedback
    Knob kFb, kFbTone, kFbDrive;
    Combo cFbTime;
    juce::ToggleButton bSafety { "Safety limiter" };
    std::unique_ptr<ButtonAtt> aSafety;
    // spectral
    Knob kSAmount, kSThresh, kSFloor, kSHollow, kSSmear, kSShift;
    Combo cSMode, cSSize;
    // selected step
    Combo cStepMode, cStepRate, cStepSpec;
    Knob kStepAmount;
    juce::Label lStepTitle;

    juce::TextButton bRandom { "Randomise" }, bClear { "Clear" };
    juce::Label lStatus;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SpectralBeatSlicerEditor)
};
