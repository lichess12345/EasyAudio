#pragma once
// Direct access to the values of all numbered parameters (per band, node or channel).
// Their IDs are put together from text, and that takes memory from the heap. The audio thread must not do that, so every value
// is looked up once when the plugin is created. The other parameters have fixed IDs and are read by ID.
#include <juce_audio_processors/juce_audio_processors.h>
#include "Parameters.h"

struct ParameterPointers
{
    using Value = const std::atomic<float>*;

    struct ShaperBand
    {
        Value on, curve, drive, ceil, asymAmt, h2, h3, mix, out, dynOn;
        Value dynSpeed, dynDir, dynThr, dynRatio, dynAtt, dynRel, dynAutoAtt, dynAutoRel, dynUpRatio, dynFloorLink;
        Value dynFloorGap, dynFloor, dynRange, trFocus, trLen, trSoft, harm, trAtk, trSus, ms;
        Value ts;
    };
    struct MotionBand { Value on, motion, spread, lean, level; };
    struct EqChannel  { Value hpOn, bellOn, lpOn, lowCut, bellFreq, bellGain, bellQ, highCut, bellDyn, bellThr, bellAuto, bellAtt, bellRel; };

    std::array<ShaperBand, 3> shaper;
    std::array<MotionBand, 4> motion;
    std::array<EqChannel, 2>  eq;            // mid, side
    std::array<Value, 2> shaperXover;
    std::array<Value, 3> motionXover;
    std::array<Value, 4> nodeFreq, nodeAmount;

    explicit ParameterPointers (const juce::AudioProcessorValueTreeState& apvts)
    {
        auto find = [&apvts] (const juce::String& id)
        {
            const Value p = apvts.getRawParameterValue (id);
            jassert (p != nullptr);          // no parameter with this ID
            return p;
        };
        for (int b = 0; b < 3; ++b)
        {
            auto& q = shaper[(size_t) b];
            q.on = find (ParamID::sp (b, "On"));
            q.curve = find (ParamID::sp (b, "Curve"));
            q.drive = find (ParamID::sp (b, "Drive"));
            q.ceil = find (ParamID::sp (b, "Ceil"));
            q.asymAmt = find (ParamID::sp (b, "AsymAmt"));
            q.h2 = find (ParamID::sp (b, "H2"));
            q.h3 = find (ParamID::sp (b, "H3"));
            q.mix = find (ParamID::sp (b, "Mix"));
            q.out = find (ParamID::sp (b, "Out"));
            q.dynOn = find (ParamID::sp (b, "DynOn"));
            q.dynSpeed = find (ParamID::sp (b, "DynSpeed"));
            q.dynDir = find (ParamID::sp (b, "DynDir"));
            q.dynThr = find (ParamID::sp (b, "DynThr"));
            q.dynRatio = find (ParamID::sp (b, "DynRatio"));
            q.dynAtt = find (ParamID::sp (b, "DynAtt"));
            q.dynRel = find (ParamID::sp (b, "DynRel"));
            q.dynAutoAtt = find (ParamID::sp (b, "DynAutoAtt"));
            q.dynAutoRel = find (ParamID::sp (b, "DynAutoRel"));
            q.dynUpRatio = find (ParamID::sp (b, "DynUpRatio"));
            q.dynFloorLink = find (ParamID::sp (b, "DynFloorLink"));
            q.dynFloorGap = find (ParamID::sp (b, "DynFloorGap"));
            q.dynFloor = find (ParamID::sp (b, "DynFloor"));
            q.dynRange = find (ParamID::sp (b, "DynRange"));
            q.trFocus = find (ParamID::sp (b, "TrFocus"));
            q.trLen = find (ParamID::sp (b, "TrLen"));
            q.trSoft = find (ParamID::sp (b, "TrSoft"));
            q.harm = find (ParamID::sp (b, "Harm"));
            q.trAtk = find (ParamID::sp (b, "TrAtk"));
            q.trSus = find (ParamID::sp (b, "TrSus"));
            q.ms = find (ParamID::sp (b, "MS"));
            q.ts = find (ParamID::sp (b, "TS"));
        }
        for (int b = 0; b < 4; ++b)
            motion[(size_t) b] = { find (ParamID::bOn (b)), find (ParamID::bMotion (b)), find (ParamID::bSpread (b)),
                                   find (ParamID::bLean (b)), find (ParamID::bLevel (b)) };
        for (int c = 0; c < 2; ++c)
        {
            auto& q = eq[(size_t) c];
            q.hpOn = find (ParamID::eq (c, "HpOn"));
            q.bellOn = find (ParamID::eq (c, "BellOn"));
            q.lpOn = find (ParamID::eq (c, "LpOn"));
            q.lowCut = find (ParamID::eq (c, "LowCut"));
            q.bellFreq = find (ParamID::eq (c, "BellFreq"));
            q.bellGain = find (ParamID::eq (c, "BellGain"));
            q.bellQ = find (ParamID::eq (c, "BellQ"));
            q.highCut = find (ParamID::eq (c, "HighCut"));
            q.bellDyn = find (ParamID::eq (c, "BellDyn"));
            q.bellThr = find (ParamID::eq (c, "BellThr"));
            q.bellAuto = find (ParamID::eq (c, "BellAuto"));
            q.bellAtt = find (ParamID::eq (c, "BellAtt"));
            q.bellRel = find (ParamID::eq (c, "BellRel"));
        }
        for (int i = 0; i < 2; ++i) shaperXover[(size_t) i] = find (ParamID::shX (i));
        for (int i = 0; i < 3; ++i) motionXover[(size_t) i] = find (ParamID::xover (i));
        for (int i = 0; i < 4; ++i)
        {
            nodeFreq[(size_t) i] = find (ParamID::nodeFreq (i));
            nodeAmount[(size_t) i] = find (ParamID::nodeAmt (i));
        }
    }
};
