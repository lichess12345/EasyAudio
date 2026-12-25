// Names, ranges and defaults of all parameters.
#include "PluginProcessor.h"

using APVTS = juce::AudioProcessorValueTreeState;

static constexpr std::array<float, 4> defaultNodeHz  { 100.0f, 400.0f, 3000.0f, 9000.0f };
static constexpr std::array<float, 4> defaultNodeAmt { -0.8f, -0.3f, 0.2f, 0.5f };

namespace
{
using juce::String;

// How a value is shown and how typed text is read back. "from" must understand everything "to" writes, and a plain number.
struct Text
{
    std::function<String (float, int)> to;
    std::function<float (const String&)> from;
};

bool hasNumber (const String& t) { return t.containsAnyOf ("0123456789"); }
float number (const String& t)   { return t.replaceCharacter (',', '.').substring (std::max (0, t.indexOfAnyOf ("+-.,0123456789"))).getFloatValue(); }
float percent (const String& t)  { return number (t) * 0.01f; }
float hertz (const String& t)    { return number (t) * (t.containsIgnoreCase ("k") ? 1000.0f : 1.0f); }
float ratio (const String& t)    { return number (t.fromLastOccurrenceOf (":", false, false)); }
float distance (const String& t) { return std::abs (number (t)); }
int   wholePercent (float v)     { return juce::roundToInt (v * 100.0f); }
String decimals (float v, int places)   // never "-0.0"
{
    return String (std::abs (v) < 0.5f * std::pow (10.0f, (float) -places) ? 0.0f : v, places);
}

// On / off, reported to the host as exactly 1 or 0. JUCE's own class keeps what the host sent, for example 0.2 for "off",
// and that is not the same value any more after a project was loaded.
struct Switch : juce::AudioParameterBool
{
    using juce::AudioParameterBool::AudioParameterBool;
    float getValue() const override { return get() ? 1.0f : 0.0f; }
};

// -1..1 with a word for each side, "L 30" / "R 30" or "Side 40 %" / "Mid only". A plain number works too: -30.
float sided (const String& text, const char* middle, const char* positive, const char* negative)
{
    const auto t = text.trim();
    if (t.isEmpty() || t.equalsIgnoreCase (middle)) return 0.0f;
    const bool neg = t.startsWithIgnoreCase (negative), pos = t.startsWithIgnoreCase (positive);
    if (! neg && ! pos) return percent (t);
    return (neg ? -1.0f : 1.0f) * (hasNumber (t) ? std::abs (percent (t)) : 1.0f);
}
}

