// Reads the parameters, runs the processing stages in order and keeps the latency constant.
#include "PluginProcessor.h"
#include "PluginEditor.h"

using APVTS = juce::AudioProcessorValueTreeState;

ClarityAudioProcessor::ClarityAudioProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout()), pointers (apvts)
{
    // everything that can change the level in front of auto gain
    static const juce::StringArray other { ParamID::bypass, ParamID::delta, ParamID::abMatch, ParamID::ioLink, ParamID::output,
                                           ParamID::wet, ParamID::clipOn, ParamID::clipCeil, ParamID::liveMode, ParamID::audition };
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p); rp != nullptr && ! other.contains (rp->getParameterID()))
            levelControls.push_back (apvts.getRawParameterValue (rp->getParameterID()));
    startTimerHz (20);
}

bool ClarityAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

void ClarityAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    preparedChannels = std::max (1, getTotalNumOutputChannels());
    const int nch = preparedChannels;
    const bool live = apvts.getRawParameterValue (ParamID::liveMode)->load() > 0.5f;
    livePrepared.store (live);

    // LIVE: one short STFT (512 @ 48k), no Multi split. Standard: 2048 + Multi (4096 / 1024).
    engine.prepare (sampleRate, samplesPerBlock, nch, live ? -2 : 0);
    engineLow.prepare (sampleRate, samplesPerBlock, nch, +1);
    engineHigh.prepare (sampleRate, samplesPerBlock, nch, -1);

    // fixed 2 kHz split for Multi resolution: linear phase, 12 dB/oct shape, short (~5 ms) -> minimal pre-ringing
    split2k.prepare (sampleRate, nch, 1, sampleRate > 100000.0 ? 1024 : (sampleRate > 50000.0 ? 512 : 256), 64);
    clarity::BandSplitter::Config c2; c2.mode = clarity::XoverMode::Linear; c2.slope = 2; c2.hz[0] = 2000.0f;
    split2k.setConfig (c2);
    const int lat = live ? engine.getLatencySamples() : engineLow.getLatencySamples() + split2k.getLatency();
    padStd.prepare (nch, lat - engine.getLatencySamples());
    padHigh.prepare (nch, engineLow.getLatencySamples() - engineHigh.getLatencySamples());
    dryDelay.prepare (nch, lat);

    lowBuf.setSize (nch, samplesPerBlock); highBuf.setSize (nch, samplesPerBlock); dryBuf.setSize (nch, samplesPerBlock);

    chain.prepare (sampleRate, samplesPerBlock, nch, live);
    // long FIR for bass mono + M/S EQ (fine resolution down to ~40 Hz); LIVE: minimum phase, short partitions
    stereo.prepare (sampleRate, samplesPerBlock, 2 * clarity::CharacterChain::firLengthFor (sampleRate), live ? 64 : clarity::CharacterChain::firPartition, live);
    const int stereoLat = stereo.getLatency();
    cleanWasOn = false;   // engines start empty: warm up with dry, then fade in
    transStage.prepare (sampleRate, nch);
    const int transLat = transStage.getLatencySamples();
    inLoud.prepare (sampleRate, nch); outLoud.prepare (sampleRate, nch);
    abDryLoud.prepare (sampleRate, nch, true); abWetLoud.prepare (sampleRate, nch, true);
    abWetRun = 0;   // abOffset / abGain are kept (LIVE re-prepare): the offset is still valid
    tpGuard.prepare (sampleRate, nch);   // 1.5.9: constant latency (~1.2 ms) even while CEILING is off
    const int guardLat = tpGuard.getLatencySamples();
    dryTotal.prepare (nch, lat + transLat + chain.getLatencySamples() + stereoLat);   // bypass then runs through tpGuard (pure delay)
    dryTotalBuf.setSize (nch, samplesPerBlock);
    dryWetDelay.prepare (nch, dryTotal.len); dryWetBuf.setSize (nch, samplesPerBlock);
    inGlide.prepare (sampleRate); outGlide.prepare (sampleRate); wetGlide.prepare (sampleRate);
    bypassGlide.prepare (sampleRate); routeGlide.prepare (sampleRate); routeKnown = false; routeWait = 0;
    capture.sampleRate = sampleRate;
    agRef = agOut = 0.0; agGain = 1.0f; agCount = 0; agFast = 0; levelSeen.clear(); levelSeen.reserve (levelControls.size()); dcX = {}; dcY = {};
    setLatencySamples (lat + transLat + chain.getLatencySamples() + stereoLat + guardLat);
}

