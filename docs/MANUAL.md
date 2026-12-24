---
title: "EasyAudio Lite User Manual"
subtitle: "Restoration and mastering plugin for AI-generated and codec-damaged audio"
version: "1.2.0"
---

# 1. Overview

**EasyAudio Lite** is **EasyAudio** with a simpler window: the same sound engine, but fewer controls on screen. What is
switched off folds away, nothing appears twice, and the band compressor needs one choice (SLOW / MEDIUM / FAST) instead
of six models. It is offered next to EasyAudio; both can be installed and used at the same time.

It is a free, open-source (AGPL-3.0) audio plugin for **VST3 and CLAP** on Windows, macOS and Linux, plus a
standalone app. It is made for music that came out of AI generators (Suno, Udio, ...) or through lossy codecs (MP3,
low-bitrate streams), and it does four jobs:

1. **Clean** - remove the "watery" shimmer, codec birdies, harsh resonances and metallic clicks.
2. **Restore** - rebuild what got lost: sub bass, harmonics, the top octave ("air").
3. **Shape** - per-band dynamics, transient shaping, saturation and clipping in three bands.
4. **Finish** - stereo tools, a Mid/Side EQ (classic or dynamic), loudness and AI-artefact metering.

Every block can be switched off; a block that is off costs no CPU and leaves the signal untouched.

![The CLEAN tab with the reduction curve, the RESYNTH strip (bottom) and the right panel](img/clean.png)

## 1.1 New in version 1.2

- **Dynamic Mid/Side EQ** with THRESH, ATTACK and RELEASE, and a choice of phase for the EQ (section 10.2).
- **Correlation per frequency** below the spectrum: see what cancels in mono (section 10).
- **Undo and redo** in the header (section 5).
- Projects saved with an older version keep the linear-phase EQ and sound the same as before.

## 1.2 New in version 1.1

- **RESYNTH** is one harmonic EQ: Low, Mid and High add harmonics instead of level (section 7.1).
- **CLEAN**: **Keep Punch** lets the attack of drums through (section 6.2), **Mix** next to Strength cleans in parallel, and the
  detection follows the filter widths of human hearing.
- **SHAPER**: **EXPAND** and **RANGE** in the dynamics, **FOCUS / LENGTH / SOFT** for the shape of the punch, **UP FLOOR** can follow
  the threshold, new saturation **Tape** (section 9).
- **Wet** for the whole plugin (section 5.2) and **CEILING**, a true-peak limit at the very end (section 5.3).
- Controls move without steps (section 5.4), and typed values are read correctly (section 5).
- Every control exists once. Projects saved with 1.0 keep their sound until you click to update (section 7.2).

The complete list is in `CHANGELOG.md` in the download.

# 2. Installation

Download the zip for your system from the GitHub **Releases** page
(`https://github.com/lichess12345/EasyAudio/releases`, look for **EasyAudio Lite**). Each zip contains `VST3/`, `CLAP/`, `Standalone/` and this
manual.

| System | VST3 folder | CLAP folder |
|---|---|---|
| Windows | `C:\Program Files\Common Files\VST3` | `C:\Program Files\Common Files\CLAP` |
| macOS | `~/Library/Audio/Plug-Ins/VST3` | `~/Library/Audio/Plug-Ins/CLAP` |
| Linux | `~/.vst3` | `~/.clap` |

- **macOS:** the builds are not notarised. After copying run `xattr -cr` on the `.vst3`, `.clap` and `.app`.
- **Next to EasyAudio:** Lite is a plugin of its own (own IDs, own preset folder). Projects made with EasyAudio keep
  using EasyAudio; they do not switch to Lite.
- **VST3 or CLAP?** Both sound identical (verified with a null/curve test). Use CLAP in hosts with native CLAP
  support (e.g. Bitwig, REAPER); a project that already uses the VST3 will not switch by itself.
- Rescan plugins in your DAW after installing.

# 3. Quick start

1. Insert EasyAudio Lite on the master bus or on a stem. The **Default** preset cleans gently (CLEAN on, Strength 100 %).
2. Press **Delta** (right panel) to hear *only what is removed*. You should hear hiss, shimmer and ringing - not the
   music. If you hear vocals or instruments, lower **Strength** or raise **Mask Knee**.
3. Release Delta, then pick a preset with the `<` `>` buttons or the preset menu.

