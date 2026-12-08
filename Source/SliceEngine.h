#pragma once
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include <cmath>
#include <memory>
#include <vector>
#include "Params.h"

namespace sbs
{
//==============================================================================
// Streaming STFT "over-pushed denoiser". Constant latency of N samples.
// For every input sample it returns the input delayed by N (dry) and the
// spectrally processed signal, also delayed by N, so both are phase aligned.
//==============================================================================
class SpectralProcessor
{
public:
    static constexpr int kMaxN = 2048;
    static constexpr int kRingMask = 8191;

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        for (int o = 0; o < 3; ++o)
            ffts[(size_t) o] = std::make_unique<juce::dsp::FFT> (9 + o);
        for (auto& c : chans)
        {
            c.inRing.assign (kRingMask + 1, 0.0f);
            c.acc.assign (kRingMask + 1, 0.0f);
            c.data.assign (2 * kMaxN + 8, 0.0f);
            c.tmp.assign (2 * kMaxN + 8, 0.0f);
            c.ps.assign (kMaxN / 2 + 2, 0.0f);
            c.nz.assign (kMaxN / 2 + 2, 0.0f);
            c.fm.assign (kMaxN / 2 + 2, 0.0f);
            c.ph.assign (kMaxN / 2 + 2, 0.0f);
            c.gain.assign (kMaxN / 2 + 2, 1.0f);
            c.g2.assign (kMaxN / 2 + 2, 1.0f);
        }
        win.assign (kMaxN, 0.0f);
        setSizeIdx (1);
    }

    void setSizeIdx (int idx)
    {
        idx = juce::jlimit (0, 2, idx);
        sizeIdx = idx;
        N = 512 << idx;
        hop = N / 4;
        for (int j = 0; j < N; ++j)
            win[(size_t) j] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) j / (float) N);
        // noise floor creeps upward at ~6 dB per second so it can follow changing material
        riseFactor = (float) std::pow (10.0, 0.6 * (double) hop / sr);
        reset();
    }

    void reset()
    {
        for (auto& c : chans)
        {
            std::fill (c.inRing.begin(), c.inRing.end(), 0.0f);
            std::fill (c.acc.begin(), c.acc.end(), 0.0f);
            std::fill (c.ps.begin(), c.ps.end(), 0.0f);
            std::fill (c.nz.begin(), c.nz.end(), 0.0f);
            std::fill (c.fm.begin(), c.fm.end(), 0.0f);
            std::fill (c.ph.begin(), c.ph.end(), 0.0f);
            c.frames = 0;
            c.wasFrozen = false;
        }
        cnt = 0;
    }

    int size() const { return N; }
    int sizeIndex() const { return sizeIdx; }
    bool frameDue() const { return ((cnt + 1) % hop) == 0; }

    void setParams (const Params& P)
    {
        amount = P.sAmount;
        thrLin = std::pow (10.0f, P.sThresh * 0.1f);
        floorLin = std::pow (10.0f, P.sFloor * 0.05f);
        hollow = P.sHollow;
        smear = P.sSmear;
        shift = P.sShift;
        residue = (P.sMode == 1);
    }
    void setFreeze (bool f) { freeze = f; }

    void tick (float xl, float xr, float& dl, float& dr, float& yl, float& yr)
    {
        const float in[2] = { xl, xr };
        float d[2], y[2];
        const bool due = frameDue();
        for (int c = 0; c < 2; ++c)
        {
            auto& ch = chans[(size_t) c];
            ch.inRing[(size_t) (cnt & kRingMask)] = in[c];
            d[c] = ch.inRing[(size_t) ((cnt - N) & kRingMask)];
            if (due)
                processFrame (ch);
            const auto idx = (size_t) ((cnt - N) & kRingMask);
            y[c] = ch.acc[idx];
            ch.acc[idx] = 0.0f;
        }
        ++cnt;
        dl = d[0]; dr = d[1]; yl = y[0]; yr = y[1];
    }