clarity::EngineParams ClarityAudioProcessor::currentParams() const
{
    auto v = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    clarity::EngineParams p;
    p.strength = v (ParamID::strength);
    p.detail = v (ParamID::detail);
    p.attackMs = v (ParamID::attack);
    p.releaseMs = v (ParamID::release);
    p.brightDb = v (ParamID::bright);
    p.harmonicMargin = v (ParamID::harmonic);
    p.percussiveMargin = v (ParamID::percussive);
    p.kneeDb = v (ParamID::knee);
    p.transient = v (ParamID::transient);
    p.resDepth = v (ParamID::resDepth);
    p.resSelectivity = v (ParamID::resSel);
    p.resThresholdDb = v (ParamID::resThr);
    p.rangeDb = v (ParamID::range);
    p.masking = v (ParamID::masking);
    p.holeFill = v (ParamID::holeFill);
    p.erbModel = v (ParamID::earModel) > 0.5f;
    p.mix = v (ParamID::mix);
    p.outputDb = v (ParamID::output);
    p.delta = v (ParamID::delta) > 0.5f;
    p.bypass = v (ParamID::bypass) > 0.5f;
    for (int i = 0; i < 4; ++i)
    {
        p.nodeHz[(size_t) i]  = pointers.nodeFreq[(size_t) i]->load();
        p.nodeAmt[(size_t) i] = pointers.nodeAmount[(size_t) i]->load();
    }
    return p;
}

clarity::EnhanceParams ClarityAudioProcessor::currentEnhance() const
{
    auto v = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    clarity::EnhanceParams e;
    e.sub = v (ParamID::sub);
    e.subFreq = (float) (440.0 * std::pow (2.0, (28 + (int) v (ParamID::subNote) - 69) / 12.0));
    e.lowHarm = v (ParamID::lowHarm); e.midHarm = v (ParamID::midHarm); e.highHarm = v (ParamID::highHarm);
    e.air = v (ParamID::air);
    e.harmonicEq = v (ParamID::enhMode) > 0.5f;
    e.eqLowHz = v (ParamID::eqHarmLowHz); e.eqMidHz = v (ParamID::eqHarmMidHz); e.eqHighHz = v (ParamID::eqHarmHighHz);
    e.eqColor = v (ParamID::eqHarmColor);
    // regeneration starts where the air band sits (kept inside the range where it makes sense)
    static constexpr float airHzTab[6] = { 2500.0f, 5000.0f, 10000.0f, 15000.0f, 20000.0f, 40000.0f };
    e.airFreq = juce::jlimit (6000.0f, 16000.0f, airHzTab[juce::jlimit (0, 5, (int) v (ParamID::airBandHz))]);
    return e;
}

static clarity::FilterCfg filterCfg (const juce::AudioProcessorValueTreeState& apvts)
{
    clarity::FilterCfg f;
    f.mode = (clarity::XoverMode) juce::jlimit (0, 4, (int) apvts.getRawParameterValue (ParamID::xMode)->load());
    f.mixHz = apvts.getRawParameterValue (ParamID::xMixHz)->load();
    const int sl = (int) apvts.getRawParameterValue (ParamID::xSlope)->load();
    f.slope = sl == 0 ? 2 : (sl == 1 ? 4 : 8);
    return f;
}

clarity::MotionParams ClarityAudioProcessor::currentMotion() const
{
    auto v = [] (ParameterPointers::Value p) { return p->load(); };
    clarity::MotionParams m;
    for (int b = 0; b < 4; ++b)
    {
        auto& bm = m.band[(size_t) b];
        const auto& q = pointers.motion[(size_t) b];
        bm.on = v (q.on) > 0.5f;
        bm.motion = v (q.motion); bm.spread = v (q.spread); bm.lean = v (q.lean);
        bm.levelDb = v (q.level);
    }
    for (int i = 0; i < 3; ++i) m.xoverHz[(size_t) i] = v (pointers.motionXover[(size_t) i]);
    m.rateHz = apvts.getRawParameterValue (ParamID::motionRate)->load();
    m.filter = filterCfg (apvts);
    m.enabled = apvts.getRawParameterValue (ParamID::motionOn)->load() > 0.5f;
    return m;
}