| You hear ... | Try |
|---|---|
| Watery, phasey vocals ("AI shimmer") | Preset **AI Vocal Shimmer**, then Delta to check |
| Whole Suno/Udio track sounds thin and dull | **Restore Lost (Suno Master)** |
| MP3 / stream artefacts, swirly highs | **Codec Fix (MP3)** |
| Metallic snaps on syllables | **AI Snap Fix (De-Click)**, or turn DE-CLICK on |
| Whistling resonances | **Resonance Tamer** |
| Static, lifeless stereo | **Analog Motion (Mix Bus)** or **Wide & Alive (Stems)** |
| Dull top end, cut off above 16 kHz | **Air Regen** 20-40 %, then **Air Band** at 10-20 kHz |
| Strong cleaning sounds hollow or "gurgly" | **Hole Fill** 20-40 % (CLEAN, ADVANCED) |
| Bass wobbles in stereo | ANALYZER tab: **Bass Mono** 100 % at 100-150 Hz, check with **Audition** |

# 4. Signal flow

```
Input -> Volume In -> CLEAN (spectral + Hole Fill) -> DE-CLICK -> RESYNTH -> MOTION -> SHAPER (3 bands)
      -> DC removal -> STEREO / M-S EQ -> Auto Gain -> Wet -> Volume Out -> CEILING (true-peak guard) -> Output
```

- Latency is **constant** in every setting (about 157 ms at 48 kHz); your DAW compensates it automatically.
- **LIVE** mode (header) drops it to about 16 ms for recording and playing live (see section 12).
- **Bypass** is latency-compensated and bit-exact. With **MATCH** on the bypassed signal gets one smooth gain
  so it is as loud as the processed output (level-matched A/B, see section 5.1); latency does not change.

# 5. The window

**Header:** version, preset name with `<` `>` and **SAVE**, **LIVE**, the four tabs, **undo / redo** and **QUALITY**.

- **Tabs:** click the *name* to open a page. Click the *dot* in front of it to switch that section on or off
  (filled = on). ANALYZER has no dot: it only measures; its stereo section has its own switch.
- **Undo / redo** (the two arrows): up to 100 steps. One drag of a control is one step, and so is loading a preset. Bypass,
  Delta, MATCH and automation from the DAW are not recorded. Loading a project starts a new list.
- **QUALITY** opens the settings you rarely change: **RESOLUTION** (Standard / Multi), **OS LIVE** and **OS RENDER**
  (oversampling Off / Mid / HQ) and the **BAND FILTER** of MOTION and SHAPER (section 12). Click outside to close it.

**Meters (centre):** input and output level, left and right.

**Right panel - always visible:**

| Section | Controls |
|---|---|
| LISTEN | **Bypass** (whole plugin), **Delta** (hear only what CLEAN removes). The two exclude each other. **MATCH**: level-matched A/B - Bypass plays the original at the loudness of the processed sound; the header shows the applied offset (e.g. *A/B +1.8 dB*). |
| CLEAN | **Strength** (how much CLEAN removes), **Detail** (sensitivity to fast fluctuations), **Attack / Release** (how fast the reduction reacts and recovers). |
| ADVANCED | Click to unfold; the closed line says how many settings differ from the default. **HPSS Harmonic / Percussive** (how strictly tones and hits are protected), **Mask Knee** (soft knee of the reduction onset), **Keep Punch** (protects the attack of drums, section 6.2), **Res Depth / Selectivity / Res Threshold** (resonance suppressor), **Range** (maximum reduction), **Bright** (gives back brightness that strong cleaning takes away: high shelf above 6 kHz, -6 to +6 dB), **Masking** (only remove what is audible), **Hole Fill**, **Clean Mix** (blends the uncleaned sound back in, only for CLEAN). |
| DE-CLICK | Switch; when on: **Amount**, **Sensitivity** and how many clicks were fixed. |
| VOLUME | **In / Out**. **Wet** (original / processed sound of the whole plugin, section 5.2). **CEILING** (highest level that leaves the plugin, section 5.3). **AUTO GAIN** takes out the level change made by the processing. **LINK** moves Out the opposite way when you turn In (and vice versa): drive the plugin harder without getting louder. Automation and presets are never changed by LINK. |

Hover over any control to see a tooltip that explains it.

**Typing a value:** double-click a number. The unit is optional and a comma works like a point: `5 %` or `5`, `2.5 kHz`,
`2.5k` or `2500`, `-6 dB`, `1:4` or `4` for a ratio, `L 30` or `-30` for the balance. The same works where the DAW lets you type
parameter values.