private:
    struct Chan
    {
        std::vector<float> inRing, acc, data, tmp, ps, nz, fm, ph, gain, g2;
        int frames = 0;
        bool wasFrozen = false;
    };

    void processFrame (Chan& ch)
    {
        const int K = N / 2;
        const int64_t s = cnt - N + 1;
        float* d = ch.data.data();
        for (int j = 0; j < N; ++j)
            d[j] = ch.inRing[(size_t) ((s + j) & kRingMask)] * win[(size_t) j];
        for (int j = N; j < 2 * N; ++j)
            d[j] = 0.0f;

        ffts[(size_t) sizeIdx]->performRealOnlyForwardTransform (d, true);

        const float over = 8.0f * amount;
        const bool first = (ch.frames < 3);

        for (int k = 0; k <= K; ++k)
        {
            const float re = d[2 * k], im = d[2 * k + 1];
            const float m2 = re * re + im * im;
            auto& ps = ch.ps[(size_t) k];
            auto& nz = ch.nz[(size_t) k];
            ps = 0.5f * ps + 0.5f * m2;
            if (first)
                nz = ps;
            else if (ps < nz)
                nz = ps;
            else
                nz = juce::jmin (ps, nz * riseFactor + 1.0e-12f);

            const float snr = (nz * thrLin) / (m2 + 1.0e-12f);
            float g = 1.0f - over * std::sqrt (snr);
            g = juce::jlimit (floorLin, 1.0f, g);
            ch.gain[(size_t) k] = g;
        }

        if (smear > 0.001f)
        {
            for (int k = 0; k <= K; ++k)
            {
                const float a = ch.gain[(size_t) juce::jmax (0, k - 1)];
                const float b = ch.gain[(size_t) juce::jmin (K, k + 1)];
                ch.g2[(size_t) k] = (1.0f - smear) * ch.gain[(size_t) k] + smear * 0.5f * (a + b);
            }
            for (int k = 0; k <= K; ++k) ch.gain[(size_t) k] = ch.g2[(size_t) k];
        }

        for (int k = 0; k <= K; ++k)
        {
            float g = ch.gain[(size_t) k];
            if (residue) g = 1.0f - g;
            if (hollow > 1.001f) g = std::pow (juce::jmax (g, 0.0f), hollow);
            ch.gain[(size_t) k] = g;
            d[2 * k] *= g;
            d[2 * k + 1] *= g;
        }

        if (shift != 0)
        {
            float* t = ch.tmp.data();
            for (int k = 0; k <= K; ++k)
            {
                const int src = k - shift;
                if (src >= 0 && src <= K) { t[2 * k] = d[2 * src]; t[2 * k + 1] = d[2 * src + 1]; }
                else { t[2 * k] = 0.0f; t[2 * k + 1] = 0.0f; }
            }
            for (int k = 0; k <= 2 * K + 1; ++k) d[k] = t[k];
        }

        if (freeze)
        {
            const float adv = juce::MathConstants<float>::twoPi * (float) hop / (float) N;
            for (int k = 0; k <= K; ++k)
            {
                if (! ch.wasFrozen)
                {
                    ch.fm[(size_t) k] = std::sqrt (d[2 * k] * d[2 * k] + d[2 * k + 1] * d[2 * k + 1]);
                    ch.ph[(size_t) k] = std::atan2 (d[2 * k + 1], d[2 * k]);
                }
                float p = ch.ph[(size_t) k] + adv * (float) k;
                p = std::fmod (p, juce::MathConstants<float>::twoPi);
                ch.ph[(size_t) k] = p;
                d[2 * k] = ch.fm[(size_t) k] * std::cos (p);
                d[2 * k + 1] = ch.fm[(size_t) k] * std::sin (p);
            }
        }
        ch.wasFrozen = freeze;

        d[1] = 0.0f;
        d[2 * K + 1] = 0.0f;

        ffts[(size_t) sizeIdx]->performRealOnlyInverseTransform (d);

        const float scale = 1.0f / 1.5f;   // Hann^2 at 75% overlap sums to 1.5
        for (int j = 0; j < N; ++j)
            ch.acc[(size_t) ((s + j) & kRingMask)] += d[j] * win[(size_t) j] * scale;

        ++ch.frames;
    }

    std::array<std::unique_ptr<juce::dsp::FFT>, 3> ffts;
    std::array<Chan, 2> chans;
    std::vector<float> win;
    double sr = 44100.0;
    int sizeIdx = 1, N = 1024, hop = 256;
    int64_t cnt = 0;
    float riseFactor = 1.001f;
    float amount = 0.6f, thrLin = 1.0f, floorLin = 0.001f, hollow = 1.0f, smear = 0.0f;
    int shift = 0;
    bool residue = false, freeze = false;
};

//==============================================================================
class SliceEngine
{
public:
    static constexpr int kRingBits = 20;
    static constexpr int64_t kRingMask = (1 << kRingBits) - 1;
    static constexpr int kFbBits = 19;
    static constexpr int64_t kFbMask = (1 << kFbBits) - 1;
    static constexpr int kMaxSlices = 256;

