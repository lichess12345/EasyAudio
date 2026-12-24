#pragma once
// IDs of all parameters. An ID is part of saved projects: never rename or reuse one, new ones are appended.
#include <juce_core/juce_core.h>

namespace ParamID
{
    inline constexpr const char* strength   = "strength";
    inline constexpr const char* detail     = "detail";
    inline constexpr const char* attack     = "attack";
    inline constexpr const char* release    = "release";
    inline constexpr const char* bright     = "bright";
    inline constexpr const char* harmonic   = "harmonic";
    inline constexpr const char* percussive = "percussive";
    inline constexpr const char* knee       = "knee";
    inline constexpr const char* transient  = "transient";
    inline constexpr const char* resDepth   = "resDepth";
    inline constexpr const char* resSel     = "resSelectivity";
    inline constexpr const char* resThr     = "resThreshold";
    inline constexpr const char* range      = "range";
    inline constexpr const char* mix        = "mix";
    inline constexpr const char* output     = "output";
    inline constexpr const char* input      = "input";
    inline constexpr const char* ioLink     = "ioLink";
    inline constexpr const char* delta      = "delta";
    inline constexpr const char* bypass     = "bypass";
    inline constexpr const char* sub        = "sub";
    inline constexpr const char* subNote    = "subNote";
    inline constexpr const char* lowHarm    = "lowHarm";
    inline constexpr const char* midHarm    = "midHarm";
    inline constexpr const char* highHarm   = "highHarm";
    inline constexpr const char* air        = "air";
    inline constexpr const char* cleanOn    = "cleanOn";
    inline constexpr const char* enhanceOn  = "enhanceOn";
    inline constexpr const char* motionOn   = "motionOn";
    inline constexpr const char* satOn      = "satOn";
    inline constexpr const char* resolution = "resolution";
    inline constexpr const char* osLive     = "osLive";
    inline constexpr const char* osRender   = "osRender";
    inline constexpr const char* xMode      = "xoverMode";
    inline constexpr const char* xMixHz     = "xoverMixHz";
    inline constexpr const char* xSlope     = "xoverSlope";
    inline constexpr const char* clipOn     = "clipOn";         // CEILING under VOLUME (1.0: output clipper of the SHAPER)
    inline constexpr const char* clipCeil   = "clipCeiling";
    inline constexpr const char* wet        = "wet";            // Lite 1.1: original / processed sound of the whole plugin
    inline constexpr const char* autoGain   = "autoGain";
    inline constexpr const char* monoAmt    = "monoBelow";
    inline constexpr const char* monoHz     = "monoFreq";
    inline constexpr const char* monoSlope  = "monoSlope";
    inline constexpr const char* width      = "widthAbove";
    inline constexpr const char* monoHzLive    = "monoHzLive";      // 1.0.4: LIVE has its own bass-mono filter values
    inline constexpr const char* monoSlopeLive = "monoSlopeLive";
    inline constexpr const char* monoAll    = "monoAll";
    inline constexpr const char* audition   = "bassAudition";
    inline constexpr const char* balance    = "balance";
    inline constexpr const char* midVol     = "midVolume";
    inline constexpr const char* sideVol    = "sideVolume";
    inline constexpr const char* stereoOn   = "stereoOn";
    inline constexpr const char* masking    = "cleanMasking";   // added in 1.2.0
    inline constexpr const char* liveMode   = "liveMode";       // added in 1.3.0
    // added in 1.4.0 (TRANSIENT tab); defaults keep existing projects bit-identical
    inline constexpr const char* declickOn   = "declickOn";
    inline constexpr const char* declickAmt  = "declickAmount";
    inline constexpr const char* declickSens = "declickSens";
    // added in EasyAudio 1.0.2: level-matched A/B (bypass follows the loudness of the processed output), default off
    inline constexpr const char* abMatch    = "abMatch";
    // added in EasyAudio 1.0.3: CLEAN hole fill (matched noise into strongly reduced bins), default 0 = bit-exact 1.0.2 sound
    inline constexpr const char* holeFill   = "cleanHoleFill";
    // added in Lite 1.1: harmonic EQ (enhMode 0 = classic exciter, 1 = harmonic EQ). States without enhMode load as classic.
    inline constexpr const char* enhMode    = "enhMode";
    inline constexpr const char* earModel   = "earModel";       // 0 = 1.0 (Bark / octaves), 1 = ERB
    inline constexpr const char* eqHarmLowHz  = "harmLowHz";
    inline constexpr const char* eqHarmMidHz  = "harmMidHz";
    inline constexpr const char* eqHarmHighHz = "harmHighHz";
    inline constexpr const char* eqHarmColor  = "harmColor";
    inline constexpr const char* airBand    = "airBandGain";
    inline constexpr const char* airBandHz  = "airBandFreq";
    // added in Lite 1.2: phase of the Mid/Side EQ. States without eqPhase load as linear, the only one before.
    inline constexpr const char* eqPhase    = "eqPhase";
    inline constexpr const char* eqSplitHz  = "eqSplitHz";
    // Mid/Side EQ: ch 0 = mid, 1 = side; what = HpOn, LowCut, BellOn, BellFreq, BellGain, BellQ, LpOn, HighCut,
    // Lite 1.2: BellDyn (off = classic), BellThr, BellAuto, BellAtt, BellRel
    inline juce::String eq (int ch, const char* what) { return juce::String (ch == 0 ? "eqMid" : "eqSide") + what; }
    inline constexpr const char* motionRate = "motionRate";
    inline juce::String xover (int i)  { return "xover" + juce::String (i + 1); }
    inline juce::String bMotion (int b) { return "b" + juce::String (b + 1) + "Motion"; }
    inline juce::String bSpread (int b) { return "b" + juce::String (b + 1) + "Spread"; }
    inline juce::String bLean (int b)   { return "b" + juce::String (b + 1) + "Lean"; }
    inline juce::String bOn (int b)     { return "b" + juce::String (b + 1) + "On"; }
    inline juce::String shX (int i)     { return "shXover" + juce::String (i + 1); }
    inline juce::String sp (int b, const char* what) { return "s" + juce::String (b + 1) + what; }   // shaper band param
    inline juce::String bLevel (int b)  { return "b" + juce::String (b + 1) + "Level"; }
    inline juce::String nodeFreq (int i) { return "node" + juce::String (i + 1) + "Freq"; }
    inline juce::String nodeAmt  (int i) { return "node" + juce::String (i + 1) + "Amt"; }
}