clarity::ShaperParams ClarityAudioProcessor::currentShaper() const
{
    auto v = [] (ParameterPointers::Value p) { return p->load(); };
    clarity::ShaperParams s;
    for (int b = 0; b < 3; ++b)
    {
        auto& sb = s.band[(size_t) b];
        const auto& q = pointers.shaper[(size_t) b];
        sb.on = v (q.on) > 0.5f;
        sb.curve = (clarity::Curve) juce::jlimit (0, (int) clarity::Curve::Tape, (int) v (q.curve));
        sb.driveDb = v (q.drive); sb.ceilDb = v (q.ceil);
        sb.asymAmt = v (q.asymAmt);   // 'asym' follows the harmonics choice (below)
        sb.h2 = v (q.h2); sb.h3 = v (q.h3);
        sb.mix = v (q.mix); sb.outDb = v (q.out);
        sb.dynOn = v (q.dynOn) > 0.5f;
        sb.dynSpeed = juce::roundToInt (v (q.dynSpeed));
        sb.dynDir = juce::roundToInt (v (q.dynDir));
        sb.dynThrDb = v (q.dynThr); sb.dynRatio = v (q.dynRatio);
        sb.dynAttMs = v (q.dynAtt); sb.dynRelMs = v (q.dynRel);
        sb.dynAutoAtt = v (q.dynAutoAtt) > 0.5f; sb.dynAutoRel = v (q.dynAutoRel) > 0.5f;
        sb.dynUpRatio = v (q.dynUpRatio);
        sb.dynFloorDb = v (q.dynFloorLink) > 0.5f ? std::max (-90.0f, sb.dynThrDb - v (q.dynFloorGap))
                                                                   : v (q.dynFloor);
        sb.dynRangeDb = v (q.dynRange);
        sb.trFocus = v (q.trFocus); sb.trLengthMs = v (q.trLen); sb.trSoft = v (q.trSoft);
        sb.harm = juce::roundToInt (v (q.harm));
        sb.asym = sb.harm != 0;
        sb.trAttack = v (q.trAtk); sb.trSustain = v (q.trSus);
        sb.msBias = v (q.ms); sb.tsBias = v (q.ts);
    }
    s.xoverHz = { v (pointers.shaperXover[0]), v (pointers.shaperXover[1]) };
    s.filter = filterCfg (apvts);
    s.enabled = apvts.getRawParameterValue (ParamID::satOn)->load() > 0.5f;
    return s;
}

// LIVE changes the latency, so everything is prepared again. This thread looks for it: a message sent by the audio thread
// would be a system call. Until then the old mode keeps running.
void ClarityAudioProcessor::timerCallback()
{
    const double sr = getSampleRate();
    if (sr <= 0.0 || (apvts.getRawParameterValue (ParamID::liveMode)->load() > 0.5f) == livePrepared.load()) return;
    suspendProcessing (true);                      // waits for the running block, then blocks the audio callback
    prepareToPlay (sr, getBlockSize());
    suspendProcessing (false);
}

void ClarityAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int nch = std::min (buffer.getNumChannels(), preparedChannels);
    for (int c = getTotalNumInputChannels(); c < buffer.getNumChannels(); ++c)
        buffer.clear (c, 0, buffer.getNumSamples());
    auto on = [this] (const char* id) { return apvts.getRawParameterValue (id)->load() > 0.5f; };
    auto ep = currentParams();
    const bool cleanOn = on (ParamID::cleanOn);
    // Bypass crossfades: the processing runs on until only the original is heard
    const float bypassTarget = ep.bypass ? 1.0f : 0.0f;
    bypassGlide.step (bypassTarget);
    ep.bypass = ep.bypass && bypassGlide.isAt (1.0f);

    const int n = buffer.getNumSamples();
    if (n > lowBuf.getNumSamples()) growBuffers (nch, n);   // host sent a bigger block than announced
    // untouched input for the global bypass (before the input gain)
    for (int c = 0; c < nch; ++c) dryTotalBuf.copyFrom (c, 0, buffer, c, 0, n);
    dryTotal.process (dryTotalBuf.getArrayOfWritePointers(), nch, n);

    // Off / Mid / HQ (1.5): the factor follows the sample rate so the internal Nyquist reaches ~48 kHz (Mid)
    // or ~96 kHz (HQ): Mid = 2x at 44.1/48k, 1x from 88.2k; HQ = 4x at 44.1/48k, 2x at 88.2/96k, 1x at 176.4/192k.
    // (1.4 states: 2x -> Mid, 4x / 8x -> HQ, the stored index is clamped)
    const bool offline = isNonRealtime();
    renderingNow.store (offline);
    const int osSel = juce::roundToInt (apvts.getRawParameterValue (offline ? ParamID::osRender : ParamID::osLive)->load());
    const auto filter = filterCfg (apvts);
    updateRoute ({ livePrepared.load() ? 0 : (int) apvts.getRawParameterValue (ParamID::resolution)->load(),
                   osSel <= 0 ? 0 : laneForTarget (osSel + 1, getSampleRate()), (int) filter.mode, filter.slope, ep.delta }, ! ep.bypass && ! offline);
    ep.delta = route.delta;

    const float inDb = apvts.getRawParameterValue (ParamID::input)->load();
    if (! ep.bypass) inGlide.process (buffer, nch, n, inDb);
    for (int c = 0; c < nch; ++c) dryWetBuf.copyFrom (c, 0, buffer, c, 0, n);
    dryWetDelay.process (dryWetBuf.getArrayOfWritePointers(), nch, n);
    capture.push (0, buffer.getReadPointer (0), nch > 1 ? buffer.getReadPointer (1) : nullptr, n);
    inMeter.measure (buffer, nch, n);
    inLoud.process (buffer.getReadPointer (0), nch > 1 ? buffer.getReadPointer (1) : nullptr, n);

    // latency-matched dry copy (exact bypass in both modes)
    for (int c = 0; c < nch; ++c) dryBuf.copyFrom (c, 0, buffer, c, 0, n);
    dryDelay.process (dryBuf.getArrayOfWritePointers(), nch, n);

    runClean (buffer, nch, n, ep, cleanOn);
    const bool wet = ! ep.bypass && ! ep.delta;

    // TRANSIENT (1.4.0): de-click + shaper right after CLEAN; always runs its delay (constant latency)
    transStage.process (buffer.getArrayOfWritePointers(), nch, n, currentTransient(), wet);

    auto mp = currentMotion();
    auto sp = currentShaper();
    mp.filter.mode = sp.filter.mode = (clarity::XoverMode) route.filterMode;
    mp.filter.slope = sp.filter.slope = route.filterSlope;
    // Resynthesis + Motion + Shaper (constant latency for every setting)
    chain.process (buffer, nch, route.lane, currentEnhance(), on (ParamID::enhanceOn), mp, sp, wet);

    if (ep.bypass)                                 // global bypass: bit-exact, latency-matched dry
        for (int c = 0; c < nch; ++c) buffer.copyFrom (c, 0, dryTotalBuf, c, 0, n);
    abDryLoud.process (dryTotalBuf.getReadPointer (0), nch > 1 ? dryTotalBuf.getReadPointer (1) : nullptr, n);
    if (ep.bypass)
        applyAbMatch (buffer, nch, n, true, false);   // 1.0.2: level-matched A/B (no-op while MATCH is off)
    else
    {
        if (wet) removeDc (buffer, nch, n);
        processStereo (buffer, nch, n, wet);
        if (wet && on (ParamID::autoGain)) applyAutoGain (buffer, nch, n);
        else if (wet && agGain != 1.0f) releaseAutoGain (buffer, n);
        agShownDb.store (juce::Decibels::gainToDecibels (agGain));
        if (wet) applyWet (buffer, nch, n);
        applyRouteFade (buffer, nch, n);
        outGlide.process (buffer, nch, n, ep.outputDb);
        applyAbMatch (buffer, nch, n, false, wet);     // measures the processed output, leaves it unchanged
        if (! bypassGlide.isAt (0.0f))
            fadeToBypass (buffer, nch, n, bypassTarget);
    }
    // CEILING: a true-peak guard at the very end (BS.1770 4x detection, smooth look-ahead gain), so nothing behind it can
    // exceed the ceiling. Always runs its delay (constant latency); bypass and delta pass through it unchanged in level.
    if (! ep.bypass)
        tpGuard.process (buffer.getArrayOfWritePointers(), nch, n, wet && on (ParamID::clipOn), apvts.getRawParameterValue (ParamID::clipCeil)->load());
    else
        tpGuard.process (buffer.getArrayOfWritePointers(), nch, n, false, 0.0f);
    capture.push (1, buffer.getReadPointer (0), nch > 1 ? buffer.getReadPointer (1) : nullptr, n);
    outMeter.measure (buffer, nch, n);
    outLoud.process (buffer.getReadPointer (0), nch > 1 ? buffer.getReadPointer (1) : nullptr, n);
}

