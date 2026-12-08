#pragma once
// Shared parameter definitions for Spectral Beat Slicer. ASCII only on purpose.

namespace sbs
{
constexpr int kMaxSteps = 32;

enum Mode { Pass = 0, Repeat, Reverse, Pitch, TapeStop, Scatter, Gate, Burst, NumModes };

inline constexpr const char* kModeNames[NumModes] = {
    "Pass", "Repeat", "Reverse", "Pitch", "Tape Stop", "Scatter", "Gate", "FB Burst" };
inline constexpr const char* kModeShort[NumModes] = {
    "PASS", "REP", "REV", "PITCH", "TAPE", "SCAT", "GATE", "FB" };

struct RateDef { const char* name; double beats; };   // beats = quarter notes; 0 = "same as step"
inline constexpr RateDef kRates[] = {
    { "Step", 0.0 },
    { "1/4.", 1.5 },   { "1/4", 1.0 },       { "1/4T", 2.0 / 3.0 },
    { "1/8.", 0.75 },  { "1/8", 0.5 },       { "1/8T", 1.0 / 3.0 },
    { "1/16.", 0.375 },{ "1/16", 0.25 },     { "1/16T", 1.0 / 6.0 },
    { "1/32.", 0.1875 },{ "1/32", 0.125 },   { "1/32T", 1.0 / 12.0 },
    { "1/64", 0.0625 },{ "1/64T", 1.0 / 24.0 },
    { "1/128", 0.03125 }, { "1/128T", 1.0 / 48.0 } };
inline constexpr int kNumRates = (int) (sizeof (kRates) / sizeof (kRates[0]));

// Rates the random "Variation" engine may pick from (indices into kRates)
inline constexpr int kRandRates[] = { 5, 6, 8, 8, 9, 11, 11, 12, 13, 14, 15 };
inline constexpr int kNumRandRates = (int) (sizeof (kRandRates) / sizeof (kRandRates[0]));
// Modes the random engine may pick from
inline constexpr int kRandModes[] = { Pass, Repeat, Repeat, Repeat, Reverse, Pitch, TapeStop,
                                      Scatter, Scatter, Gate, Burst };
inline constexpr int kNumRandModes = (int) (sizeof (kRandModes) / sizeof (kRandModes[0]));

struct StepSizeDef { const char* name; double beats; };
inline constexpr StepSizeDef kStepSizes[] = {
    { "1/2", 2.0 }, { "1/4", 1.0 }, { "1/8", 0.5 }, { "1/16", 0.25 }, { "1/32", 0.125 },
    { "1/8T", 1.0 / 3.0 }, { "1/16T", 1.0 / 6.0 }, { "1/32T", 1.0 / 12.0 } };
inline constexpr int kNumStepSizes = (int) (sizeof (kStepSizes) / sizeof (kStepSizes[0]));

inline constexpr const char* kEvolveNames[] = { "Static", "Every cycle", "2 cycles", "4 cycles", "8 cycles" };
inline constexpr int kEvolveDiv[] = { 0, 1, 2, 4, 8 };
inline constexpr const char* kSpecSizeNames[] = { "512 (fast)", "1024", "2048 (smooth)" };
inline constexpr const char* kSpecModeNames[] = { "Denoise", "Residue" };
inline constexpr const char* kStepSpecNames[] = { "Off", "Denoise", "Freeze" };

struct StepSettings
{
    int mode = Pass;
    int rate = 0;
    int spec = 0;          // 0 off, 1 spectral source, 2 spectral freeze
    float amount = 0.5f;
};

struct Params
{
    float mix = 1.0f, outGain = 1.0f;
    int stepSize = 3, patLen = 16;
    float swing = 0.0f, declickMs = 3.0f;
    float variation = 0.0f;
    int seed = 1, evolve = 1;
    float specChance = 0.3f;
    float decay = 0.0f;                     // dB lost per repeat
    float fbAmt = 0.0f, fbTone = 5000.0f, fbDrive = 0.3f;
    int fbTime = 0;                         // 0 = follow slice length, else index into kRates
    bool safety = true;
    float sAmount = 0.6f, sThresh = 0.0f, sFloor = -60.0f, sHollow = 1.0f, sSmear = 0.0f;
    int sShift = 0, sMode = 0, sSize = 1;
    StepSettings steps[kMaxSteps];
};
}
