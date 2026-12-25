# Changelog - EasyAudio Lite

## 1.2.0

**ANALYZER**
- **Dynamic Mid/Side EQ**: with DYNAMIC on, the bell works only while its own frequency range is louder than **THRESH**. **ATTACK** and **RELEASE** follow the music (AUTO) or are set by hand. Mid and side have their own settings; DYNAMIC off is the classic EQ.
- **Phase of the EQ**: Linear Phase, Min Phase, Analog (12 dB/oct cuts) or Mixed. New projects start with **Mixed**: Min Phase below 160 Hz, so the bass does not ring before a hit, Linear Phase above. The latency is the same for all of them.
- **Correlation per frequency** as a strip below the spectrum: shows where the sound cancels in mono.

**Whole plugin**
- **Undo and redo** in the header, 100 steps, including presets.

**Under the hood**
- Moving a point of the EQ takes no memory from the heap and redesigns only the channel that changed.
- No heap memory on the audio thread from the very first block on (before: one small allocation in the first block), and no system messages from it when LIVE is switched.
- Switches report exactly on or off to the DAW after loading a project; every build is checked with pluginval at its highest level.
- New test for the EQ: response, pre-ringing, dynamics and latency in every phase mode.

**Older projects** keep the linear-phase EQ and sound the same as before.

## 1.1.0

**CLEAN**
- **Keep Punch**: the cleaner lets through what a drum hit adds; whistles and shimmer underneath stay cleaned.
- **Mix** next to Strength: parallel cleaning, time aligned.
- Masking, the search for resonances and Hole Fill follow the ERB scale of human hearing.

**RESYNTH**
- Low, Mid and High are one **harmonic EQ**: 48 narrow bands add harmonics instead of level, so chords stay clean. Color chooses which harmonics.

**SHAPER**
- Dynamics: **EXPAND** (upward expansion), **RANGE**, and **UP FLOOR** can follow the threshold.
- Punch: **FOCUS**, **LENGTH** and **SOFT** for its shape.
- Saturation: **Tape** (magnetic hysteresis).

**Whole plugin**
- **Wet**: original and processed sound, time aligned.
- **CEILING**: true-peak limit at the very end.
- Controls move without steps.
- The analyzer smooths with the width of the hearing filters.
- Every control exists once. Rarely used ones only appear when a project uses them.

**Fixed**
- Typed values: `5 %` became 100 %, and units like `2.5 kHz` or `L 30` were not understood. Now the unit is optional, in the plugin window and in the DAW.
- The audio thread no longer takes memory from the heap.

**Under the hood**
- FFT and vector math use [KFR](https://kfr.dev) 7.3.0. The Windows version is built with Clang.
- Slightly less CPU load than with the previous FFT (Windows, default preset: 2.5 instead of 2.6 % of one core).
- Long functions split into named steps, every source file says what it is for; the sound is bit-identical before and after.
- New tests for typed values, memory use and CPU load; the Windows build is tested on Windows as well.

**Projects from 1.0** keep their sound until you click to update them (manual, section 7.2).

## 1.0.0

First version: EasyAudio with a simpler window.
