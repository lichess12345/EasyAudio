# EasyAudio Lite

**[EasyAudio](https://github.com/lichess12345/EasyAudio) with a simpler window** - open-source restoration / mastering plugin (VST3 + CLAP + Standalone) for AI-generated and codec-damaged audio (Suno, Udio, MP3, low-bitrate streams). Same sound engine, fewer controls on screen.

**Download:** [Releases](https://github.com/lichess12345/EasyAudio/releases), look for *EasyAudio Lite*. **User manual (PDF):** [docs/EasyAudio-Lite-Manual.pdf](docs/EasyAudio-Lite-Manual.pdf), also in every release zip. Source: [docs/MANUAL.md](docs/MANUAL.md), all parameters: [docs/PARAMETERS.md](docs/PARAMETERS.md).

## What is different from EasyAudio

| | EasyAudio | EasyAudio Lite |
|---|---|---|
| SHAPER | two pages (MATRIX, SAT / CLIP), some controls on both | one page, every control once |
| Band compressor | six detector models, times by hand or AUTO | **SLOW / MEDIUM / FAST**: attack and release follow the material; EXPERT for times by hand |
| Blocks that are off | greyed out | folded away, settings are kept |
| Section on/off | second row of buttons | a dot on each tab |
| Resolution, oversampling, band filter | always visible (band filter on two pages) | behind **QUALITY** |
| CLEAN fine settings | always visible | **ADVANCED**, folded; the line shows how many were changed |

MOTION, the saturation and the stereo tools are the same code as in EasyAudio 1.0.4. **New in Lite 1.2:** a dynamic Mid/Side EQ with a choice of phase, correlation per frequency, undo and redo. **New in Lite 1.1:** RESYNTH as a harmonic EQ, the ERB hearing scale and Keep Punch in CLEAN, EXPAND and RANGE in the dynamics, the shape of the PUNCH, Tape saturation, Wet for the whole plugin, CEILING and controls that move without steps. All changes: [CHANGELOG.md](CHANGELOG.md). Projects saved with Lite 1.0 keep their sound until you click to update. Both plugins can be installed side by side: Lite has its own plugin IDs and its own preset folder. Projects do not switch from one to the other.

This is the `lite` branch; the `main` branch holds EasyAudio and the full development history.

Built with JUCE 8 and KFR 7 (FFT), CMake. Latency 156.8 ms (LIVE mode 15.9 ms) at 48 kHz.

> Made by a musician together with an AI coding agent. Every DSP block is self-contained, documented and covered by
> offline tests. See [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md) and [`AGENTS.md`](AGENTS.md).

## Features

| Tab / block | What it does |
|---|---|
| **CLEAN** | **De-Click**: removes the metallic snaps AI codecs put on syllable onsets. STFT spectral cleaner. HPSS split (median over time = harmonic, median over frequency = percussive); energy that is neither (AI shimmer, codec "birdies", watery hash) is attenuated, weighted by flux and a draggable 4-node band-weight curve. Resonance suppressor (peaks above a smoothed envelope, persistence-weighted). **Keep Punch** lets through what a drum hit adds, while whistles and shimmer underneath stay cleaned; **Mix** blends the original in (parallel, time aligned). Delta monitoring. **Standard** (one 2048 STFT) or **Multi** resolution (4096 below / 1024 above a linear-phase 2 kHz split). Optional **Masking** (Johnston model as in noise-repellent / libspecbleach, on the ERB scale of human hearing): only artifacts that are audible next to the music are reduced, masked ones are left alone. Switched off = FFT not computed at all. **Hole Fill**: matched noise into the reduced bins, capped at -12 dB of the removed energy, so strong cleaning leaves no holes (0 % = off). |
| **RESYNTH** | *SUB*: sub-octave synthesis (upper limit set as a **musical note** E1-C3). *LOW / MID / HIGH*: a **harmonic EQ** (boost by added harmonics, 48 ERB-spaced bands inside, chords stay clean) with COLOR. *AIR*: **air band** in the style of classic passive air-band EQs (boost-only broad shelf, 2.5/5/10/15/20/40 kHz, up to +15 dB, linear phase, modelled in the analog domain so 40 kHz works without cramping) + **Air Regen** (bandwidth extension: rebuilds the top octave that codecs cut off). |
| **MOTION** | 4 bands, each switchable: slow random allpass/gain drift independently per channel (analog "breathing"), spread, lean. Inspired by the idea behind Lacuna-style stereo animators. |
| **SHAPER** | One page, one column per band (Low/Mid/High): **STEREO** (mid / side) and **HITS/TAILS** (onsets / what rings on) decide *where* the band's processing acts (only the delta processed - dry is weighted, the dry band is never touched); per-band **transient shaper** (PUNCH / TAIL, with FOCUS, LENGTH, SOFT); **DYNAMICS** (Down / Up / Dual / **Expand**, RANGE) with **SLOW / MEDIUM / FAST**: attack and release follow the material, EXPERT sets them by hand; **SATURATION**: Soft/Hard clip, Tanh, Sine/Tri fold, **Tape** (magnetic hysteresis) with drive, **odd / even / both** harmonics, ceiling and mix; band **OUTPUT**. Blocks that are off fold away. Anti-aliasing = oversampling (FIR half-band, max quality) **plus 2nd-order ADAA on the nonlinear residual** (the clean part passes without any high-frequency loss). DC created by asymmetry is removed from the *difference signal only*. |
| **ANALYZER** | SPAN-style analyzer (Blackman-Harris, 4k-32k FFT, smoothing by hearing filters (ERB) or fractions of an octave, slope, averaging, max hold, hover readout with note names), **Mid + Side in two colours**. Utility-style **stereo section**: Mono, Bass Mono (20-300 Hz, 12/24/48 dB/oct) with Audition, Width 0-400 % (only the room gets wider, panned sources stay), Balance and a **Mid/Side EQ** (per channel: high pass - bell - low pass, each band click-to-toggle, drag on the spectrum) in Linear, Min, Analog or Mixed Phase, with a **dynamic bell** (THRESH, ATTACK, RELEASE or AUTO). **Correlation per frequency** as a strip below the spectrum. Whole section switchable. |
| **Global** | Band filters for Motion + Shaper: **Min Phase** (LR24), **Analog** (LR12), **Mixed** (min phase below an adjustable split, linear phase above), **Linear Phase** (LR-shaped FIR, selectable slope), **Low Pre-Ring** (Linear Phase magnitudes with a blended min-phase phase in the bass - no pre-ringing in the low bands). Oversampling live/render **Off / Mid / HQ**: the factor follows the project sample rate - Mid = 2x at 44.1/48 kHz and off from 88.2 kHz, HQ = 4x at 44.1/48 kHz, 2x at 88.2/96 kHz, off at 176.4/192 kHz; render is used automatically when the host bounces offline. Auto gain (output follows input level), volume in/out with gang link, **Wet** (parallel processing, in time), **CEILING** (true-peak limit at the very end), bit-exact latency-compensated bypass with optional **level-matched A/B** (MATCH), automatic DC removal, resizable UI, 9 factory presets plus **your own presets** (SAVE button / preset menu, stored as `.clxpreset` XML in `Documents/EasyAudio Lite Presets`, shared by every DAW). |

Constant latency in every setting (≈ 157 ms at 48 kHz, mostly linear-phase filters + the 4096 STFT); the host compensates it.

**LIVE mode** (header button): about 16 ms at 48 kHz for tracking and live playing. CLEAN uses one short STFT and all filters are minimum phase.

## Build

### Windows (one click)
1. Download / clone this repo.
2. Double-click **`Build-Windows.bat`** (asks for admin rights once).
   It installs VS 2022 Build Tools + CMake via winget if missing, clones JUCE 8.0.4, builds gently (2 compiler processes),
   closes Bitwig (to release the old DLL — save your project first!) and installs to `C:\Program Files\Common Files\VST3\EasyAudio Lite.vst3`.
   Log: `Documents\easyaudio-build-log.txt`.

### Manual (any OS)
```bash
git clone --branch 8.0.4 --depth 1 https://github.com/juce-framework/JUCE.git JUCE
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target ClarityXL_VST3
```
Compilers: Windows Clang (`cmake -A x64 -T ClangCL ...`; it also builds with MSVC, but KFR is then much slower), Linux GCC 12 or later, macOS Xcode. CMake fetches KFR.

### Tests (Linux, headless)
```bash
cmake -B build-test -DCMAKE_BUILD_TYPE=Release -DCLARITY_BUILD_TESTS=ON
cmake --build build-test -j4
./build-test/ClarityEngineTest_artefacts/Release/ClarityEngineTest        # spectral engine
./build-test/ClarityEnhanceTest_artefacts/Release/ClarityEnhanceTest      # crossovers, motion, shaper, chain
./build-test/ClaritySnapshot_artefacts/Release/ClaritySnapshot --proctest # full processor: bypass, latency, auto gain, M/S EQ ...
./build-test/ClaritySnapshot_artefacts/Release/ClaritySnapshot --bench 0  # CPU load with factory preset 0
./build-test/ClaritySnapshot_artefacts/Release/ClaritySnapshot out.png 0 tabAnalyzer   # UI screenshot
./build-test/ClarityTransientTest   # loudness (BS.1770), true peak, de-click, transient shaper
```
Headless Linux builds may need stub X11 extension headers (`-DCMAKE_CXX_FLAGS=-I/path/to/stubs`); ALSA/JACK/curl are disabled in CMake.

## Quick start
- AI vocal / Suno master: preset **AI Vocal Shimmer** or **Restore Lost (Suno Master)**, then press **Delta** to hear only what is removed.
- Dull, cut-off top end: **Air Regen 20-40 %**, then **Air Band** at 10-20 kHz. (40 kHz is very subtle.)
- Bass to mono: Analyzer tab -> Bass Mono 100 % at 100-150 Hz, check with Audition.
- Side bass out, keep it in the mid: Analyzer -> **EQ SIDE**, click the high-pass point, drag it to ~150 Hz.

## Credits & inspiration
- Shimmer detection ideas: [Deshimmer](https://github.com/TheApeMachine) (MIT) - implementation here is original.
- Air band behaviour modelled after published descriptions of the Mäag Audio EQ4 and the free Luftikus (lkjb).
- Waveshaper/clipper workflow inspired by Piranha (Darkpalace Studio), StandardCLIP (SIR Audio Tools), MWaveShaper (MeldaProduction).
- Analyzer modelled on the workflow of Voxengo SPAN, stereo tools on Ableton Utility.

All names are trademarks of their owners; this project is not affiliated with or endorsed by any of them and contains none of their code.

## License
**AGPL-3.0** (required because the plugin links JUCE 8 under its AGPLv3 option). See `LICENSE`.

FFT and vector math: [KFR](https://kfr.dev) 7.3.0, GPL 2 or later (used here under GPL 3).
