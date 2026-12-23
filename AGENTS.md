# Notes for AI coding agents

- **Name:** this branch (`lite`) is **EasyAudio Lite**, offered next to EasyAudio (branch `main`). Visible names say EasyAudio Lite; internal identifiers keep `Clarity` (classes, CMake target `ClarityXL`, test targets, `CLARITY_*` options). Lite has its own IDs (plugin code `EaLt`, CLAP ID `com.clarity-audio.easyaudio-lite`, preset folder `EasyAudio Lite Presets`) and they never change. Never merge `lite` into `main` or the other way round without checking these names. Release tags: `easyaudio-lite-vX.Y.Z`.

- **Build/test loop (Linux):** configure with `-DCLARITY_BUILD_TESTS=ON`, then run `ClarityEnhanceTest`, `ClarityEngineTest`, `ClarityTransientTest` and `ClaritySnapshot --proctest` (`ClarityLatencyProbe` prints where the latency comes from). All must print OK/PASSED before shipping. `ClaritySnapshot <png> <preset> <buttonComponentID>` renders the UI (e.g. `tabShaper`, `tabAnalyzer`, `tabMotion`) for visual checks.
- **Use `-j4` or less** when compiling JUCE on small machines; on Windows the bat uses `/m:1` + `CL=/MP2` because parallel MSBuild crashed a low-RAM laptop. LTO is disabled (MSVC ICE in LTCG).
- **Adding a parameter:** `ParamID` in `PluginProcessor.h` -> `createLayout()` -> the matching `current*()` struct builder -> UI attachment. Presets reset everything except `bypass` and `*On` toggles before applying their values.
- **Adding a processing stage:** keep latency constant (pad with `DelayLine`), add it to `prepareToPlay` latency sum and to `dryTotal`, provide a neutral path, extend `--proctest`.
- **Band splitting:** use `BandSplitter` (never raw LR filters) so the global filter mode applies; for fixed internal splits use Linear mode with slope 2 (minimal pre-ringing).
- **Linear-phase EQ curves:** build a magnitude lambda and call `BandSplitter::designFromMagnitude`; analog prototypes can be evaluated directly (no bilinear cramping, works above Nyquist corners such as a 40 kHz air band).
- Windows path assumptions live only in `Build-Windows.bat`.
- **SIMD:** hot loops go through `SimdMath.h` (SSE2 baseline, AVX2/FMA at runtime, NEON on ARM). No inline assembler (64-bit MSVC has none). FFTs on the audio thread use `RealFft` (not `juce::dsp::FFT`).
- **State:** Lite 1.0.0 is the first version, no older states exist.
- **Shaper hub:** a band that is hub-neutral (`ShapeBand::hubNeutral()`) must take the old `shapeBand` path so a neutral band is bit-exact. `Source/mmc/GainComputer` is shared with mmCompressor - fix bugs in both repos.
- **Keep work safe:** push work in progress to a `*-wip` branch after every step; release by pushing to `lite` with `[release easyaudio-lite-vX.Y.Z]` in the commit message.

- CLAP (1.5.4): `clap_juce_extensions_plugin` in CMakeLists.txt, pinned commit of free-audio/clap-juce-extensions (FetchContent). JUCE 8.0.11+ needs a newer clap-juce-extensions (headless module refactor) - bump both together.
- **Interface rule:** as few controls as possible, every control exists once, blocks that are off fold away, folding never changes the sound.
- **Keep the user manual current (rule since 1.5.7):** every change a user can see or hear updates `docs/MANUAL.md` in the same commit (chapter, signal flow, `version:`), re-renders `docs/img/*.png` (`ClaritySnapshot <png> 0 "<buttonIDs>" 1590`: `""`, `tabMotion`, `tabShaper,s1DynOn,s2DynOn,s2On,expert1` (`shaper.png`), `tabAnalyzer`) and rebuilds the PDF (`docs/EasyAudio-Lite-Manual.pdf`) with `python3 docs/build_manual.py <ClaritySnapshot>` (the parameter appendix is generated from the plugin - never edit `docs/PARAMETERS.md` by hand). CI ships `docs/EasyAudio-Lite-Manual.pdf` + `docs/img` in every release zip under `Manual/`.
