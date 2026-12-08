# Spectral Beat Slicer

A tempo-synced, real-time beat slicer / glitch effect (VST3) with a spectral "over-pushed denoiser"
engine and a safe synced feedback loop. It is an **effect**: put it on a channel and it slices the
incoming audio live. No MIDI needed.

---------------------------------------------------------------------
## 1. Getting your VST3 (no programming, only the GitHub website)

1. Sign in at github.com, click **+** (top right) -> **New repository**. Name it `SpectralBeatSlicer`,
   keep it Public (Private also works), tick **Add a README** is NOT needed. Click **Create repository**.
2. On the empty repo page click **uploading an existing file**.
3. Unzip the project on your computer. Drag the **contents** of the folder (`CMakeLists.txt`, `README.md`,
   `.gitignore`, and the `Source` folder) into the GitHub upload box. Click **Commit changes**.
4. The build recipe lives in a hidden folder, so add it by hand:
   **Add file -> Create new file**, type exactly `.github/workflows/build.yml` as the file name
   (typing the slashes creates the folders), paste in the whole contents of the `build.yml` from the zip, click **Commit changes**.
   (If you can see hidden files on your computer you can instead drag the `.github` folder in at step 3.
   On a Mac press Cmd+Shift+. in Finder to show hidden files.)
5. Click the **Actions** tab. If asked, click "I understand my workflows, go ahead and enable them".
   A run called "Build Spectral Beat Slicer" starts by itself (or choose it on the left -> **Run workflow**).
   It takes about 8-15 minutes the first time (it downloads the JUCE framework and compiles for Windows and macOS).
6. When the run has green ticks, open it and scroll to **Artifacts** at the bottom. Download
   `Spectral-Beat-Slicer-Windows-VST3` or `Spectral-Beat-Slicer-macOS-VST3`.
   If a job shows a red cross, open it, copy the red error text and send it to me - I'll fix it.

## 2. Installing