## 5.1 Level-matched A/B (MATCH)

Our ears judge "louder = better": if the processed sound is 2 dB louder than the original, a bypass comparison
says nothing about the sound itself. **MATCH** removes that difference.

- **How it works:** EasyAudio measures the loudness (ITU-R BS.1770 short-term, 3 s window) of the original
  (latency-aligned, before Volume In) all the time, and of the processed output while you listen to it. When you
  press **Bypass** with MATCH on, the original is played with the difference as a gain, so both sides of the
  comparison are equally loud. Everything that changes the level counts: CLEAN, RESYNTH, the SHAPER, Volume In / Out
  and Auto Gain.
- **The header** of the LISTEN section shows the gain that is applied right now, e.g. *A/B +1.8 dB* (the original
  is raised by 1.8 dB because the processed sound is 1.8 dB louder). It is only shown while Bypass and MATCH are on.
- **Measured while you listen:** the processed sound only exists while Bypass is off, so the offset is taken after
  about 3 s of listening to the processed sound and then **held** while Bypass is on. After a big change of the
  settings, listen to the processed sound for 3-4 s before pressing Bypass. Before the first measurement (for example
  right after loading a project in Bypass) the offset is 0 dB.
- **Limits:** the offset is kept within +-12 dB, near-silence (below -60 LUFS) is ignored, so pauses and fade-outs
  do not change it, and a change of the offset glides in over about 60 ms (no clicks when you switch MATCH).
- **Unchanged:** MATCH does nothing while Bypass is off, Delta works as before, the latency stays the same, and with
  MATCH off (default) Bypass is bit-exact as always. Presets do not change MATCH.

## 5.2 Wet: parallel processing

**Wet** blends the original with everything the plugin does. **100 %** = only the processed sound, **0 %** = the original.
The original has the level of **In** and is exactly in time.

- **50-70 %** brings back weight and depth when the result sounds washed out or too processed.
- **BAND FILTER: Linear Phase** (QUALITY) mixes cleanest: tones between 60 Hz and 9 kHz keep their level at 50 %. The other
  filter types turn the phase, so some frequencies can get weaker in the mix.
- Only CLEAN too strong? Use **Clean Mix** under ADVANCED, or lower Strength.

## 5.3 CEILING

Switch **CEILING** on and no peak leaves the plugin above the set level, whatever is switched on before it.

- It is a **true-peak** ceiling at the very end: it measures the peaks *between* the samples (4x interpolation as in ITU-R BS.1770)
  and turns the level down smoothly 1 ms ahead of each peak instead of cutting it. Measured with a 5 kHz tone pushed 6 dB
  over the ceiling: distortion and aliasing -56 dB (a hard cut: -24 dB), true peak -6.04 dBTP for a -6 dB ceiling.
- Below the ceiling nothing changes. The latency (about 1.2 ms) is constant, on or off.
- It replaces OUT CLIP of version 1.0. To clip on purpose, use *Soft Clip* or *Hard Clip* in the bands of the SHAPER.

## 5.4 Controls move smoothly

Every slider moves without steps, only the displayed number is rounded. Level, drive and threshold glide to a new value within
a few hundredths of a second, and AUTO GAIN follows much faster while you turn. Switches and menus fade instead of jumping; settings that
rebuild the filters (RESOLUTION, BAND FILTER, oversampling) play the original for a moment until the new filters are filled.

# 6. CLEAN tab

![CLEAN](img/clean.png)

CLEAN is a spectral cleaner. It splits the sound into **tonal** parts (steady over time), **percussive** parts
(short, broadband) and everything else. "Everything else" - shimmer, birdies, watery hash - is turned down.
A resonance suppressor additionally tames narrow peaks that ring for too long.

- **The curve** (WEIGHT) sets *where* in the spectrum CLEAN may work. Drag the four nodes; lower = less cleaning
  in that range. The green line shows the current reduction.
- **RESOLUTION** (QUALITY menu): *Standard* (one 2048-point analysis) or *Multi* (4096 below 2 kHz for precise bass, 1024 above
  for fast highs).
- **Masking** (right panel): with a psychoacoustic model only artefacts that are actually audible are removed.
- **Hearing model (1.1):** masking, the search for resonances and Hole Fill work with the filter widths of human hearing
  (**ERB scale**). Projects saved with 1.0 keep the old model (Bark bands), so they sound the same. The switch is the
  parameter *Hearing Model* in your DAW's parameter list; there is no control for it in the window.
