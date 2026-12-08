#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace sbs;
using APVTS = juce::AudioProcessorValueTreeState;

static juce::StringArray makeNames (const char* const* a, int n)
{
    juce::StringArray s;
    for (int i = 0; i < n; ++i) s.add (a[i]);
    return s;
}

APVTS::ParameterLayout SpectralBeatSlicerProcessor::createLayout()
{
    using namespace juce;
    APVTS::ParameterLayout L;
    auto id = [] (const char* s) { return ParameterID { s, 1 }; };
    auto pct = [] (float v, int) { return String (juce::roundToInt (v * 100.0f)) + " %"; };

    StringArray rateNames, stepNames;
    for (int i = 0; i < kNumRates; ++i) rateNames.add (kRates[i].name);
    for (int i = 0; i < kNumStepSizes; ++i) stepNames.add (kStepSizes[i].name);

    L.add (std::make_unique<AudioParameterFloat> (id ("mix"), "Mix", NormalisableRange<float> (0.f, 1.f), 1.0f,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    L.add (std::make_unique<AudioParameterFloat> (id ("out"), "Output", NormalisableRange<float> (-24.f, 12.f, 0.1f), 0.0f,
                                                  AudioParameterFloatAttributes().withLabel ("dB")));
    L.add (std::make_unique<AudioParameterChoice> (id ("stepSize"), "Step Size", stepNames, 3));
    L.add (std::make_unique<AudioParameterInt> (id ("patLen"), "Pattern Length", 1, kMaxSteps, 16));
    L.add (std::make_unique<AudioParameterFloat> (id ("swing"), "Swing", NormalisableRange<float> (0.f, 0.6f), 0.0f,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction (
                                                      [] (float v, int) { return String (juce::roundToInt (v * 100.0f)) + " %"; })));
    L.add (std::make_unique<AudioParameterFloat> (id ("declick"), "Declick", NormalisableRange<float> (0.5f, 20.f, 0.1f, 0.5f), 3.0f,
                                                  AudioParameterFloatAttributes().withLabel ("ms")));
    L.add (std::make_unique<AudioParameterFloat> (id ("variation"), "Variation", NormalisableRange<float> (0.f, 1.f), 0.0f,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    L.add (std::make_unique<AudioParameterInt> (id ("seed"), "Seed", 0, 999, 1));
    L.add (std::make_unique<AudioParameterChoice> (id ("evolve"), "Evolve", makeNames (kEvolveNames, 5), 1));
    L.add (std::make_unique<AudioParameterFloat> (id ("specChance"), "Spectral Chance", NormalisableRange<float> (0.f, 1.f), 0.3f,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    L.add (std::make_unique<AudioParameterFloat> (id ("decay"), "Repeat Decay", NormalisableRange<float> (0.f, 12.f, 0.1f), 0.0f,
                                                  AudioParameterFloatAttributes().withLabel ("dB")));
    L.add (std::make_unique<AudioParameterFloat> (id ("fbAmt"), "Feedback", NormalisableRange<float> (0.f, 1.f), 0.0f,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    L.add (std::make_unique<AudioParameterChoice> (id ("fbTime"), "FB Time", rateNames, 0));
    L.add (std::make_unique<AudioParameterFloat> (id ("fbTone"), "FB Tone", NormalisableRange<float> (400.f, 12000.f, 1.f, 0.4f), 5000.f,
                                                  AudioParameterFloatAttributes().withLabel ("Hz")));
    L.add (std::make_unique<AudioParameterFloat> (id ("fbDrive"), "FB Drive", NormalisableRange<float> (0.f, 1.f), 0.3f,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    L.add (std::make_unique<AudioParameterBool> (id ("safety"), "Safety Limiter", true));

    L.add (std::make_unique<AudioParameterFloat> (id ("sAmount"), "Spec Amount", NormalisableRange<float> (0.f, 1.f), 0.6f,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    L.add (std::make_unique<AudioParameterFloat> (id ("sThresh"), "Spec Threshold", NormalisableRange<float> (-12.f, 24.f, 0.1f), 0.0f,
                                                  AudioParameterFloatAttributes().withLabel ("dB")));
    L.add (std::make_unique<AudioParameterFloat> (id ("sFloor"), "Spec Floor", NormalisableRange<float> (-80.f, -6.f, 0.1f), -60.f,
                                                  AudioParameterFloatAttributes().withLabel ("dB")));
    L.add (std::make_unique<AudioParameterFloat> (id ("sHollow"), "Spec Hollow", NormalisableRange<float> (1.f, 4.f, 0.01f), 1.0f));
    L.add (std::make_unique<AudioParameterFloat> (id ("sSmear"), "Spec Smear", NormalisableRange<float> (0.f, 1.f), 0.0f,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    L.add (std::make_unique<AudioParameterInt> (id ("sShift"), "Spec Bin Shift", -24, 24, 0));
    L.add (std::make_unique<AudioParameterChoice> (id ("sMode"), "Spec Mode", makeNames (kSpecModeNames, 2), 0));
    L.add (std::make_unique<AudioParameterChoice> (id ("sSize"), "Spec FFT Size", makeNames (kSpecSizeNames, 3), 1));

    // demo pattern so the plugin does something interesting out of the box
    auto demo = [] (int i) -> StepSettings
    {
        StepSettings s;
        switch (i)
        {
            case 2:  s.mode = Repeat;   s.rate = 11; s.amount = 0.5f; break;
            case 5:  s.mode = Reverse;  s.rate = 0;  s.amount = 0.5f; break;
            case 7:  s.mode = Repeat;   s.rate = 13; s.amount = 0.85f; break;
            case 10: s.mode = Scatter;  s.rate = 11; s.amount = 0.5f; break;
            case 12: s.mode = Repeat;   s.rate = 8;  s.amount = 0.5f; s.spec = 1; break;
            case 13: s.mode = Pass;     s.rate = 0;  s.amount = 0.5f; s.spec = 2; break;
            case 14: s.mode = Gate;     s.rate = 11; s.amount = 0.5f; break;
            case 15: s.mode = TapeStop; s.rate = 0;  s.amount = 0.5f; break;
            default: break;
        }
        return s;
    };

    for (int i = 0; i < kMaxSteps; ++i)
    {
        const auto d = demo (i);
        const String n (i + 1);
        L.add (std::make_unique<AudioParameterChoice> (id (("m" + String (i)).toRawUTF8()), "Step " + n + " Mode", makeNames (kModeNames, NumModes), d.mode));
        L.add (std::make_unique<AudioParameterChoice> (id (("r" + String (i)).toRawUTF8()), "Step " + n + " Rate", rateNames, d.rate));
        L.add (std::make_unique<AudioParameterFloat> (id (("a" + String (i)).toRawUTF8()), "Step " + n + " Amount", NormalisableRange<float> (0.f, 1.f), d.amount));
        L.add (std::make_unique<AudioParameterChoice> (id (("s" + String (i)).toRawUTF8()), "Step " + n + " Spectral", makeNames (kStepSpecNames, 3), d.spec));
    }
    return L;
}

SpectralBeatSlicerProcessor::SpectralBeatSlicerProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    auto get = [this] (const juce::String& id) { return apvts.getRawParameterValue (id); };
    pMix = get ("mix"); pOut = get ("out"); pStepSize = get ("stepSize"); pPatLen = get ("patLen");
    pSwing = get ("swing"); pDeclick = get ("declick"); pVar = get ("variation"); pSeed = get ("seed");
    pEvolve = get ("evolve"); pSpecChance = get ("specChance"); pDecay = get ("decay"); pFb = get ("fbAmt");
    pFbTime = get ("fbTime"); pFbTone = get ("fbTone"); pFbDrive = get ("fbDrive"); pSafety = get ("safety");
    pSAmt = get ("sAmount"); pSThr = get ("sThresh"); pSFloor = get ("sFloor"); pSHollow = get ("sHollow");
    pSSmear = get ("sSmear"); pSShift = get ("sShift"); pSMode = get ("sMode"); pSSize = get ("sSize");
    for (int i = 0; i < kMaxSteps; ++i)
        stepPtrs[(size_t) i] = { get ("m" + juce::String (i)), get ("r" + juce::String (i)),
                                 get ("a" + juce::String (i)), get ("s" + juce::String (i)) };
}

bool SpectralBeatSlicerProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainInputChannelSet() == juce::AudioChannelSet::stereo()
        && l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void SpectralBeatSlicerProcessor::prepareToPlay (double sr, int)
{
    engine.prepare (sr);
    readParams();
    engine.setSpecSizeIdx (P.sSize);
    setLatencySamples (engine.latency());
}

void SpectralBeatSlicerProcessor::readParams()
{
    P.mix = pMix->load();
    P.outGain = juce::Decibels::decibelsToGain (pOut->load());
    P.stepSize = (int) pStepSize->load();
    P.patLen = (int) pPatLen->load();
    P.swing = pSwing->load();
    P.declickMs = pDeclick->load();
    P.variation = pVar->load();
    P.seed = (int) pSeed->load();
    P.evolve = (int) pEvolve->load();
    P.specChance = pSpecChance->load();
    P.decay = pDecay->load();
    P.fbAmt = pFb->load();
    P.fbTime = (int) pFbTime->load();
    P.fbTone = pFbTone->load();
    P.fbDrive = pFbDrive->load();
    P.safety = pSafety->load() > 0.5f;
    P.sAmount = pSAmt->load();
    P.sThresh = pSThr->load();
    P.sFloor = pSFloor->load();
    P.sHollow = pSHollow->load();
    P.sSmear = pSSmear->load();
    P.sShift = (int) pSShift->load();
    P.sMode = (int) pSMode->load();
    P.sSize = (int) pSSize->load();
    for (int i = 0; i < kMaxSteps; ++i)
    {
        auto& sp = stepPtrs[(size_t) i];
        auto& st = P.steps[i];
        st.mode = juce::jlimit (0, (int) NumModes - 1, (int) sp.mode->load());
        st.rate = juce::jlimit (0, kNumRates - 1, (int) sp.rate->load());
        st.amount = sp.amount->load();
        st.spec = juce::jlimit (0, 2, (int) sp.spec->load());
    }
}

void SpectralBeatSlicerProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int nch = buffer.getNumChannels();
    if (nch < 1 || n < 1) return;

    readParams();
    if (P.sSize != engine.specSizeIndex())
    {
        engine.setSpecSizeIdx (P.sSize);
        triggerAsyncUpdate();             // tell the host the new latency
    }

    double bpm = 120.0, ppq = 0.0;
    bool playing = false, havePpq = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = *b;
            if (auto p = pos->getPpqPosition()) { ppq = *p; havePpq = true; }
            playing = pos->getIsPlaying();
        }
    bpm = juce::jlimit (20.0, 999.0, bpm);
    const double pps = bpm / 60.0 / getSampleRate();

    double ppqStart;
    if (playing && havePpq)
    {
        ppqStart = ppq;
        internalPpq = ppq + (double) n * pps;       // so a stop continues seamlessly
        hostSynced.store (true);
    }
    else
    {
        ppqStart = internalPpq;                     // transport stopped: free-run on the tempo grid
        internalPpq += (double) n * pps;
        hostSynced.store (false);
    }
    bpmShown.store ((float) bpm);

    float* l = buffer.getWritePointer (0);
    float* r = nch > 1 ? buffer.getWritePointer (1) : buffer.getWritePointer (0);
    engine.process (l, r, n, P, ppqStart, bpm);
}

juce::AudioProcessorEditor* SpectralBeatSlicerProcessor::createEditor()
{
    return new SpectralBeatSlicerEditor (*this);
}

void SpectralBeatSlicerProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, dest);
}

void SpectralBeatSlicerProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SpectralBeatSlicerProcessor();
}