    std::atomic<int> displayStep { 0 };

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        for (auto& r : hist) r.assign ((size_t) kRingMask + 1, 0.0f);
        for (auto& r : histS) r.assign ((size_t) kRingMask + 1, 0.0f);
        for (auto& r : fbRing) r.assign ((size_t) kFbMask + 1, 0.0f);
        spec.prepare (sr);
        reset();
    }

    void reset()
    {
        for (auto& r : hist) std::fill (r.begin(), r.end(), 0.0f);
        for (auto& r : histS) std::fill (r.begin(), r.end(), 0.0f);
        for (auto& r : fbRing) std::fill (r.begin(), r.end(), 0.0f);
        spec.reset();
        t = 0;
        fbW = 0;
        curAbsStep = kNoStep;
        cur = Voice();
        prev = Voice();
        xfadeLeft = 0;
        fbGain = 0.0f;
        fbDelay = 4000.0f;
        for (int c = 0; c < 2; ++c) { fbHp[c] = 0; fbLp[c] = 0; }
        dsLimiterReset();
    }

    int latency() const { return spec.size(); }
    int specSizeIndex() const { return spec.sizeIndex(); }
    void setSpecSizeIdx (int idx) { spec.setSizeIdx (idx); reset(); }

    // Resolve what a given absolute step plays (pattern + seeded variation).
    static StepSettings resolveStep (const Params& P, int64_t absStep)
    {
        const int len = juce::jlimit (1, kMaxSteps, P.patLen);
        const int idx = (int) floorMod (absStep, len);
        const int64_t cyc = floorDiv (absStep, len);
        StepSettings s = P.steps[idx];
        if (P.variation > 0.0f)
        {
            const int div = kEvolveDiv[juce::jlimit (0, 4, P.evolve)];
            const int64_t cycEff = div == 0 ? 0 : floorDiv (cyc, div);
            uint64_t h = mix64 ((uint64_t) (P.seed + 1) * 0x9E3779B97F4A7C15ull
                                ^ ((uint64_t) cycEff * 0xC2B2AE3D27D4EB4Full)
                                ^ ((uint64_t) (idx + 1) * 0x165667B19E3779F9ull));
            if (u01 (h) < P.variation)
            {
                h = mix64 (h); s.mode = kRandModes[h % (uint64_t) kNumRandModes];
                h = mix64 (h); s.rate = kRandRates[h % (uint64_t) kNumRandRates];
                h = mix64 (h); s.amount = u01 (h);
                h = mix64 (h);
                if (u01 (h) < P.specChance)
                {
                    h = mix64 (h);
                    s.spec = u01 (h) < 0.3f ? 2 : 1;
                }
                else
                    s.spec = 0;
            }
        }
        return s;
    }

    // Process a block in place. ppqStart = host position (quarter notes) of first input sample.
    void process (float* chL, float* chR, int n, const Params& P, double ppqStart, double bpm)
    {
        const int N = spec.size();
        const double pps = bpm / 60.0 / sr;
        const double stepBeats = kStepSizes[juce::jlimit (0, kNumStepSizes - 1, P.stepSize)].beats;
        const double swing = juce::jlimit (0.0, 0.6, (double) P.swing);
        const int declick = juce::jmax (8, (int) (P.declickMs * 0.001 * sr));
        const float decayLin = std::pow (10.0f, -P.decay * 0.05f);
        const float fbBase = juce::jlimit (0.0f, 0.95f, P.fbAmt * 0.95f);
        const float lpA = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * P.fbTone / (float) sr);
        const float hpA = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * 90.0f / (float) sr);
        const float ceil = 0.5f - 0.35f * juce::jlimit (0.0f, 1.0f, P.fbDrive);
        spec.setParams (P);
        const float outG = P.outGain;
        const float mixW = P.mix;

        for (int i = 0; i < n; ++i)
        {
            const double ppqHead = ppqStart + (double) i * pps;

            if (spec.frameDue())
            {
                const auto c = cellAt (ppqHead - 0.5 * N * pps, stepBeats, swing);
                spec.setFreeze (resolveStep (P, c.idx).spec == 2);
            }

            float dL, dR, yL, yR;
            spec.tick (chL[i], chR[i], dL, dR, yL, yR);

            // Everything downstream lives on the delayed timeline (latency N, reported to host).
            const double ppqD = ppqHead - (double) N * pps;
            const auto cell = cellAt (ppqD, stepBeats, swing);
            if (cell.idx != curAbsStep)
            {
                const bool firstEver = (curAbsStep == kNoStep);
                int64_t e0 = (int64_t) std::llround ((ppqD - cell.start) / pps);
                e0 = juce::jlimit<int64_t> (0, (int64_t) 1 << 18, e0);
                if (! firstEver)
                {
                    prev = cur;
                    xfadeLeft = xfadeTotal = declick;
                }
                startVoice (cur, resolveStep (P, cell.idx), cell, t - e0, pps, P, cell.idx);
                curAbsStep = cell.idx;
                const int len = juce::jlimit (1, kMaxSteps, P.patLen);
                displayStep.store ((int) floorMod (cell.idx, len));
            }

            // ---- feedback loop (tempo-synced delay of the slicer output) ----
            const float gTarget = (cur.mode == Burst) ? juce::jmax (fbBase, cur.amount * 1.1f) : fbBase;
            fbGain += (gTarget - fbGain) * 0.002f;
            double dTarget = (P.fbTime == 0) ? cur.sliceAvg
                                             : kRates[juce::jlimit (1, kNumRates - 1, P.fbTime)].beats / pps;
            dTarget = juce::jlimit (64.0, (double) kFbMask - 8.0, dTarget);
            fbDelay += (float) ((dTarget - fbDelay) * 0.003);

            float fb[2];
            for (int c = 0; c < 2; ++c)
            {
                float x = herm (fbRing[(size_t) c].data(), kFbMask, (double) fbW - (double) fbDelay, fbW - 1);
                fbHp[c] += hpA * (x - fbHp[c]);
                x -= fbHp[c];
                fbLp[c] += lpA * (x - fbLp[c]);
                x = fbLp[c];
                x = ceil * std::tanh (x / ceil);
                if (! (std::abs (x) < 4.0f)) { x = 0.0f; fbHp[c] = 0; fbLp[c] = 0; }
                fb[c] = x;
            }

            // ---- write live signals into history (with feedback injected) ----
            const float inj0 = fbGain * fb[0], inj1 = fbGain * fb[1];
            const auto wi = (size_t) (t & kRingMask);
            hist[0][wi] = dL + inj0;  hist[1][wi] = dR + inj1;
            histS[0][wi] = yL + inj0; histS[1][wi] = yR + inj1;

            // ---- render voices ----
            float o[2];
            renderVoice (cur, o, decayLin, declick);
            if (xfadeLeft > 0)
            {
                float po[2];
                renderVoice (prev, po, decayLin, declick);
                float a = 1.0f - (float) xfadeLeft / (float) xfadeTotal;
                a = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::pi * a);
                o[0] = po[0] + (o[0] - po[0]) * a;
                o[1] = po[1] + (o[1] - po[1]) * a;
                --xfadeLeft;
            }

            fbRing[0][(size_t) (fbW & kFbMask)] = o[0];
            fbRing[1][(size_t) (fbW & kFbMask)] = o[1];
            ++fbW;
            ++t;

            float l = (dL + (o[0] - dL) * mixW) * outG;
            float r = (dR + (o[1] - dR) * mixW) * outG;
            if (P.safety) { l = softLimit (l); r = softLimit (r); }
            chL[i] = l;
            chR[i] = r;
        }
    }