- **Hole Fill** (right panel): puts a little soft noise back where CLEAN cuts deep - see section 6.1.
- **DE-CLICK** (right panel) removes the short metallic snaps AI codecs put on syllable onsets. Only the part
  above 2.5 kHz of the click is lowered; kicks and rimshots are recognised (they also have low frequencies) and
  left alone.

## 6.1 Hole Fill

Strong cleaning can leave **holes**: bins that are pulled far down while their neighbours stay, so the rest of the
sound gets a hollow, "watery" or gurgling quality (the classic *musical noise* of spectral cleaners). **Hole Fill**
(ADVANCED, below Masking) adds a little noise back into exactly those holes:

- The noise has the **tone of the music**: its spectrum follows the input, smoothed over one hearing filter (1 ERB) and about 80 ms,
  so it is steady and has no gurgle of its own.
- It goes **only where CLEAN reduces** - bins that are not touched get no fill - and it is **capped at -12 dB of the
  energy that was removed** there. It fills holes, it never rebuilds the artefact you just removed.
- It **stops with the removal**: when CLEAN stops cutting (or the music stops), the fill stops too.
- **Stereo stays stereo:** a mono signal gets a mono fill, a side-only signal a side-only fill.
- **Delta** includes it: Delta still plays exactly *input minus output*.
- **0 % = off** (default).
  No extra latency, in every setting.

**How to use it:** after setting Strength / Range high enough to remove the artefacts, raise Hole Fill to
**20-40 %** and listen to sustained notes and reverb tails - they should sound full again, without the shimmer
coming back. 100 % is the maximum the cap allows; with gentle cleaning Hole Fill has almost nothing to do.

## 6.2 Keep Punch: drums stay drums

Cleaning works on everything that stands out, and the attack of a kick or snare stands out a lot. **Keep Punch** listens
for sudden level rises between 40 Hz and 6 kHz. At such a hit it splits every frequency into what was already there and
what the hit adds: the new part passes for about 30 ms, the old part (whistles, resonances, shimmer) is still cleaned. Hi-hats do not
open it, because shimmer sits in the same range.

- **0.75** (default): most of the attack passes. **1.00**: the attack is almost untouched. **0**: off.
- Measured with drums over a bed with a 1.45 kHz whistle and shimmer (level of the drum attack that is lost, first 40 ms):

| Range | Keep Punch 0 | 0.75 (default) |
|---|---|---|
| 1-2 kHz | -1.4 dB | -0.1 dB |
| 2-6 kHz | -2.0 dB | -0.4 dB |
| 6-14 kHz | -5.3 dB | -0.8 dB |

- On two finished tracks, where the hit sits on top of dense music, the loss at 1-2 kHz went from 4.4 to 2.8 dB and from 1.3 to 0.7 dB.
  What remains is mostly the cleaning of the music underneath. LIVE mode protects a little less.
- 100-250 ms after a hit the whistle stays cleaned by 6.9 dB (the same as with Keep Punch 0), the shimmer range by 10.6 instead of 11.5 dB.

When the whole result sounds too thin, lower **Wet** (section 5.2); use Keep Punch when only the drums suffer.

# 7. RESYNTH (strip below every tab)

One row, one pattern: the **knob** sets *how much* is added, the **field below it** sets *where* (drag sideways or
double-click to type). The dot in the title switches the section on or off.

| Knob | Field below | What it does |
|---|---|---|
| **Sub** | highest note (E1-C3) | New bass note one octave below your bass. Set the field to the key of the song. |
| **Low** | up to this frequency | Weight and warmth from added harmonics; bass stays audible on small speakers. |
| **Mid** | around this frequency | Body and presence from added harmonics. |
| **High** | from this frequency up | Sparkle and definition from added harmonics. |
| **Color** | - | Which harmonics Low, Mid and High add. Left: only the 2nd (octave - warm, full). Right: more 3rd and 4th (brighter, more bite). |
| **Air Band** | start of the air range, shared | Turns up the top end that *is there*: broad, boost-only shelf, 0 to +15 dB. |
| **Air Regen** | start of the air range, shared | Creates the top end that *is missing*, for example cut off by a codec. |

Start around 20-40 %. For dull material start with Air Regen, then add Air Band. An air frequency of 40 kHz is very
subtle; 10-20 kHz is clearly audible.