// CLEAN with its on / off fades. dryBuf must hold the latency-matched input.
void ClarityAudioProcessor::runClean (juce::AudioBuffer<float>& buffer, int nch, int n, const clarity::EngineParams& ep, bool cleanOn)
{
    // CLEAN off: the spectral engines (FFT) are not computed at all; the latency-matched dry is used.
    // When it is switched back on the engines restart from silence and fade in once they are filled.
    if (cleanOn && ! ep.bypass)
    {
        if (! cleanWasOn) { engine.reset(); engineLow.reset(); engineHigh.reset(); cleanFade = -cleanWarmup(); }
        processClean (buffer, nch, n, ep, true);
        if (cleanFade < fadeLen)   // warm-up: dry until the engines are filled, then a short crossfade
        {
            for (int i = 0; i < n; ++i, ++cleanFade)
            {
                const float w = cleanFade <= 0 ? 0.0f : std::min (1.0f, (float) cleanFade / (float) fadeLen);
                for (int c = 0; c < nch; ++c)
                {
                    float* d = buffer.getWritePointer (c);
                    d[i] = dryBuf.getSample (c, i) + w * (d[i] - dryBuf.getSample (c, i));
                }
            }
        }
        cleanOut = std::min (cleanFade, fadeLen);
    }
    else if (cleanOut > 0 && ! ep.bypass)         // just switched off: fade to the dry signal (Delta: to silence)
    {
        processClean (buffer, nch, n, ep, true);
        for (int i = 0; i < n; ++i)
        {
            const float w = (float) cleanOut / (float) fadeLen;
            if (cleanOut > 0) --cleanOut;
            for (int c = 0; c < nch; ++c)
            {
                float* d = buffer.getWritePointer (c);
                const float to = ep.delta ? 0.0f : dryBuf.getSample (c, i);
                d[i] = to + w * (d[i] - to);
            }
        }
    }
    else                                          // clean off / bypass: exact delayed dry
    {
        cleanOut = 0;
        for (int c = 0; c < nch; ++c) buffer.copyFrom (c, 0, dryBuf, c, 0, n);
        if (ep.delta && ! ep.bypass)              // nothing is removed while CLEAN is off
            for (int c = 0; c < nch; ++c) buffer.clear (c, 0, n);
    }
    cleanWasOn = cleanOn && ! ep.bypass;
}

// AUTO GAIN was switched off: glides back to the unchanged level.
void ClarityAudioProcessor::releaseAutoGain (juce::AudioBuffer<float>& buffer, int n)
{
    const float g0 = agGain;
    agGain = 1.0f + (float) std::exp (-(double) n / (0.05 * getSampleRate())) * (agGain - 1.0f);
    if (std::abs (agGain - 1.0f) < 1.0e-4f) agGain = 1.0f;
    buffer.applyGainRamp (0, n, g0, agGain);
    agCount = 0;                               // measures afresh when it comes back
}

// Crossfade between the processed sound and the untouched input while Bypass is switched.
void ClarityAudioProcessor::fadeToBypass (juce::AudioBuffer<float>& buffer, int nch, int n, float target)
{
    for (int i = 0; i < n; ++i)
    {
        const float w = bypassGlide.step (target);
        for (int c = 0; c < nch; ++c)
        {
            float& s = buffer.getWritePointer (c)[i];
            s += w * (dryTotalBuf.getSample (c, i) * abGain - s);
        }
    }
}

void ClarityAudioProcessor::growBuffers (int nch, int n)
{
    lowBuf.setSize (nch, n, false, false, true); highBuf.setSize (nch, n, false, false, true); dryBuf.setSize (nch, n, false, false, true);
    dryTotalBuf.setSize (nch, n, false, false, true); dryWetBuf.setSize (nch, n, false, false, true);
}

int ClarityAudioProcessor::laneForTarget (int target, double sampleRate) noexcept
{
    // smallest power-of-two factor whose Nyquist reaches the target (44.1 kHz counts as 22 kHz)
    const double nyq[4] = { 0.0, 22000.0, 44000.0, 88000.0 };
    const double base = std::max (1.0, sampleRate * 0.5);
    int lane = 0;
    while (lane < 3 && base * (double) (1 << lane) < nyq[std::clamp (target, 0, 3)]) ++lane;
    return lane;
}

clarity::TransientParams ClarityAudioProcessor::currentTransient() const
{
    auto v = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    clarity::TransientParams t;
    t.declickOn = v (ParamID::declickOn) > 0.5f;
    t.declickAmount = v (ParamID::declickAmt);
    t.declickSens = v (ParamID::declickSens);
    return t;
}

