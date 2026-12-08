#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "SliceEngine.h"

class SpectralBeatSlicerProcessor : public juce::AudioProcessor,
                                    private juce::AsyncUpdater
{
public:
    SpectralBeatSlicerProcessor();
    ~SpectralBeatSlicerProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    using juce::AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Spectral Beat Slicer"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    juce::AudioProcessorValueTreeState apvts;
    sbs::SliceEngine engine;

    // read by the editor
    std::atomic<bool> hostSynced { false };
    std::atomic<float> bpmShown { 120.0f };

private:
    void handleAsyncUpdate() override { setLatencySamples (engine.latency()); }
    void readParams();

    sbs::Params P;
    double internalPpq = 0.0;

    struct StepPtrs { std::atomic<float>*mode, *rate, *amount, *spec; };
    std::array<StepPtrs, sbs::kMaxSteps> stepPtrs {};
    std::atomic<float> *pMix, *pOut, *pStepSize, *pPatLen, *pSwing, *pDeclick, *pVar, *pSeed, *pEvolve,
        *pSpecChance, *pDecay, *pFb, *pFbTime, *pFbTone, *pFbDrive, *pSafety, *pSAmt, *pSThr, *pSFloor,
        *pSHollow, *pSSmear, *pSShift, *pSMode, *pSSize;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SpectralBeatSlicerProcessor)
};