## 7.1 How Low, Mid and High work

They are a simple three-band equalizer, but the boost is made of **added harmonics** instead of more level. The original
sound is not changed, something is added to it.

- The frequencies say **where the added harmonics land**, not where they come from.
- **Chords stay clean:** inside, the sound is split into 48 narrow bands as wide as the filters of human hearing (ERB scale), and
  each tone gets its own harmonics. An ordinary exciter also creates tones *between* the notes.
- **Quiet and loud get the same colour:** there is no drive and no threshold.
- No extra latency; works in LIVE too.

## 7.2 Projects saved with version 1.0

They open with the old sound and sound the same as before. The title line then shows **1.0 SOUND - CLICK TO UPDATE**: one
click uses the sound of this version (Low / Mid / High as described above and the ERB hearing model in CLEAN). Until then
Color and the fields below Low, Mid and High are grey.

A few controls of 1.0 did the same job twice and are gone: the band **Level** of MOTION (use OUTPUT in SHAPER), **MID
VOLUME** (use Out), **SIDE VOLUME** (use WIDTH), **ADD 2ND / ADD 3RD** (use Low / Mid / High) and the saturation curve *Linear* (use
OUTPUT). If a project uses one of them, it appears in its old place and works as before.

# 8. MOTION tab

![MOTION](img/motion.png)

Four bands; the dot in front of a name switches the band on or off. The three sliders at the top set where the bands are
split. Adds slow, random analog-style movement:

- **Motion** - amount of slow drift (phase and level), independent per channel - the mix "breathes".
- **Spread** - how differently left and right drift (width).
- **Lean** - shift the band to the left or right.
- **Rate** - speed of the movement. The crossover type is set once for MOTION and SHAPER under **QUALITY** (section 12).

# 9. SHAPER tab

One page, three bands: LOW, MID, HIGH. Click a band's range (e.g. *150 - 2500 Hz*) to move the splits.

![SHAPER with DYNAMICS and SATURATION open](img/shaper.png)

A block that is switched off is folded away and keeps its settings. Folding and unfolding never changes the sound.
From top to bottom:

**1. Where it acts - STEREO and HITS/TAILS.** These two sliders decide *where* the band's processing
(dynamics, PUNCH / TAIL, saturation) is applied. Only the *change* is steered; the unprocessed band itself
is never altered.

| Slider | Left | Centre | Right |
|---|---|---|---|
| STEREO | more on the sides ("Side only" = centre untouched) | Mid+Side (everywhere) | more on the centre ("Mid only" = sides untouched) |
| HITS/TAILS | only on the tails between hits (sustain, reverb, breaths) | Hits+Tails (always) | only on the hits (drum and syllable onsets) |

Example: saturate only the hits in the centre of the low band = LOW STEREO right, HITS/TAILS right.

**2. PUNCH and TAIL.** A transient shaper per band, independent of DYNAMICS.
**PUNCH** makes hits louder (+) or softer (-); **TAIL** makes what rings on after a hit louder / roomier (+) or
shorter and drier (-). Brings back drum and piano hits that AI generation smeared.
The **...** button in the PUNCH row opens the shape of the hit (lit when something differs from the default):
**FOCUS** - only clear hits are shaped, weaker ones are left alone. **LENGTH** (3-100 ms) - short: only the click, long:
the body too. **SOFT** - rounds the very first edge of a boosted hit.

**3. DYNAMICS.** A compressor and expander per band.

- **DOWN** - classic compression: loud parts above THRESH are turned down by RATIO. **UP** - quiet parts below THRESH
  are lifted (max +18 dB). **DUAL** - both at once; RATIO works downward, **UP RATIO** upward.
- **EXPAND** - the opposite of DOWN: what is above THRESH gets *louder*, by at most 12 dB. Gives flat, squashed
  material its life back. Start with RATIO 1.3-1.5 and THRESH a little below the hits. Watch the level: CEILING catches peaks.
- **RANGE** - the most the level may change, in every direction. *Full* = no limit (EXPAND: 12 dB).
- **SLOW / MEDIUM / FAST** - the character. Attack and release then follow the material by themselves:

| Speed | Good for | Attack (mid band) | Release (mid band) | Knee |
|---|---|---|---|---|
| SLOW | vocals, bass, pads, whole mixes (opto / tube manner) | 8-100 ms | 100-1200 ms | 15 dB |
| MEDIUM | all-round (VCA manner) | 2-40 ms | 50-500 ms | 8 dB |
| FAST | drums, peaks (FET / PWM manner) | 0.2-8 ms | 20-180 ms | 4 dB |