// ---------------------------------------------------------------- stages
void ClarityAudioProcessor::processClean (juce::AudioBuffer<float>& buffer, int nch, int n, const clarity::EngineParams& ep, bool cleanOn)
{
    auto engineParams = ep;
    engineParams.outputDb = 0.0f;                 // output gain is applied at the very end
    engineParams.bypass = false;
    if (! cleanOn) engineParams.delta = false;
    const int mode = route.resolution;
    activeMode.store (mode);

    if (mode == 0)
    {
        engine.process (buffer.getArrayOfWritePointers(), nch, n, engineParams);
        padStd.process (buffer.getArrayOfWritePointers(), nch, n);
    }
    else
    {
        {
            float* lo[2] = { lowBuf.getWritePointer (0), nch > 1 ? lowBuf.getWritePointer (1) : nullptr };
            float* hi[2] = { highBuf.getWritePointer (0), nch > 1 ? highBuf.getWritePointer (1) : nullptr };
            float* const* bands[2] = { lo, hi };
            split2k.process (buffer.getArrayOfReadPointers(), nch, n, bands);
        }
        engineLow.process (lowBuf.getArrayOfWritePointers(), nch, n, engineParams);
        engineHigh.process (highBuf.getArrayOfWritePointers(), nch, n, engineParams);
        padHigh.process (highBuf.getArrayOfWritePointers(), nch, n);
        for (int c = 0; c < nch; ++c)
        {
            buffer.copyFrom (c, 0, lowBuf, c, 0, n);
            buffer.addFrom (c, 0, highBuf, c, 0, n);
        }
    }
}

void ClarityAudioProcessor::removeDc (juce::AudioBuffer<float>& buffer, int nch, int n)
{
    // automatic DC-offset removal (1 Hz, phase shift < 3 deg at 20 Hz)
    const float a = std::exp (-2.0f * juce::MathConstants<float>::pi * 1.0f / (float) getSampleRate());
    for (int c = 0; c < std::min (nch, 2); ++c)
    {
        float* d = buffer.getWritePointer (c);
        float x1 = dcX[(size_t) c], y1 = dcY[(size_t) c];
        for (int i = 0; i < n; ++i) { const float y = d[i] - x1 + a * y1; x1 = d[i]; y1 = y; d[i] = y; }
        dcX[(size_t) c] = x1; dcY[(size_t) c] = y1;
    }
}

void ClarityAudioProcessor::applyAbMatch (juce::AudioBuffer<float>& buffer, int nch, int n, bool bypass, bool wet)
{
    // 1.0.2 level-matched A/B: the bypassed (latency-aligned dry) signal gets the loudness of the processed output,
    // so a bypass comparison is not won by "louder". Processed and dry loudness: BS.1770 short-term (3 s).
    // The level is measured before the CEILING guard (pure delay in bypass, ~1.2 ms: irrelevant for a 3 s window).
    if (wet)
    {
        abWetLoud.process (buffer.getReadPointer (0), nch > 1 ? buffer.getReadPointer (1) : nullptr, n);
        abWetRun += n;
        // only once the 3 s window holds processed audio only (after bypass / delta / start), and not on near-silence
        const float wl = abWetLoud.shortTerm(), dl = abDryLoud.shortTerm();
        if (abWetRun > (long long) (3.2 * getSampleRate()) && wl > abGateLufs && dl > abGateLufs)
            abOffset = juce::jlimit (-abMaxDb, abMaxDb, wl - dl);
    }
    else
        abWetRun = 0;
    abOffsetShown.store (abOffset);

    const bool match = apvts.getRawParameterValue (ParamID::abMatch)->load() > 0.5f;
    const float target = match ? juce::Decibels::decibelsToGain (abOffset) : 1.0f;
    if (! bypass)
    {
        // not heard: follow the target at once, so engaging Bypass starts at the matched level (no gain glide)
        abGain = target;
        abShownDb.store (0.0f);
        return;
    }
    if (abGain == 1.0f && target == 1.0f) { abShownDb.store (0.0f); return; }   // MATCH off: bit-exact bypass
    // smooth glide (one pole, ~60 ms) when MATCH is switched while bypassed: no zipper noise, no click
    const float k = 1.0f - std::exp (-1.0f / (0.060f * (float) getSampleRate()));
    for (int i = 0; i < n; ++i)
    {
        abGain += k * (target - abGain);
        for (int c = 0; c < nch; ++c) buffer.getWritePointer (c)[i] *= abGain;
    }
    if (std::abs (abGain - target) < 1.0e-5f) abGain = target;   // lands exactly on 1.0 when MATCH goes off
    abShownDb.store (match ? juce::Decibels::gainToDecibels (abGain) : 0.0f);
}