APVTS::ParameterLayout ClarityAudioProcessor::createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;
    const Text pct { [] (float v, int) { return String (wholePercent (v)) + " %"; }, percent };
    const Text ms  { [] (float v, int) { return String (juce::roundToInt (v)) + " ms"; }, number };
    const Text db  { [] (float v, int) { return decimals (v, 1) + " dB"; }, number };
    const Text two { [] (float v, int) { return String (v, 2); }, number };
    const Text hz  { [] (float v, int) { return v >= 999.5f ? String (v / 1000.0f, 2) + " kHz" : String (juce::roundToInt (v)) + " Hz"; }, hertz };
    const Text side { [] (float v, int) { const int i = wholePercent (v); return i == 0 ? String ("C") : (i < 0 ? "L " : "R ") + String (std::abs (i)); },
                      [] (const String& t) { return sided (t, "C", "R", "L"); } };
    const Text oneTo { [] (float v, int) { return "1:" + (v < 9.95f ? String (v, 1) : String (juce::roundToInt (v))); }, ratio };

    auto add = [&] (const String& id, const String& name, NormalisableRange<float> r, float def,
                    const Text& text)
    {
        r.interval = 0.0f;   // every control moves freely; only the text is rounded
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
                     AudioParameterFloatAttributes().withStringFromValueFunction (text.to).withValueFromStringFunction (text.from)));
    };

    auto addSwitch = [&] (const String& id, const String& name, bool def)
    {
        p.push_back (std::make_unique<Switch> (ParameterID { id, 1 }, name, def));
    };
    auto addChoice = [&] (const String& id, const String& name, const StringArray& choices, int def)
    {
        p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, choices, def));
    };

    // The order is part of the format: some hosts address parameters by number. Append new ones at the end.

    // CLEAN
    add (ParamID::strength,   "Strength",   { 0.0f, 2.0f, 0.01f }, 1.0f, pct);
    add (ParamID::detail,     "Detail",     { 0.0f, 1.0f, 0.01f }, 0.3f, pct);
    add (ParamID::attack,     "Attack",     { 1.0f, 100.0f, 0.1f, 0.5f }, 5.0f, ms);
    add (ParamID::release,    "Release",    { 10.0f, 500.0f, 1.0f, 0.5f }, 150.0f, ms);
    add (ParamID::bright,     "Bright",     { -6.0f, 6.0f, 0.1f }, 0.0f, db);
    add (ParamID::harmonic,   "Harmonic",   { 1.0f, 5.0f, 0.01f }, 2.0f, two);
    add (ParamID::percussive, "Percussive", { 1.0f, 5.0f, 0.01f }, 2.0f, two);
    add (ParamID::knee,       "Knee",       { 0.0f, 12.0f, 0.1f }, 3.0f, db);
    add (ParamID::transient,  "Keep Punch", { 0.0f, 1.0f, 0.01f }, 0.75f, two);
    add (ParamID::resDepth,   "Res Depth",  { 0.0f, 1.0f, 0.01f }, 0.5f, two);
    add (ParamID::resSel,     "Selectivity",{ 0.0f, 1.0f, 0.01f }, 0.5f, two);
    add (ParamID::resThr,     "Res Threshold", { 0.0f, 12.0f, 0.1f }, 3.0f, db);
    add (ParamID::range,      "Range",      { 3.0f, 24.0f, 0.1f }, 12.0f, db);
    add (ParamID::mix,        "Mix",        { 0.0f, 1.0f, 0.01f }, 1.0f, pct);
    add (ParamID::output,     "Output",     { -24.0f, 24.0f, 0.1f }, 0.0f, db);
    add (ParamID::input,      "Input",      { -24.0f, 24.0f, 0.1f }, 0.0f, db);
    add (ParamID::wet,        "Wet",        { 0.0f, 1.0f, 0.01f }, 1.0f, pct);
    addSwitch (ParamID::ioLink, "Volume Link", true);
    addSwitch (ParamID::autoGain, "Auto Gain (Out = In)", true);

    // RESYNTH
    add (ParamID::sub,      "Sub",        { 0.0f, 1.0f, 0.01f }, 0.0f, pct);
    // sub upper limit as a musical note (E1 .. C3), so it can follow the key of the song
    {
        StringArray notes;
        static const char* nn[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        for (int m = 28; m <= 48; ++m)   // MIDI 28 = E1 .. 48 = C3
            notes.add (String (nn[m % 12]) + String (m / 12 - 1) + "  " + String (440.0 * std::pow (2.0, (m - 69) / 12.0), 1) + " Hz");
        addChoice (ParamID::subNote, "Sub Note", notes, 12);   // E2 82.4 Hz
    }
    add (ParamID::lowHarm,  "Low Harmonics",  { 0.0f, 1.0f, 0.01f }, 0.0f, pct);
    add (ParamID::midHarm,  "Mid Harmonics",  { 0.0f, 1.0f, 0.01f }, 0.0f, pct);
    add (ParamID::highHarm, "High Harmonics", { 0.0f, 1.0f, 0.01f }, 0.0f, pct);
    add (ParamID::air,      "Air",        { 0.0f, 1.0f, 0.01f }, 0.0f, pct);
    add (ParamID::airBand,  "Air Band",   { 0.0f, 15.0f, 0.1f }, 0.0f, db);
    addChoice (ParamID::airBandHz, "Air Band Freq", StringArray { "2.5 kHz", "5 kHz", "10 kHz", "15 kHz", "20 kHz", "40 kHz" }, 2);   // 10 kHz: clearly audible
    // stereo (analyzer tab): bass mono below / width above
    add (ParamID::monoAmt, "Mono Below", { 0.0f, 1.0f, 0.01f }, 0.0f, pct);
    add (ParamID::monoHz,  "Mono Freq",  { 20.0f, 300.0f, 1.0f, 0.5f }, 120.0f, hz);
    addChoice (ParamID::monoSlope, "Mono Slope", StringArray { "12 dB/oct", "24 dB/oct", "48 dB/oct" }, 1);
    add (ParamID::width,   "Width", { 0.0f, 4.0f, 0.01f, 0.5f }, 1.0f, pct);
    addSwitch (ParamID::monoAll, "Mono", false);
    addSwitch (ParamID::audition, "Bass Audition", false);
    add (ParamID::balance, "Balance", { -1.0f, 1.0f, 0.01f }, 0.0f, side);
    addSwitch (ParamID::stereoOn, "Stereo / MS-EQ On", true);
    add (ParamID::midVol,  "Mid Volume",  { -24.0f, 12.0f, 0.1f }, 0.0f, db);
    add (ParamID::sideVol, "Side Volume", { -24.0f, 12.0f, 0.1f }, 0.0f, db);
    for (int c = 0; c < 2; ++c)
    {
        const String cn = c == 0 ? "Mid EQ " : "Side EQ ";
        addSwitch (ParamID::eq (c, "HpOn"), cn + "High Pass On", false);
        addSwitch (ParamID::eq (c, "BellOn"), cn + "Bell On", false);
        addSwitch (ParamID::eq (c, "LpOn"), cn + "Low Pass On", false);
        add (ParamID::eq (c, "LowCut"),   cn + "High Pass", { 20.0f, 1000.0f, 1.0f, 0.3f }, 80.0f, hz);
        add (ParamID::eq (c, "BellFreq"), cn + "Bell Freq", { 30.0f, 18000.0f, 1.0f, 0.3f }, 1000.0f, hz);
        add (ParamID::eq (c, "BellGain"), cn + "Bell Gain", { -18.0f, 18.0f, 0.1f }, 0.0f, db);
        add (ParamID::eq (c, "BellQ"),    cn + "Bell Q",    { 0.2f, 6.0f, 0.01f, 0.5f }, 0.7f, two);
        add (ParamID::eq (c, "HighCut"),  cn + "Low Pass",  { 1000.0f, 22000.0f, 1.0f, 0.4f }, 12000.0f, hz);
    }

    addChoice (ParamID::resolution, "Resolution", StringArray { "Standard", "Multi" }, 0);

    addChoice (ParamID::osLive, "Oversampling Live", StringArray { "Off", "Mid", "HQ" }, 1);
    addChoice (ParamID::osRender, "Oversampling Render", StringArray { "Off", "Mid", "HQ" }, 2);

    // global band-filter character (Motion + Shaper)
    addChoice (ParamID::xMode, "Band Filter", StringArray { "Min Phase", "Analog", "Mixed", "Linear Phase", "Low Pre-Ring" }, 2);   // 1.0.1: Low Pre-Ring appended (old indices unchanged)
    add (ParamID::xMixHz, "Mixed Split", { 60.0f, 400.0f, 1.0f, 0.5f }, 250.0f, hz);   // 1.0.0: 140 -> 250 Hz so the default 150 Hz crossover is min phase
    addChoice (ParamID::xSlope, "Linear Slope", StringArray { "12 dB/oct", "24 dB/oct", "48 dB/oct" }, 1);
    add (ParamID::motionRate, "Motion Rate", { 0.05f, 3.0f, 0.01f, 0.5f }, 0.4f,
         { [] (float v, int) { return String (v, 2) + " Hz"; }, number });
    const float xdef[3] = { 150.0f, 1200.0f, 6000.0f };
    for (int i = 0; i < 3; ++i)
        add (ParamID::xover (i), "Crossover " + String (i + 1), { 40.0f, 16000.0f, 1.0f, 0.3f }, xdef[i], hz);
    const char* bandName[4] = { "Low", "Low-Mid", "High-Mid", "High" };
    for (int b = 0; b < 4; ++b)
    {
        const String bn = bandName[b];
        add (ParamID::bMotion (b), bn + " Motion", { 0.0f, 1.0f, 0.01f }, 0.0f, pct);
        add (ParamID::bSpread (b), bn + " Spread", { 0.0f, 1.0f, 0.01f }, 0.0f, pct);
        add (ParamID::bLean (b),   bn + " Lean",   { -1.0f, 1.0f, 0.01f }, 0.0f, side);
        add (ParamID::bLevel (b),  bn + " Level",  { -12.0f, 12.0f, 0.1f }, 0.0f, db);
        addSwitch (ParamID::bOn (b), bn + " Motion On", true);
    }

    // Shaper: 3 bands
    add (ParamID::shX (0), "Shaper Crossover 1", { 40.0f, 16000.0f, 1.0f, 0.3f }, 150.0f, hz);
    add (ParamID::shX (1), "Shaper Crossover 2", { 40.0f, 16000.0f, 1.0f, 0.3f }, 2500.0f, hz);
    const char* sName[3] = { "Shaper Low", "Shaper Mid", "Shaper High" };
    for (int b = 0; b < 3; ++b)
    {
        const String bn = sName[b];
        addSwitch (ParamID::sp (b, "On"), bn + " On", false);
        addChoice (ParamID::sp (b, "Curve"), bn + " Curve", StringArray { "Linear", "Soft Clip", "Hard Clip", "Tanh", "Sine Fold", "Tri Fold", "Tape" }, 1);
        add (ParamID::sp (b, "Drive"), bn + " Drive", { 0.0f, 24.0f, 0.1f }, 0.0f, db);
        add (ParamID::sp (b, "Ceil"),  bn + " Ceiling", { -24.0f, 0.0f, 0.1f }, 0.0f, db);
        add (ParamID::sp (b, "AsymAmt"), bn + " Even Amount", { 0.0f, 1.0f, 0.01f }, 0.3f, pct);
        add (ParamID::sp (b, "H2"),  bn + " 2nd Harmonic", { 0.0f, 1.0f, 0.01f }, 0.0f, pct);
        add (ParamID::sp (b, "H3"),  bn + " 3rd Harmonic", { 0.0f, 1.0f, 0.01f }, 0.0f, pct);
        add (ParamID::sp (b, "Mix"), bn + " Mix", { 0.0f, 1.0f, 0.01f }, 1.0f, pct);
        add (ParamID::sp (b, "Out"), bn + " Output", { -12.0f, 12.0f, 0.1f }, 0.0f, db);
    }
    addSwitch (ParamID::clipOn, "Ceiling On", false);
    add (ParamID::clipCeil, "Ceiling", { -12.0f, 0.0f, 0.1f }, -0.3f, db);

    for (int i = 0; i < 4; ++i)
    {
        add (ParamID::nodeFreq (i), "Node " + String (i + 1) + " Freq", { 20.0f, 20000.0f, 1.0f, 0.25f }, defaultNodeHz[(size_t) i], hz);
        add (ParamID::nodeAmt (i),  "Node " + String (i + 1) + " Amount", { -1.0f, 1.0f, 0.01f }, defaultNodeAmt[(size_t) i], pct);
    }

    addSwitch (ParamID::delta, "Delta", false);
    addSwitch (ParamID::bypass, "Bypass", false);
    addSwitch (ParamID::cleanOn, "Clean On", true);
    addSwitch (ParamID::enhanceOn, "Resynthesis On", true);
    addSwitch (ParamID::motionOn, "Motion On", true);
    addSwitch (ParamID::satOn, "Shaper On", true);
    // appended (1.2.0): default 0 keeps every existing project and preset bit-identical
    add (ParamID::masking, "Masking", { 0.0f, 1.0f, 0.01f }, 0.0f, pct);
    // appended (1.3.0)
    addSwitch (ParamID::liveMode, "Live (Low Latency)", false);
    // appended (1.4.0): TRANSIENT tab, off by default
    const Text signedPct { [] (float v, int) { return (wholePercent (v) > 0 ? "+" : "") + String (wholePercent (v)) + " %"; }, percent };
    addSwitch (ParamID::declickOn, "De-Click On", false);
    add (ParamID::declickAmt,  "De-Click Amount",      { 0.0f, 1.0f, 0.01f }, 0.7f, pct);
    add (ParamID::declickSens, "De-Click Sensitivity", { 0.0f, 1.0f, 0.01f }, 0.5f, pct);
    // appended (1.5): SHAPER hub / MATRIX view, per band. Defaults are neutral (= 1.4 sound).
    for (int b = 0; b < 3; ++b)
    {
        const String bn = sName[b];
        addSwitch (ParamID::sp (b, "DynOn"), bn + " Dynamics On", false);
        addChoice (ParamID::sp (b, "DynDir"), bn + " Dynamics Direction", StringArray { "Downward", "Upward", "Dual", "Expand" }, 0);
        addChoice (ParamID::sp (b, "DynSpeed"), bn + " Dynamics Speed", StringArray { "Slow", "Medium", "Fast" }, 1);
        add (ParamID::sp (b, "DynThr"),   bn + " Threshold", { -60.0f, 0.0f, 0.1f }, -18.0f, db);
        add (ParamID::sp (b, "DynRatio"), bn + " Ratio", { 1.0f, 20.0f, 0.01f, 0.4f }, 2.0f, oneTo);
        add (ParamID::sp (b, "DynAtt"),   bn + " Attack", { 0.1f, 100.0f, 0.01f, 0.35f }, 10.0f,
             { [] (float v, int) { return (v < 9.95f ? String (v, 1) : String (juce::roundToInt (v))) + " ms"; }, number });
        add (ParamID::sp (b, "DynRel"),   bn + " Release", { 5.0f, 1000.0f, 0.1f, 0.35f }, 120.0f, ms);
        addChoice (ParamID::sp (b, "Harm"), bn + " Harmonics", StringArray { "Odd", "Even", "Both" }, 0);
        add (ParamID::sp (b, "TrAtk"), bn + " Punch",  { -1.0f, 1.0f, 0.01f }, 0.0f, signedPct);
        add (ParamID::sp (b, "TrSus"), bn + " Tail", { -1.0f, 1.0f, 0.01f }, 0.0f, signedPct);
        // 1.5.5: plain-language value texts (was "L/R", "100 % M", "Full", "40 % T")
        auto focusText = [] (const char* both, const char* pos, const char* neg) -> Text
        {
            return { [=] (float v, int) -> String
            {
                const int i = juce::roundToInt (std::abs (v) * 100.0f);
                if (i == 0)   return both;
                if (i == 100) return String (v > 0 ? pos : neg) + " only";
                return String (v > 0 ? pos : neg) + " " + String (i) + " %";
            },
            [=] (const String& t) { return sided (t, both, pos, neg); } };
        };
        add (ParamID::sp (b, "MS"), bn + " Stereo Focus", { -1.0f, 1.0f, 0.01f }, 0.0f, focusText ("Mid+Side", "Mid", "Side"));
        add (ParamID::sp (b, "TS"), bn + " Hits/Tails Focus", { -1.0f, 1.0f, 0.01f }, 0.0f, focusText ("Hits+Tails", "Hits", "Tails"));
    }
    // appended (1.5.1): auto attack / auto release of the band dynamics (on by default)
    for (int b = 0; b < 3; ++b)
    {
        const String bn = sName[b];
        addSwitch (ParamID::sp (b, "DynAutoAtt"), bn + " Auto Attack", true);
        addSwitch (ParamID::sp (b, "DynAutoRel"), bn + " Auto Release", true);
        add (ParamID::sp (b, "DynUpRatio"), bn + " Upward Ratio (Dual)", { 1.0f, 20.0f, 0.01f, 0.4f }, 2.0f, oneTo);
    }
    // appended (1.5.2): upward floor - below it the upward lift fades out (no noise / silence pumped up)
    for (int b = 0; b < 3; ++b)
        add (ParamID::sp (b, "DynFloor"), String (sName[b]) + " Upward Floor", { -90.0f, -20.0f, 0.1f }, -60.0f,
             { [] (float v, int) { return String (juce::roundToInt (v)) + " dB"; }, number });
    // appended (EasyAudio 1.0.2): level-matched A/B. Off by default: bypass stays bit-exact.
    addSwitch (ParamID::abMatch, "A/B Match", false);
    // appended (EasyAudio 1.0.3): CLEAN hole fill, default 0 keeps every existing project and preset bit-identical
    add (ParamID::holeFill, "Hole Fill", { 0.0f, 1.0f, 0.01f }, 0.0f, pct);
    // appended (EasyAudio 1.0.4): LIVE has its own bass-mono filter: its minimum-phase side filter turns the phase of panned sources, a lower
    // corner and a gentler slope keep that small (the linear-phase normal mode has no such limit)
    add (ParamID::monoHzLive, "Mono Freq (LIVE)", { 20.0f, 300.0f, 1.0f, 0.5f }, 60.0f, hz);
    addChoice (ParamID::monoSlopeLive, "Mono Slope (LIVE)", StringArray { "12 dB/oct", "24 dB/oct", "48 dB/oct" }, 0);
    // appended (Lite 1.1): harmonic EQ. The amounts are Low / Mid / High Harm in both modes. New instances start with the harmonic
    // EQ; states saved before 1.1 have no enhMode and are loaded as "Classic" (upgradeState).
    addChoice (ParamID::enhMode, "Harmonics Mode", StringArray { "Classic", "Harmonic EQ" }, 1);
    add (ParamID::eqHarmLowHz,  "Harm EQ Low Freq",  { 60.0f, 500.0f, 1.0f, 0.5f }, 200.0f, hz);
    add (ParamID::eqHarmMidHz,  "Harm EQ Mid Freq",  { 300.0f, 6000.0f, 1.0f, 0.4f }, 900.0f, hz);
    add (ParamID::eqHarmHighHz, "Harm EQ High Freq", { 2000.0f, 14000.0f, 1.0f, 0.5f }, 4000.0f, hz);
    add (ParamID::eqHarmColor,  "Harm EQ Color", { 0.0f, 1.0f, 0.01f }, 0.35f, pct);
    // hearing model of CLEAN (masking, resonance search, hole fill). No control in the window; older states load as "Bark" (upgradeState).
    addChoice (ParamID::earModel, "Hearing Model", StringArray { "Bark (1.0)", "ERB" }, 1);
    // appended (Lite 1.1): dynamics range and the shape of PUNCH. Defaults = the 1.0 sound.
    for (int b = 0; b < 3; ++b)
    {
        const String bn = sName[b];
        add (ParamID::sp (b, "DynRange"), bn + " Range", { 1.0f, 24.0f, 0.1f }, 24.0f,
             { [] (float v, int) { return v >= 23.95f ? String ("Full") : String (v, 1) + " dB"; },
               [] (const String& t) { return hasNumber (t) ? number (t) : 24.0f; } });
        add (ParamID::sp (b, "TrFocus"), bn + " Punch Focus", { 0.0f, 1.0f, 0.01f }, 0.0f, pct);
        add (ParamID::sp (b, "TrLen"),   bn + " Punch Length", { 3.0f, 100.0f, 0.1f, 0.4f }, 15.0f, ms);
        add (ParamID::sp (b, "TrSoft"),  bn + " Punch Soft", { 0.0f, 1.0f, 0.01f }, 0.0f, pct);
    }
    // appended (Lite 1.1): UP FLOOR follows THRESH at a distance. States without it keep their fixed UP FLOOR (upgradeState).
    for (int b = 0; b < 3; ++b)
    {
        const String bn = sName[b];
        addSwitch (ParamID::sp (b, "DynFloorLink"), bn + " Upward Floor Follows Threshold", true);
        add (ParamID::sp (b, "DynFloorGap"), bn + " Upward Floor Distance", { 0.0f, 40.0f, 0.1f }, 12.0f,
             { [] (float v, int) { return "T -" + String (juce::roundToInt (v)) + " dB"; }, distance });
    }
    // appended (Lite 1.2): Mid/Side EQ with a choice of phase and a dynamic bell. States without eqPhase stay linear (upgradeState).
    addChoice (ParamID::eqPhase, "EQ Phase", StringArray { "Linear Phase", "Min Phase", "Analog", "Mixed" }, 3);
    add (ParamID::eqSplitHz, "EQ Mixed Split", { 60.0f, 400.0f, 1.0f, 0.5f }, 160.0f, hz);
    for (int c = 0; c < 2; ++c)
    {
        const String cn = c == 0 ? "Mid EQ " : "Side EQ ";
        addSwitch (ParamID::eq (c, "BellDyn"), cn + "Bell Dynamic", false);
        add (ParamID::eq (c, "BellThr"), cn + "Bell Threshold", { -80.0f, 0.0f, 0.1f }, -30.0f, db);
        addSwitch (ParamID::eq (c, "BellAuto"), cn + "Bell Auto Times", true);
        add (ParamID::eq (c, "BellAtt"), cn + "Bell Attack", { 0.1f, 100.0f, 0.01f, 0.35f }, 10.0f,
             { [] (float v, int) { return (v < 9.95f ? String (v, 1) : String (juce::roundToInt (v))) + " ms"; }, number });
        add (ParamID::eq (c, "BellRel"), cn + "Bell Release", { 5.0f, 1000.0f, 0.1f, 0.35f }, 120.0f, ms);
    }
    return { p.begin(), p.end() };
}
