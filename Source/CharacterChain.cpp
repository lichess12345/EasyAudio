// RESYNTH -> MOTION -> SHAPER with switchable oversampling; every setting has the same latency.
#include "CharacterChain.h"
#include <cmath>

namespace clarity
{

void CharacterChain::prepare (double sampleRate, int maxBlock, int numChannels, bool live)
{
    numCh = std::max (1, numChannels);
    liveMode = live;
    enhMax = 0;
    for (int i = 0; i < numLanes; ++i)
    {
        auto& L = lanes[(size_t) i];
        const int factor = 1 << i;
        if (live && i > liveLane) { L.os.reset(); L.latency = 0; continue; }   // LIVE: 1x + 2x lanes only
        if (i > 0)
        {
            // LIVE: polyphase IIR half-band (minimum phase, ~4 samples); otherwise linear-phase FIR
            const auto type = live ? juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR
                                   : juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple;
            L.os = std::make_unique<juce::dsp::Oversampling<float>> ((size_t) numCh, (size_t) i, type, true, true);
            L.os->initProcessing ((size_t) std::max (1, maxBlock));
            L.latency = (int) std::lround (L.os->getLatencyInSamples());
        }
        else { L.os.reset(); L.latency = 0; }
        L.enhancer.prepare (sampleRate * factor, std::max (1, maxBlock) * factor, numCh);
        enhMax = std::max (enhMax, L.latency);
    }
    for (int i = 0; i < numLanes; ++i)
    {
        auto& L = lanes[(size_t) i];
        if (live && i > liveLane) { L.pad.prepare (numCh, 0); continue; }
        L.pad.prepare (numCh, enhMax - L.latency);
    }
    harmonicEq.prepare (sampleRate, numCh);
    harmBuf.setSize (numCh, std::max (1, maxBlock));
    const int fir = live ? 0 : firLengthFor (sampleRate);
    motion.prepare (sampleRate, maxBlock, numCh, fir, firPartition);
    shaper.prepare (sampleRate, maxBlock, numCh, fir, firPartition, live);
}

void CharacterChain::process (juce::AudioBuffer<float>& buffer, int numChannels, int laneIndex,
                              const EnhanceParams& ep, bool enhanceOn, const MotionParams& mp,
                              const ShaperParams& sp, bool active)
{
    const int nc = std::min ({ numChannels, numCh, buffer.getNumChannels() });
    const int n = buffer.getNumSamples();
    if (nc <= 0 || n <= 0) return;
    laneIndex = liveMode ? liveLane : std::clamp (laneIndex, 0, numLanes - 1);
    auto& L = lanes[(size_t) laneIndex];

    // Harmonic EQ: reads the input of the chain, its harmonics are added behind the lane. They come out earlier than
    // the dry signal by the latency of the lane, which offsets a part of the band filters' own delay.
    const bool eqOn = active && enhanceOn && ep.harmonicEqParams().active();
    const bool doHarm = eqOn || (active && ! harmonicEq.isIdle());
    if (doHarm)
    {
        if (n > harmBuf.getNumSamples()) harmBuf.setSize (numCh, n, false, false, true);
        for (int c = 0; c < nc; ++c) harmBuf.clear (c, 0, n);
        auto hp = ep.harmonicEqParams();
        if (! eqOn) hp.low = hp.mid = hp.high = 0.0f;   // switched off: fade out
        harmonicEq.process (buffer.getArrayOfReadPointers(), harmBuf.getArrayOfWritePointers(), nc, n, hp);
    }
    else if (! harmonicEq.isIdle()) harmonicEq.reset();

    auto rest = ep.withoutEqBands();
    if (! enhanceOn) rest.sub = rest.lowHarm = rest.midHarm = rest.highHarm = rest.air = 0.0f;   // switched off: fade out
    const bool doEnh = active && (Enhancer::isActive (rest) || ! L.enhancer.isIdle());
    if (! doEnh) L.enhancer.rest();
    if (doEnh)
    {
        if (L.os == nullptr) L.enhancer.process (buffer.getArrayOfWritePointers(), nc, n, rest);
        else
        {
            juce::dsp::AudioBlock<float> block (buffer.getArrayOfWritePointers(), (size_t) nc, (size_t) n);
            auto up = L.os->processSamplesUp (block);
            float* ptrs[2] = { up.getChannelPointer (0), nc > 1 ? up.getChannelPointer (1) : nullptr };
            L.enhancer.process (ptrs, nc, (int) up.getNumSamples(), rest);
            L.os->processSamplesDown (block);
        }
        L.pad.process (buffer.getArrayOfWritePointers(), nc, n);
    }
    else
    {
        // keep latency: the lane's OS latency + pad == enhMax for every lane
        if (L.os != nullptr)
        {
            juce::dsp::AudioBlock<float> block (buffer.getArrayOfWritePointers(), (size_t) nc, (size_t) n);
            L.os->processSamplesUp (block);
            L.os->processSamplesDown (block);
        }
        L.pad.process (buffer.getArrayOfWritePointers(), nc, n);
    }

    if (doHarm)
        for (int c = 0; c < nc; ++c) buffer.addFrom (c, 0, harmBuf, c, 0, n);

    MotionParams m = mp;  if (! active) m.enabled = false;
    ShaperParams s = sp;  if (! active) s.enabled = false;
    motion.process (buffer.getArrayOfWritePointers(), nc, n, m);
    shaper.process (buffer.getArrayOfWritePointers(), nc, n, s, laneIndex);
}

} // namespace clarity