void ClarityAudioProcessor::applyAutoGain (juce::AudioBuffer<float>& buffer, int nch, int n)
{
    // Output level follows the input level (after Volume In): slow RMS (1.5 s), +-12 dB. Both are compared in time with each
    // other (dryWetBuf has the latency of the plugin), so turning Volume In moves both at once and needs no correction.
    if (levelControlMoved()) agFast = getLatencySamples() + (long long) (0.5 * getSampleRate());   // until it was heard and measured
    const bool fast = agFast > 0;
    agFast = std::max (0LL, agFast - n);
    if (fast) agCount = std::min (agCount, (long long) std::ceil (0.2 * getSampleRate() / n));      // average over 0.2 s, then growing again
    auto meanSquare = [nch, n] (const juce::AudioBuffer<float>& b)
    {
        double ms = 0.0;
        for (int c = 0; c < nch; ++c) { const auto r = b.getRMSLevel (c, 0, n); ms += (double) r * r; }
        return ms / std::max (1, nch);
    };
    const double refMs = meanSquare (dryWetBuf);
    const double ms = meanSquare (buffer);
    const double k = std::exp (-(double) n / (1.5 * getSampleRate()));
    const bool listening = apvts.getRawParameterValue (ParamID::audition)->load() > 0.5f;   // bass audition: hold
    if (refMs > 1e-8 && ms > 1e-8 && ! listening)
    {
        ++agCount;   // warm start: plain running mean first, then exponential
        const double w = std::max (1.0 - k, 1.0 / (double) agCount);
        agRef += w * (refMs - agRef);
        agOut += w * (ms - agOut);
    }
    float target = agGain;
    if (agRef > 1e-7 && agOut > 1e-9)
        target = (float) std::clamp (std::sqrt (agRef / agOut), 0.25, 4.0);
    const float g0 = agGain;
    const float kk = (float) std::exp (-(double) n / ((fast ? 0.05 : 0.4) * getSampleRate()));
    agGain = target + kk * (agGain - target);
    buffer.applyGainRamp (0, n, g0, agGain);
}

bool ClarityAudioProcessor::levelControlMoved() noexcept
{
    const bool known = levelSeen.size() == levelControls.size();   // false in the first block: nothing has moved yet
    if (! known) levelSeen.resize (levelControls.size());
    bool moved = false;
    for (size_t i = 0; i < levelControls.size(); ++i)
    {
        const float v = levelControls[i]->load (std::memory_order_relaxed);
        moved = moved || v != levelSeen[i];
        levelSeen[i] = v;
    }
    return known && moved;
}

// WET: original (in time, after Volume In) and processed sound of the whole plugin. 100 % leaves the block untouched.
void ClarityAudioProcessor::applyWet (juce::AudioBuffer<float>& buffer, int nch, int n) noexcept
{
    const float target = apvts.getRawParameterValue (ParamID::wet)->load();
    wetGlide.step (target);
    if (target == 1.0f && wetGlide.isAt (target)) return;
    for (int i = 0; i < n; ++i)
    {
        const float w = wetGlide.step (target);
        for (int c = 0; c < nch; ++c)
        {
            float& s = buffer.getWritePointer (c)[i];
            const float dry = dryWetBuf.getSample (c, i);
            s = dry + w * (s - dry);
        }
    }
}

void ClarityAudioProcessor::updateRoute (Route wanted, bool heard) noexcept
{
    if (! routeKnown || ! heard)               // the start, or nothing of it is heard: no fade needed
    {
        if (routeKnown && wanted.resolution != route.resolution) cleanWasOn = false;
        route = wanted; routeKnown = true; routeWait = 0; routeGlide.jumpTo (0.0f);
        return;
    }
    if (wanted.all() == route.all()) return;
    if (routeWait == 0) routeSilent = false;
    routeSilent = routeSilent || wanted.delta != route.delta;
    routeWait = getLatencySamples() + fadeLen; // from the last change on; counted while the fade is complete
    if (! routeGlide.isAt (1.0f)) return;
    if (wanted.resolution != route.resolution) cleanWasOn = false;   // the other engines hold old sound: start empty
    route = wanted;
}