**Windows:** unzip the download. Copy the folder `Spectral Beat Slicer.vst3` to
`C:\Program Files\Common Files\VST3\`. Rescan plugins in your DAW.

**macOS:** unzip, then copy `Spectral Beat Slicer.vst3` to `~/Library/Audio/Plug-Ins/VST3/`
(or `/Library/Audio/Plug-Ins/VST3/`). Because the file comes from the internet and is not notarised,
macOS may block it. Open Terminal and run:

    xattr -cr ~/Library/Audio/Plug-Ins/VST3/"Spectral Beat Slicer.vst3"

then rescan plugins in your DAW. (It's a universal build: Apple Silicon and Intel.)

---------------------------------------------------------------------
## 3. How it works (the signal flow)

* The plugin reads the host's tempo and **musical position (PPQ)** for every single sample, so step
  boundaries are sample-accurate and re-lock instantly after loops, jumps and tempo changes.
  If the transport is stopped it free-runs on the tempo grid so you can still audition it.
* It reports a **latency of one FFT window (default 1024 samples)** so your DAW compensates it and
  everything stays phase-aligned with your other tracks. The status line in the plugin shows it.
* Audio is written into a long history buffer. Each *step* of the pattern decides how that history is
  read back, so slices are exact copies of what actually played, on the grid. Switching between
  different slice rates (8ths, 16ths, 32nds, 64ths, triplets, dotted ... up to 1/128) always happens
  on a step boundary, in time.
* A tiny crossfade ("Declick") is applied at every loop point and step change so there are no clicks,
  without softening transients.

### The pattern grid (top)
32 steps, you choose how many are used (Pattern Length). Click a step to edit it.
Each step has:

| Setting | What it does |
|---|---|
| **Mode** | what happens on this step (see below) |
| **Slice rate** | the size of the slices inside the step: Step (=whole step), 1/4 ... 1/128, triplets, dotted |
| **Amount** | a mode-specific control |
| **Spectral** | Off / **Denoise** (the slice comes from the hollow spectral engine) / **Freeze** (spectral drone) |

**Modes**
* **Pass** - audio goes through untouched.
* **Repeat** - the first slice plays live, then loops. *Amount*: 50% = steady repeat, higher = accelerating roll (slices get shorter), lower = decelerating roll.
* **Reverse** - plays the audio *just before* this step backwards in loops of the slice size (continuous with the past, so it feels like a real reverse).
* **Pitch** - repeats the slice at a different speed. *Amount*: 50% = normal, 25% = octave down, 75% = octave up, 0/100% = two octaves.
* **Tape Stop** - the audio slows to a halt across the step. *Amount*: how fast it stops.
* **Scatter** - every slice is replaced by a slice from 1-N slices ago (seeded random, so it is repeatable). *Amount*: how far back it can reach. This is the proper "beat rearranger".
* **Gate** - rhythmic chop at the slice rate. *Amount*: gate length.
* **FB Burst** - opens the feedback loop on this step. *Amount*: feedback strength, delay time follows the slice rate.

### Timing and variation
* **Step Size** - length of each grid step (1/2 ... 1/32T). **Swing** - MPC-style swing on the steps.
* **Variation** - chance that a step is replaced by a random one. The randomness is seeded from
  **Seed + cycle number + step number**, so it is perfectly repeatable and tight, never random per play.
  **Evolve** sets how often it re-rolls (Static = identical every cycle).
* **Spec Chance** - how likely a randomised step is to use the spectral engine.
* **Repeat Decay** - each repeat gets quieter by N dB (stutter that fades away).
* **Randomise / Clear** - fill or wipe the pattern.

### Synced feedback (safe)
The slicer output is fed back into the slicer input through a delay that equals the **slice length**
(or a fixed note value with *FB Time*). In the loop: a high-pass (no rumble), an adjustable low-pass
(**FB Tone**), and a soft saturator (**FB Drive**) whose ceiling is about -6 dB, so it can build into
wild, screaming loops but physically cannot run away. A final soft limiter stops everything at
about -1 dBFS (**Safety limiter**, on by default). Feedback is the global **Feedback** knob (always on)
plus the FB Burst steps (per-step bursts).

### Spectral engine (the "pushed too far denoiser")
A continuous STFT (75% overlap) learns the noise floor of your audio per frequency bin, then subtracts
it far too aggressively, leaving the hollow, watery, glassy bin-fragments you get when a denoiser is
over-driven. It always runs in the background; a step with Spectral = Denoise/Freeze simply listens to it.
* **Amount** - how hard it subtracts (0 = transparent).
* **Threshold** - move the assumed noise floor up/down (higher = more is removed = sparser, more hollow).
* **Floor** - how quiet removed bins are allowed to get (-80 dB = totally gone).
* **Hollow** - sharpens the gain curve; more = sparser "bubbling" fragments.
* **Smear** - blurs the gain across neighbouring bins (smoother, more vocal/vowel-like).
* **Bin Shift** - shifts the whole spectrum up/down in bins (metallic, inharmonic).
* **Mode: Residue** - plays what the denoiser *removed* instead, ghostly and airy.
* **FFT Size** - 512 (grainier, lower latency), 1024, 2048 (smoother, more latency).
* **Freeze** step - holds the spectrum of the moment the step starts as a drone.

### Tips
* Start with Variation 0 and build a pattern by hand, then bring Variation up to 20-40% for life.
* Spectral on an otherwise quiet/sparse source (hats, vocals, pads) gives the most dramatic hollow sounds.
* Feedback 20-40% with FB Time = 1/16 and a few Repeat steps gives dub-like glitch trails.
* All parameters are automatable (including every step), so you can automate Seed or Pattern Length for fills.

---------------------------------------------------------------------
## 4. Notes
* Built with the JUCE framework (https://juce.com). JUCE is dual-licensed (AGPLv3 / commercial-or-personal
  JUCE licence). For private use this is fine; if you plan to sell or distribute the plugin, read JUCE's licence terms first.
* Plugin format: VST3, stereo in / stereo out.