- How the times follow the material: spiky sounds get short times, dense sounds long ones (crest factor). After a
  short peak the level returns quickly, after a long loud part slowly. LOW uses longer times, HIGH shorter ones, so
  that the bass is not distorted. The speeds follow the *manner* of these compressor types; they do not model devices.
- Meter (right of the DYNAMICS switch): red = quieter, teal = louder.
- **UP FLOOR** (UP / DUAL): below this level nothing is lifted (fades out over 12 dB). Keeps silence, noise and
  reverb tails down. Its switch makes it **follow THRESH** at a distance you set (default 12 dB): move THRESH and the floor
  moves along, so quiet reverb is not pulled up. Switch it off to set a fixed level. Example: THRESH -18 dB, tone at -50 dB:
  not lifted with the floor 12 dB below THRESH, lifted by 17 dB with a fixed floor of -60 dB. Projects from before keep their fixed level.
- **EXPERT** - unfolds **ATTACK** and **RELEASE**. The closed line shows the times in use right now, e.g.
  *AUTO 12 ms / 180 ms*. Switch **AUTO** off to set a time by hand; it is then used as shown, without hidden scaling. With both set by
  hand no speed is lit (knee 6 dB). Click SLOW, MEDIUM or FAST to return to AUTO.

**4. SATURATION.** The menu chooses the **curve** - *Soft Clip* or *Hard Clip* make it a **3-band clipper**, *Tanh*,
*Sine Fold*, *Tri Fold* are colours, *Tape* is magnetic tape. **HARM** chooses the harmonics: **ODD** (bright, edgy),
**EVEN** (warm, round), **BOTH**. **DRIVE** sets how hard it is driven.
The **...** button opens the details: a picture of the curve, **CEILING** (clip level of this band), **MIX** (parallel)
and **EVEN AMT** (strength of the even harmonics). The button is lit
when one of them differs from the default.

***Tape*** works like tape: the result depends on the signal *and* on where it came from (magnetic hysteresis after Jiles and Atherton),
so it rounds peaks more softly than a clipper. Quiet sound passes unchanged. Every band has its own, for example only LOW for weight or
only HIGH to tame sharp cymbals. Start with DRIVE 6-12 dB. It models the magnetic saturation, not hiss, wow or the sound of a machine.

**5. OUTPUT** - band level after processing.

- All shaping runs oversampled with anti-derivative anti-aliasing, so even hard clipping stays clean.

# 10. ANALYZER tab

![ANALYZER](img/analyzer.png)

- **Spectrum:** Mid (teal) and Side (orange), In / Out / Hold. **BLOCK** (FFT size), **SMOOTH** (*Ear (ERB)* = as wide as the filters of human hearing, or a fixed part of an octave), **SLOPE**,
  **AVERAGE**, **CHANNEL**, **RANGE**. Hover shows frequency, note and level.
- **Correlation strip** (below the spectrum): how alike left and right are at each frequency of the output. Up and green
  (+1) = the same in both, safe in mono; around the middle = wide; down and red (-1) = cancels when played in mono.
  Hover for the number. If the bass turns red, use BASS MONO.
- **AI CHECK** (measurement only, since RESET): loudness (integrated I, short-term S, true peak TP) for input and
  output, plus traffic lights:

<div class="keep">

| Light | Measures | Meaning when red |
|---|---|---|
| Shimmer | share of energy at 6-14 kHz | typical AI shimmer / hiss |
| Fog | spectral flatness 400 Hz-2 kHz | muddy, "foggy" mids |
| Bass S/M | side vs. mid below 200 Hz | bass is too wide |
| S/M | overall side vs. mid | very wide or out-of-phase mix |

</div>

- **Stereo section** (switch **STEREO**): **MONO**, **BASS MONO** + **BASS MONO FREQ** + slope with **AUDITION**
  (hear only what is made mono), **WIDTH** 0-400 %, **BALANCE**. LIVE keeps its own values for
  BASS MONO FREQ and slope (section 12).
- **WIDTH** changes only the room, not the pan positions - see section 10.1.
- **EQ MID / EQ SIDE:** an EQ for mid or side - high pass, bell, low pass. Click a node on the
  spectrum to switch it on, drag to set it, mouse wheel on the bell = Q. Example: EQ SIDE, high pass at about 150 Hz keeps the
  bass centred. Phase and dynamics: section 10.2.