void ClarityAudioProcessor::applyRouteFade (juce::AudioBuffer<float>& buffer, int nch, int n) noexcept
{
    const float target = routeWait > 0 ? 1.0f : 0.0f;
    if (target == 0.0f && routeGlide.isAt (0.0f)) return;
    if (routeGlide.isAt (1.0f)) routeWait = std::max (0LL, routeWait - n);
    for (int i = 0; i < n; ++i)
    {
        const float w = routeGlide.step (target);
        for (int c = 0; c < nch; ++c)
        {
            float& s = buffer.getWritePointer (c)[i];
            s += w * ((routeSilent ? 0.0f : dryWetBuf.getSample (c, i)) - s);
        }
    }
}

clarity::StereoParams ClarityAudioProcessor::currentStereo() const
{
    auto v = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    clarity::StereoParams p;
    const bool live = livePrepared.load();
    p.monoHz = v (live ? ParamID::monoHzLive : ParamID::monoHz);
    const int sl = (int) v (live ? ParamID::monoSlopeLive : ParamID::monoSlope);
    p.slope = sl == 0 ? 2 : (sl == 1 ? 4 : 8);
    p.monoAmt = v (ParamID::monoAmt); p.width = v (ParamID::width);
    p.monoAll = v (ParamID::monoAll) > 0.5f; p.audition = v (ParamID::audition) > 0.5f;
    p.balance = v (ParamID::balance);
    p.midDb = v (ParamID::midVol); p.sideDb = v (ParamID::sideVol);
    static constexpr float airHzTab[6] = { 2500.0f, 5000.0f, 10000.0f, 15000.0f, 20000.0f, 40000.0f };
    p.airHz = airHzTab[juce::jlimit (0, 5, (int) v (ParamID::airBandHz))];
    p.airDb = v (ParamID::enhanceOn) > 0.5f ? v (ParamID::airBand) : 0.0f;
    for (int c = 0; c < 2; ++c)
    {
        auto& e = c == 0 ? p.mid : p.side;
        const auto& q = pointers.eq[(size_t) c];
        e.hpOn = q.hpOn->load() > 0.5f; e.bellOn = q.bellOn->load() > 0.5f; e.lpOn = q.lpOn->load() > 0.5f;
        e.lowCut = q.lowCut->load();
        e.bellFreq = q.bellFreq->load(); e.bellGain = q.bellGain->load(); e.bellQ = q.bellQ->load();
        e.highCut = q.highCut->load();
        e.bellDynamic = q.bellDyn->load() > 0.5f; e.bellThreshold = q.bellThr->load();
        e.bellAutoTimes = q.bellAuto->load() > 0.5f; e.bellAttackMs = q.bellAtt->load(); e.bellReleaseMs = q.bellRel->load();
        e.phase = (clarity::EqPhase) juce::jlimit (0, 3, (int) v (ParamID::eqPhase)); e.splitHz = v (ParamID::eqSplitHz);
    }
    return p;
}

void ClarityAudioProcessor::processStereo (juce::AudioBuffer<float>& buffer, int nch, int n, bool apply)
{
    // the analyzer tab's processing can be switched off as a whole; the air band (Resynthesis) rides along
    auto sp = currentStereo();
    if (apvts.getRawParameterValue (ParamID::stereoOn)->load() < 0.5f)
    {
        const auto air = std::make_pair (sp.airDb, sp.airHz);
        sp = {}; sp.airDb = air.first; sp.airHz = air.second;
    }
    stereo.process (buffer.getWritePointer (0), nch > 1 ? buffer.getWritePointer (1) : nullptr, n, sp, apply);
}

float ClarityAudioProcessor::reductionAt (float hz) const noexcept
{
    if (activeMode.load() == 0) return engine.reductionAt (hz);
    // crossfade the two engines around the 2 kHz split
    const float t = std::clamp ((std::log2 (std::max (hz, 1.0f)) - std::log2 (1400.0f)) / (std::log2 (2800.0f) - std::log2 (1400.0f)), 0.0f, 1.0f);
    return (1.0f - t) * engineLow.reductionAt (hz) + t * engineHigh.reductionAt (hz);
}

float ClarityAudioProcessor::maxReductionDb() const noexcept
{
    return activeMode.load() == 0 ? engine.getMaxReductionDb()
                                  : std::max (engineLow.getMaxReductionDb(), engineHigh.getMaxReductionDb());
}

int ClarityAudioProcessor::displayVersion() const noexcept
{
    int v = 0;
    (activeMode.load() == 0 ? engine : engineHigh).getDisplay (v);
    return v;
}

juce::AudioProcessorEditor* ClarityAudioProcessor::createEditor() { return new ClarityEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ClarityAudioProcessor(); }