private:
    static constexpr int64_t kNoStep = INT64_MIN;

    struct Cell { int64_t idx; double start; double len; };

    struct Voice
    {
        int mode = Pass, spec = 0;
        float amount = 0.5f;
        int64_t S = 0;
        int n = 1, k = 0;
        int start[kMaxSlices + 2] = { 0, 1 << 30 };
        double sliceAvg = 4000.0;
        float speed = 1.0f;
        double stopT = 1.0;
        int scatterJ = 1;
        int scatterBase = 1;
        uint64_t hash = 0;
        float gate = 1.0f;
        float duty = 0.5f;
        float repGain = 1.0f;
        int lastK = -1;
        int dPrev = 0, dCur = 0;
    };

    //----------------------------------------------------------------- helpers
    static int64_t floorDiv (int64_t a, int64_t b) { int64_t q = a / b; if ((a % b != 0) && ((a < 0) != (b < 0))) --q; return q; }
    static int64_t floorMod (int64_t a, int64_t b) { return a - floorDiv (a, b) * b; }
    static uint64_t mix64 (uint64_t z)
    {
        z += 0x9E3779B97F4A7C15ull;
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        return z ^ (z >> 31);
    }
    static float u01 (uint64_t h) { return (float) ((h >> 40) & 0xFFFFFF) / 16777216.0f; }

    static Cell cellAt (double ppq, double stepBeats, double swing)
    {
        const double pair = 2.0 * stepBeats;
        const auto p = (int64_t) std::floor (ppq / pair);
        const double r = ppq - (double) p * pair;
        const double first = stepBeats * (1.0 + swing);
        if (r < first)
            return { 2 * p, (double) p * pair, first };
        return { 2 * p + 1, (double) p * pair + first, stepBeats * (1.0 - swing) };
    }

    static float softLimit (float x)
    {
        const float T = 0.89f;
        const float a = std::abs (x);
        if (a <= T) return x;
        const float y = T + (1.0f - T) * std::tanh ((a - T) / (1.0f - T));
        return x < 0 ? -y : y;
    }
    void dsLimiterReset() {}

    static float herm (const float* b, int64_t mask, double pos, int64_t hi)
    {
        const int64_t i = (int64_t) std::floor (pos);
        const float f = (float) (pos - (double) i);
        auto at = [&] (int64_t j) { return b[(size_t) (juce::jmin (j, hi) & mask)]; };
        const float y0 = at (i - 1), y1 = at (i), y2 = at (i + 1), y3 = at (i + 2);
        const float c1 = 0.5f * (y2 - y0);
        const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
        const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * f + c2) * f + c1) * f + y1;
    }

    float rdI (const std::vector<float>* rings, int c, int64_t i) const
    {
        if (i < 0 || t - i > kRingMask - 4) return 0.0f;
        return rings[c][(size_t) (i & kRingMask)];
    }
    float rdF (const std::vector<float>* rings, int c, double pos) const
    {
        if (pos < 0.0 || (double) t - pos > (double) (kRingMask - 8)) return 0.0f;
        return herm (rings[c].data(), kRingMask, pos, t);
    }

    //----------------------------------------------------------------- voices
    void startVoice (Voice& v, const StepSettings& st, const Cell& cell, int64_t S,
                     double pps, const Params& P, int64_t absStep)
    {
        v = Voice();
        v.mode = juce::jlimit (0, (int) NumModes - 1, st.mode);
        v.spec = st.spec;
        v.amount = st.amount;
        v.S = S;
        v.hash = mix64 ((uint64_t) absStep * 0xD6E8FEB86659FD93ull ^ (uint64_t) (P.seed + 7));

        const double stepLen = cell.len / pps;
        double Ls = (st.rate <= 0) ? stepLen : juce::jmin (stepLen, kRates[juce::jlimit (1, kNumRates - 1, st.rate)].beats / pps);
        Ls = juce::jmax (Ls, 24.0);
        // never create more than kMaxSlices slices
        Ls = juce::jmax (Ls, stepLen / (double) (kMaxSlices - 2));

        const bool rolls = (v.mode == Repeat || v.mode == Reverse);
        // amount 0.5 = steady repeats, > 0.5 = accelerating roll, < 0.5 = decelerating roll
        const double ratio = rolls ? 1.0 - 0.9 * ((double) st.amount - 0.5) : 1.0;
        const double minLen = juce::jmax (24.0, 0.002 * sr);
        double pos = 0.0, len = Ls;
        int k = 0;
        while (pos < stepLen - 1.0 && k < kMaxSlices)
        {
            v.start[k] = (int) std::llround (pos);
            if (k > 0 && v.start[k] <= v.start[k - 1]) v.start[k] = v.start[k - 1] + 1;
            pos += len;
            len = juce::jmin (juce::jmax (len * ratio, juce::jmin (minLen, Ls)), stepLen);
            ++k;
        }
        if (k == 0) { v.start[0] = 0; k = 1; }
        v.start[k] = (int) std::llround (pos);
        if (v.start[k] <= v.start[k - 1]) v.start[k] = v.start[k - 1] + 1;
        v.n = k;
        v.sliceAvg = Ls;

        switch (v.mode)
        {
            case Pitch:     v.speed = std::pow (2.0f, (st.amount - 0.5f) * 4.0f); break;
            case TapeStop:  v.stopT = juce::jmax (64.0, stepLen * (1.5 - 1.25 * (double) st.amount)); break;
            case Scatter:
                v.scatterJ = 1 + (int) (st.amount * 15.0f);
                v.scatterBase = juce::jlimit (1, (int) (kRingMask / 2) / 16, (int) std::llround (Ls));
                break;
            case Gate:      v.duty = juce::jlimit (0.05f, 0.95f, 1.0f - st.amount); break;
            default: break;
        }
    }

    int scatterOffset (const Voice& v, int k) const
    {
        const uint64_t h = mix64 (v.hash + (uint64_t) k * 0x9E3779B97F4A7C15ull);
        const int m = 1 + (int) (h % (uint64_t) v.scatterJ);
        return juce::jmin (m * v.scatterBase, (int) (kRingMask / 2));
    }

    void renderVoice (Voice& v, float* out, float decayLin, int declick)
    {
        const std::vector<float>* R = v.spec ? histS.data() : hist.data();
        int64_t e = t - v.S;
        if (e < 0) e = 0;

        if (v.mode == Pass || v.mode == Burst)
        {
            out[0] = rdI (R, 0, t); out[1] = rdI (R, 1, t);
            return;
        }

        if (v.mode == TapeStop)
        {
            const double ed = (double) e;
            const double pos = ed < v.stopT ? ed - ed * ed / (2.0 * v.stopT) : 0.5 * v.stopT;
            const double p = (double) v.S + pos;
            out[0] = rdF (R, 0, p); out[1] = rdF (R, 1, p);
            return;
        }

        while (v.k + 1 < v.n && e >= v.start[v.k + 1]) ++v.k;
        const int k = v.k;
        const int len = juce::jmax (2, v.start[k + 1] - v.start[k]);
        int p = (int) (e - v.start[k]);
        if (p >= len) p %= len;
        const int F = juce::jmax (2, juce::jmin (declick, len / 3));

        if (v.mode == Gate)
        {
            const float target = ((float) p < v.duty * (float) len) ? 1.0f : 0.0f;
            const float step = 1.0f / (float) F;
            v.gate += juce::jlimit (-step, step, target - v.gate);
            out[0] = rdI (R, 0, t) * v.gate;
            out[1] = rdI (R, 1, t) * v.gate;
            return;
        }

        if (k != v.lastK)
        {
            v.lastK = k;
            v.repGain = k >= 1 ? std::pow (decayLin, (float) k) : 1.0f;
            if (v.mode == Scatter) { v.dPrev = k > 0 ? scatterOffset (v, k - 1) : 0; v.dCur = scatterOffset (v, k); }
        }

        if (v.mode == Scatter)
        {
            for (int c = 0; c < 2; ++c)
            {
                float cur_ = rdI (R, c, t - v.dCur);
                if (k >= 1 && p < F)
                {
                    const float a = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::pi * (float) p / (float) F);
                    cur_ = a * cur_ + (1.0f - a) * rdI (R, c, t - v.dPrev);
                }
                out[c] = cur_ * v.repGain;
            }
            return;
        }

        // Repeat / Reverse / Pitch: loop of the first part of the step, with loop crossfade.
        const int lenPrev = k >= 1 ? juce::jmax (2, v.start[k] - v.start[k - 1]) : len;
        for (int c = 0; c < 2; ++c)
        {
            auto rq = [&] (int q, int slen) -> float
            {
                switch (v.mode)
                {
                    case Reverse: return rdI (R, c, v.S - 1 - q);
                    case Pitch:
                    {
                        const double s0 = (double) v.S - (v.speed > 1.0f ? (double) slen * ((double) v.speed - 1.0) : 0.0);
                        return rdF (R, c, s0 + (double) q * (double) v.speed);
                    }
                    default: return rdI (R, c, v.S + q);
                }
            };
            float y = rq (p, len);
            if (k >= 1 && p < F)
            {
                const float a = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::pi * (float) p / (float) F);
                y = a * y + (1.0f - a) * rq (lenPrev + p, lenPrev);
            }
            out[c] = y * v.repGain;
        }
    }

    //----------------------------------------------------------------- state
    SpectralProcessor spec;
    double sr = 44100.0;
    int64_t t = 0;
    std::array<std::vector<float>, 2> hist, histS, fbRing;
    int64_t fbW = 0;
    int64_t curAbsStep = kNoStep;
    Voice cur, prev;
    int xfadeLeft = 0, xfadeTotal = 1;
    float fbGain = 0.0f, fbDelay = 4000.0f;
    float fbHp[2] = { 0, 0 }, fbLp[2] = { 0, 0 };
};
}