## 10.1 WIDTH: the room, not the stage

A normal width control turns the whole side signal up or down. That moves every panned instrument too: wider pushes
it outwards (a hard-panned one even appears in opposite phase on the other side), narrower pulls it to the centre.

WIDTH splits the side signal into *panned sources* and *room* (reverb, decorrelated layers - the "ambience") and
changes only the room. The stage stays where you mixed it, both above and below 100 %.

| Measured with test signals at 48 kHz | WIDTH 200 % | A normal M/S width at 200 % |
|---|---|---|
| Source panned half left, no room | does not move | side +6 dB, moves outwards |
| Fully diffuse signal | side about +4.5 dB | side +6 dB |
| Mono sum (L + R) | unchanged | unchanged |

Good to know:

- The split works per frequency. Where a panned source and reverb overlap it is an estimate, so a small movement
  can remain - far less than with a normal width control.
- A dry mix has little room to work with, so WIDTH changes little. At 0 % it removes only the room; for true mono
  use the **MONO** button.
- 100 % is neutral, and the split adds no latency.
- **LIVE** changes the whole side signal like a normal width control, because the analysis needs about 43 ms.
- Background: this WIDTH and the new LIVE bass-mono defaults are our conclusions from the Mid/Side discussion between
  **Dan Worrall** ([Mid Side is Awesome](https://www.youtube.com/watch?v=98Mwt3hupx0)) and **AP Mastering** ([Is Dan Worrall wrong about Mid Side?](https://www.youtube.com/watch?v=Qa8rBjNN_0E)), YouTube,
  December 2026: raising the side signal shifts pan positions, and a minimum-phase bass-mono filter turns the phase
  of the side signal. Neither of them is affiliated with or endorses EasyAudio.

## 10.2 The Mid/Side EQ: phase and dynamics

**Phase** (the box next to EQ SIDE, for mid and side together). The latency is the same for all, so you can compare them freely:

| Setting | What it does | Good for |
|---|---|---|
| Linear Phase | no phase shift; rings a little *before* a hit too | gentle bells in the mids and highs |
| Min Phase | rings only *after* a hit, like most digital EQs | kicks, bass, drums |
| Analog | Min Phase with softer cuts: 12 instead of 24 dB/oct | gentle high and low passes |
| Mixed (default) | bands below **SPLIT** (160 Hz) are Min Phase, bands above Linear Phase | almost everything |

Measured with a high pass at 80 Hz, energy that arrives more than 1 ms before the hit: Linear Phase -31 dB, all others below -110 dB.
LIVE always uses Min Phase.

**DYNAMIC** makes the bell of the chosen channel (EQ MID or EQ SIDE) follow the level. Off = classic: the bell always works.

- The bell listens only to its own frequency range. A loud sound somewhere else does not trigger it.
- **THRESH:** above this level the bell works in, 0.75 dB for each dB, until it has reached its gain. The gain you set
  with the node is the most it can do.
- **AUTO:** attack and release follow the music. Off: set **ATTACK** and **RELEASE** by hand. Except in LIVE, the bell looks 5 ms ahead,
  so it is there when a hit comes.
- On the spectrum the area shows the range of the bell, the line its gain at this moment. Hover over the node for the number.

| Example | Channel | Bell | THRESH |
|---|---|---|---|
| Boomy notes in the low mids | MID | 200-300 Hz, -4 dB, Q 1.5 | so that it moves only on the boomy notes |
| Harsh moments of a voice | MID | 3-4 kHz, -4 dB, Q 2 | so that quiet words stay untouched |
| Wider choruses | SIDE | 5-8 kHz, +2 dB, Q 0.7 | just above the level of the verse |

# 11. Presets

- `<` `>` step through presets; the name opens the preset menu.
- Factory presets: Default, AI Vocal Shimmer, Full Mix Gentle, Stem Cleanup, Codec Fix (MP3), Resonance Tamer,
  Restore Lost (Suno Master), Analog Motion (Mix Bus), Wide & Alive (Stems), AI Snap Fix (De-Click).
- **SAVE** stores your own preset as a `.clxpreset` file in `Documents/EasyAudio Lite Presets` - shared by every DAW
  and by VST3 and CLAP.
- A preset does not change Bypass, MATCH, LIVE or the section on/off switches.

# 12. Latency, LIVE and oversampling

- **Normal mode:** about 157 ms at 48 kHz, constant; best quality (linear-phase filters, long analysis).
- **LIVE:** about 16 ms; CLEAN uses a short analysis, filters become minimum phase. Use it while recording or
  playing, switch it off for mixing and rendering.
- **BASS MONO in LIVE:** LIVE has its own frequency and slope, by default **60 Hz** and **12 dB/oct**
  (normal mode: 120 Hz, 24 dB/oct); the two controls show the values of the active mode. The low-latency filter turns
  the phase of the side signal above the split, which shifts panned instruments. A low split and a gentle slope keep
  that small: at 200 Hz about 33 degrees instead of 106.
- **OS LIVE / OS RENDER:** oversampling for the saturation and resynthesis - **Off**, **Mid** (up to about 44 kHz
  bandwidth: 2x at 44.1/48 kHz, off from 88.2 kHz) and **HQ** (about 88 kHz: 4x at 48 kHz, 2x at 96 kHz).
  RENDER is used automatically when your DAW bounces offline.
- **BAND FILTER** (under QUALITY; MOTION and SHAPER crossovers): **Min Phase** (LR24), **Analog** (LR12), **Mixed** (minimum phase
  below MIXED SPLIT, linear phase above; default split 250 Hz, so the default 150 Hz crossover is minimum phase and
  the bass band does not pre-ring), **Linear Phase** (with LIN. SLOPE)
  and **Low Pre-Ring** (with LIN. SLOPE).
- **Low Pre-Ring** keeps the exact band shapes of Linear Phase but gives the low bands the causal phase of a
  minimum-phase crossover ("phase blend": the LR crossover phases are blended - full at the 150 Hz split, about half
  at 1.2 kHz, none at 6 kHz). Result for the default splits: the bass band no longer rings *before* a kick or bass
  note (energy arriving more than 1 ms early drops from -9 dB to below -140 dB, low-mid band from -17 dB to -67 dB),
  highs stay linear phase, the band sum is still flat and the latency does not change. The price is a few ms of
  group delay below about 150 Hz, which is inaudible there. Use it when Linear Phase makes kicks or basslines
  sound smeared or "pre-echoed".

# 13. Tips and troubleshooting

- **Too much removed?** Lower Strength, raise Mask Knee, turn Masking on, or lower the WEIGHT curve in that range.
- **Kick or snare lost its punch?** Raise **Keep Punch** (ADVANCED) or lower **Wet** to 50-70 %.
- **Reverb too loud or washed out?** SHAPER DYNAMICS on DUAL or UP lifts quiet sound: raise THRESH, let UP FLOOR follow it, or lower
  **Wet**. Also check that WIDTH is not above 100 %.
- **Cleaned sound hollow, watery or gurgling?** Raise **Hole Fill** (20-40 %) instead of lowering Strength.
- **Always check with Delta** - if you hear music in Delta, it is too much.
- **Louder is not better:** AUTO GAIN keeps the output at the input loudness, and **MATCH** (next to Bypass) makes
  Bypass as loud as the processed sound, so you compare honestly.
- **Plugin window too big/small:** drag the corner at the bottom right.
- **CPU:** switch off blocks you don't use; set OS LIVE to Off; use Resolution Standard.
- **macOS "damaged" message:** run `xattr -cr` on the plugin (section 2).
- **A changed parameter jumps back in the host's generic editor:** use the plugin window, or type the value
  (in Bitwig: double-click the value, type, Enter).

# 14. Credits and license

- Gain computer from **mmCompressor** (same author, AGPL-3.0). CLAP via **clap-juce-extensions** (MIT). FFT and vector
  math: **KFR** 7.3.0 (GPL 2 or later, used here under GPL 3).
- Ideas and algorithms are credited in the README and `docs/ARCHITECTURE.md` (HPSS, Johnston masking model,
  Giannoulis/Massberg/Reiss automatic attack and release, asymmetric STFT windows, ADAA).
- All product names mentioned in the documentation are trademarks of their owners; EasyAudio is not affiliated
  with them and contains none of their code.
- License: **AGPL-3.0**. Source code: `https://github.com/lichess12345/EasyAudio` (branch `lite`).

# Appendix A - All parameters

Generated from the plugin itself (`ClaritySnapshot --params`), so names, ranges and defaults are exact.

