# EasyAudio Lite architecture

(EasyAudio was called Clarity-XL until 1.5.9; source files, classes and test targets keep the `Clarity` prefix.)

Signal flow (all stages latency-aligned, total latency constant for every setting):

```
input ─► Volume In ─► CLEAN (STFT engine[s]) ─► DE-CLICK ─► CharacterChain ─► DC removal ─► StereoTools ─► Auto Gain ─► Wet ─► Volume Out ─► CEILING true-peak guard (1.5.9, `TruePeakGuard`: BS.1770 4x detection, sliding-min + box-average look-ahead gain, 1 ms, constant latency; bypass passes through it as pure delay)
  │                                              │                                (FIR, M/S)
  └─► dryTotal delay (bit-exact bypass) ─────────┴── Resynthesis (oversampled lane)
                                                     Motion (base rate, BandSplitter)
                                                     Shaper (BandSplitter ► per band, oversampled:
                                                       transient shaper ► dynamics (mmc) ► saturation / harmonics ► out
                                                       ► delta matrix M/S × transient/sustain)
```

## Source map

| File | Responsibility |
|---|---|
| `SpectralEngine.*` | STFT with an asymmetric window pair (1.5.0, Mauler & Martin): analysis = rising sqrt-Hann over K-M + falling sqrt-Hann(2M), synthesis = Hann(2M)/analysis on the last 2M samples, hop M = K/4, latency = K/2. Linked-stereo magnitude, HPSS medians, shimmer score (residual × flux/deviation × spikiness, HF-aware), resonance excess over a smoothed envelope with persistence, soft knee, attack/release per bin, band-weight nodes. Relative level gates (quiet HF of real masters is far below -80 dBFS/bin). Optional masking: artifact reduction scaled by audibility against the Johnston masking threshold of the wanted (harmonic + percussive) signal (tonality offset / 5.5 dB). Two hearing models (`EarModel`, parameter `earModel`): **ERB** (1.1, default): 1-ERB bands, rounded-exponential spreading (1+pg)exp(-pg) with p g = 4 per ERB towards lower and 2.8 towards higher frequencies, tonal offset 14.5 + 0.615 per ERB; resonance envelope +-0.75..3.2 ERB, hole fill averaged over 1 ERB. **Bark** (1.0): 1-Bark bands, Schroeder spreading, 14.5+z, widths as a fraction of the frequency; bit-exact to 1.0. |
| `Erb.h` | (1.1) ERB width and ERB-number scale (Glasberg & Moore 1990), the one source for everything that follows hearing. |
| `SpectralEngine.*` (hole fill, 1.0.3) | `addHoleFill`: per channel, removed amplitude fraction d = 1 - g per bin (g without the brightness shelf); 1-ERB (Bark model: 1/6-octave) prefix-sum averages of abs(X)^2 and d^2 abs(X)^2, one-pole smoothed (80 ms); A = amount * min(d * sqrt(Pt), 10^(-12/20) * sqrt(min(Rt, 4R))); fill = A * X/abs(X) * e^(i psi_k) with one xorshift rotation per bin and frame shared by the channels; own IFFT, overlap-added with a power-complementary sine window over the last 2M samples scaled by sqrt(K / sum(a^2)) (same latency as the main path). holeFill = 0 skips all of it (bit-exact). |
| `Crossover.*` | `PartitionedFir`: uniform-partitioned overlap-save convolution, several IRs share one input spectrum, IR changes crossfade over one partition, two-slot generation scheme (safe while the audio thread reads). `BandSplitter`: N-band split, modes MinPhase (LR24 + allpass compensation), Analog (LR12, inverted HP), Mixed (IIR below `mixHz`, default 250 Hz, FIR above), Linear (complementary FIR: bands = differences of low-passes, so the band sum is exact by construction), LowPreRing (1.0.1: the same complementary FIR structure, but all low-passes and a 4th IR - the allpass that replaces the delayed identity for the top band - share one phase curve `blendPhase`: weighted sum of LR4 allpass phases, tapered to a multiple of 2 pi at Nyquist; `designFromResponse` builds FIRs from magnitude + phase with a Tukey window). `designFromMagnitude`: linear-phase FIR from any zero-phase magnitude (dense grid IFFT, Hann window). |
| `SimdMath.h`, `SimdKernels.cpp` | Complex MAC, dot product and median, written once with KFR vector types and compiled per instruction set: baseline (SSE2 on x86-64, NEON on ARM) and AVX2+FMA, selected at runtime. |
| `RealFft.*` | Real FFT for the engine, the crossover, AMBIENCE and the analyzer, computed by [KFR](https://kfr.dev) 7.3.0 (SSE2 to AVX2, selected at runtime). Split or JUCE layout, JUCE scaling; only the constructor allocates. KFR needs C++20 and is visible in the library `clarity_math` only. |
| `Enhancer.*` | Sub-octave divider (envelope following), 3-band harmonic exciter, Air Regen (bandwidth extension). |
| `HarmonicEq.*` | (1.1) LOW / MID / HIGH as a harmonic EQ. 48 complex 4th-order gammatone bands, 0.75 ERB apart (at least 40 Hz wide); per band the instantaneous frequency is measured, the band filter is inverted exactly at that frequency and triangular ownership weights that sum to 1 give each partial one owner. Harmonics n = 2, 3, 4 are a cos(n phi), so level independent, without intermodulation between bands and without aliasing (n f above 0.49 fs is skipped): no oversampling, zero latency. The EQ curve (two shelves, one bell, shapes in ERB) is read at the target frequency n f. Runs at the base rate in `CharacterChain`, added behind the oversampled lane. SSE2 / NEON through `F4`. |
| `MotionStage.*` | 4-band drift/spread/lean/level, per-band on/off, crossfades neutral <-> active, pure-delay neutral path. |
| `Shaper.*` | Curves + closed-form first and second antiderivatives (incl. dilogarithm for tanh); 2nd-order ADAA (Bilbao et al. 2017) applied to the nonlinear residual r(x) = f(x) - x only, linear part passed with the exact one-sample ADAA2 delay (flat response); every band path delayed one lane sample, padded to one base sample per lane; asym via bias + softer negative side, env-normalised Chebyshev 2nd/3rd generators, DC removal on the difference only. *Tape* is `TapeHysteresis.h` (Jiles-Atherton, solved per step, no ADAA). Moving settings: `Settings` glides them (`Glide.h`) and the band runs in pieces of 8 samples until they arrive; switches and curves fade out, change, fade in. **Hub (1.5)** per band when not neutral (`hubBand`): transient gain (`TransientCore`) -> linked dynamics (`BandDetector` + `mmc::gain`) -> saturation; *even only* runs a twin shaper on -u and keeps ud + (y(u) + y(-u)) / 2; band output; then the delta (processed - dry, both one lane sample late) is weighted: M/S split with w_mid = min(1, 1+x), w_side = min(1, 1-x) and w = w_T·mask + w_S·(1-mask). Neutral bands take the 1.4 path (bit-exact). |
| `TransientCore.h` | (1.5) Shared transient / sustain analysis on a linked level: differential envelopes (onset = fast vs. slow attack, tail = long vs. short release), `mask()` 0..1 for the matrix and `gain(attack, sustain)` for the per-band transient shaper (exactly 1 when both are 0). `setShape` (1.1): FOCUS (soft gate on the onset), LENGTH (attack time of the slow follower), SOFT (rise time of the gain) act on the attack gain only; defaults are bit-exact to 1.0. Replaces three separate envelope implementations. |
| `mmc/*` | `GainComputer` from mmCompressor (same author, AGPL-3.0): down / up / dual, C1-continuous soft knee, +18 dB clamp. EXPAND (1.1) is `ShaperStage::expandGainDb`: slope (ratio - 1) above the threshold, soft knee, tanh ceiling at RANGE / 12 dB. The upward part fades out over 12 dB below UP FLOOR (done in `Shaper.cpp`). |
| `BandDetector.h` | (Lite) Level detector of the band dynamics: SLOW / MEDIUM / FAST scale and limit one crest-factor law (Giannoulis / Massberg / Reiss 2013); a second envelope charged only by sustained level slows the release after long loud parts; times scale per band; coefficients update every 32 lane samples, independent of the host block size. Manual times are plain exponentials. |
| `CharacterChain.*` | Lanes 1x/2x/4x/8x padded to equal latency (live/render switch never changes PDC); Resynthesis -> Motion -> Shaper. |
| `StereoTools.*` | One FIR pass per M and S channel with two outputs (below/above bass-mono frequency) that already contain the M/S EQ and the air band: bass mono, width, audition, mid/side volume, balance - time aligned; bass mono and air band linear phase, the EQ as chosen. A dynamic bell adds two outputs (low / high). Redesign rate-limited, crossfaded. |
| `MidSideEq.*` | (1.2) Bands of the M/S EQ and their phase (`EqPhase`: Linear, Minimum, Analog, Mixed). `EqResponse` computes the complex response; a dynamic bell is split off as `base + w * bell part`, so nothing is redesigned while its gain moves. |
| `DynamicBell.h` | (1.2) Weight `w` of the dynamic bell: band pass at the bell -> `BandDetector` -> threshold, 0.75 dB/dB, limited to the gain of the bell. The weight is delayed by the FIR latency minus 5 ms look-ahead. |
| `FirDesigner.h` | (1.2) FIR design from a frequency response: linear phase, minimum phase (cepstrum) or any phase around the centre. Owns its FFTs and work memory, so a redesign on the audio thread takes no heap memory. |
| `AmbienceSide.*` | (1.0.4) Diffuse part of the side signal for WIDTH. STFT (N = half the FIR length, hop N/4, sqrt-Hann), powers PL, PR and cross power PLR smoothed over 150 ms; direct share = sqrt((PL-PR)^2 + 4 abs(PLR)^2) / (PL+PR); output = (1 - direct) * S * (side EQ, air band, bass-mono high pass). `StereoTools` adds (width - 1) times this to the unchanged side signal. Latency N, inside the FIR latency, so nothing is added. Not computed at 100 % and in LIVE. |
| `Analyzer.*` | Lock-free capture ring (audio thread) + FFT on the GUI thread, Blackman-Harris, prefix-sum smoothing over one ERB or a fraction of an octave. `AiCheck` (1.4.0): reads only new audio from the ring (monotonic sample counter), 4096 Hann frames of M/S, accumulates shimmer / fog / bass S/M / S/M since reset. |
| `Loudness.*` | (1.4.0) BS.1770-4 meter: K-weighting for any sample rate, 100 ms hops, momentary / short-term, integrated via a 0.05 dB histogram of gating blocks (absolute -70, relative -10 LU); true peak by 4x polyphase Kaiser sinc. Audio thread, results in atomics. |
| `TransientStage.*` | (1.4.0) De-click (linear-phase complementary 2.5 kHz FIR split, run detection with look-ahead, gain only on the high band, gain 1 = delayed input bit-exact; 1.5.0: 2.5 ms confirmation window cancels broadband onsets). Placed after CLEAN; constant latency in every setting. Since 1.5 de-click only: the transient shaper moved into the Shaper hub (per band). |
| `Parameters.h/.cpp` | `ParamID` (all IDs) and `createLayout` (names, ranges, defaults, and `Text`: how a value is shown and how typed text is read back). IDs are part of saved projects and never change. |
| `ParameterPointers.h` | Direct access to the values of all numbered parameters (per band, node, channel), looked up once when the plugin is created: building their IDs takes heap memory, which the audio thread must not do. A new numbered parameter gets a member here. |
| `Presets.cpp` | Factory presets, user presets, saved state. `upgradeState`: a state without `enhMode` / `earModel` is from 1.0 and keeps the 1.0 sound; without `eqPhase` (before 1.2) the M/S EQ stays linear phase. |
| `PluginProcessor.*` | Reads the parameters into the parameter structs (`current*()`), stage order (`processBlock`, `runClean` = `processClean` with its fades, `removeDc`, `processStereo`, `applyAutoGain`), oversampling `laneForTarget`, latency bookkeeping, bit-exact bypass. |
| `PluginEditor.*` | Host window only: scales `ClarityMainView` (1060x740) with a fixed aspect ratio. |
| `EditHistory.*` | (1.2) Undo / redo: one step per control gesture, a loaded preset is one step (`recordAll`). Automation is not recorded. Buttons: `ui/HistoryButtons`. |
| `ui/*` | The window, one file per part - see *The window* below. |

## The window (`Source/ui`)

| File | Part |
|---|---|
| `MainView` | Arranges the parts below, page tabs, LIVE, title. No parameter logic. |
| `PresetBar`, `QualityPopup` | Header: presets with menu and SAVE; popup of the QUALITY button. |
| `ReductionGraph`, `MotionPanel`, `ShaperPanel`, `AnalyzerView` | The pages CLEAN, MOTION, SHAPER, ANALYZER. |
| `EqStrip` | Row of the ANALYZER page: channel, phase and dynamics of the M/S EQ. Its bell controls are connected to mid or side. |
| `ResynthStrip`, `SidePanel` (with `DeClickPanel`), `MeterStrip` | Always visible: RESYNTH below, LISTEN / CLEAN / VOLUME on the right, meters. |
| `Controls` | Shared helpers: `attach` (one call = control + name + tooltip + parameter), `value` / `isOn` / `setValue` / `dragTo` (parameter access with host gestures), `setActive`, `setupSegment`, `drawPanel`, frequency axis. |
| `Theme` | Colours and how every control is drawn. Label font size is fixed here. |

- Each part reads the parameters it needs in its own timer; parts do not call each other (except `DeClickPanel::onFold`).
- **One parameter = one control.** `ClaritySnapshot --windowtest` fails if a parameter gets a second one.
- `neededByOldProject`: controls that 1.1 replaced (MOTION level, MID VOLUME, ADD 2ND / 3RD, curve *Linear*) are shown only while a project uses them. Their processing stays, so old projects sound the same.

| I want to ... | Go to |
|---|---|
| add a knob for an existing parameter | the panel's constructor (`attach`) and its `resized()` |
| add a parameter | `Parameters.h/.cpp`, then the matching `current*()` in `PluginProcessor.cpp` |
| change a factory preset | `Presets.cpp` |
| change colours or the look of all knobs | `ui/Theme.*` |
| add a source file | `PLUGIN_SOURCES` in `CMakeLists.txt` (plugin and tests share it) |
| change how strongly CLEAN reduces | `SpectralEngine::computeGains`: five named steps, each documented above its function |
| test something in the whole plugin | a new `{ }` block in `Tests/ProcessorTest.cpp`; for the window `Tests/WindowTest.cpp` |
| measure or compare versions | `ClaritySnapshot` (options at the top of `Tests/Snapshot.cpp`) |

## Design rules used throughout
1. **Constant latency.** Every optional path is replaced by a delay of identical length when inactive; FIR splitters keep running so switching never drops audio.
2. **Exact reconstruction.** Complementary FIR structures make band sums exact independent of IR state (even mid-crossfade).
3. **Neutral = transparent.** Default parameters are bit-exact or within 1e-5 of the delayed input (see `--proctest`).
4. **No DC filter on the dry signal** where avoidable: DC created by processing is removed from the difference signal.
5. **Real-time safety.** No locks and no heap memory in `processBlock` (checked by `--proctest`); IR redesign happens on the audio thread but is rate limited; GUI reads atomics / double buffers.

## Known limitations / ideas
- Latency ≈ 156 ms @ 48 kHz (1.5.0): CLEAN 47, Motion/Shaper band splitters 56, Stereo FIR 45, De-Click 8.
- Oversampling is one factor for all three shaper bands; a separate factor per band (spec: low band 1x-2x) needs band-latency alignment and is planned. `ClarityLatencyProbe` prints the breakdown. LIVE mode ≈ 15 ms.
- Enhancer's internal IIR filters only shape generated content; they are not linear phase.
- No AAX/AU/CLAP targets configured (JUCE supports them).
