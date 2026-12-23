#pragma once
// Level detector of the band dynamics: one adaptive law with three speeds, SLOW / MEDIUM / FAST.
//
// AUTO times follow the material:
//  - crest factor (Giannoulis, Massberg & Reiss, "Parameter Automation in a Dynamic Range Compressor", JAES 2013):
//      CF^2 = peak^2 / rms^2 (200 ms), attack = 160 ms / CF^2, release = 2 s / CF^2 - attack
//    -> short on spiky material, long on dense material; the speed scales and limits the result,
//  - duration: a second, slow envelope is charged only by sustained level. The higher envelope wins, so short peaks
//    recover fast and long loud parts slowly (the "memory" of an opto cell),
//  - frequency: longer times in the low band, shorter ones in the high band, so that the gain does not follow the waveform.
// Manual times are plain exponentials without hidden scaling.

#include "mmc/DspCommon.h"
#include <algorithm>
#include <cmath>

namespace clarity
{
enum class DynSpeed { Slow = 0, Medium, Fast };

struct DynSpeedProfile
{
    float attScale, attMin, attMax;      // ms
    float relScale, relMin, relMax;      // ms
    float holdScale, holdMin, holdMax;   // release of the slow envelope, relative to the release (ms)
    float chargeMs;                      // attack of the slow envelope
    float kneeDb;
};

inline const DynSpeedProfile& dynSpeedProfile (DynSpeed s) noexcept
{
    static constexpr DynSpeedProfile slow   { 1.5f, 8.0f, 100.0f, 1.2f,  100.0f, 1200.0f, 3.0f, 400.0f, 2500.0f, 120.0f, 15.0f };
    static constexpr DynSpeedProfile medium { 0.6f, 2.0f,  40.0f, 0.6f,   50.0f,  500.0f, 2.5f, 150.0f, 1000.0f,  80.0f,  8.0f };
    static constexpr DynSpeedProfile fast   { 0.1f, 0.2f,   8.0f, 0.25f,  20.0f,  180.0f, 2.0f,  40.0f,  350.0f,  40.0f,  4.0f };
    return s == DynSpeed::Slow ? slow : s == DynSpeed::Fast ? fast : medium;
}

class BandDetector
{
public:
    static constexpr float manualKneeDb = 6.0f;

    void prepare (double rate) noexcept
    {
        sr = (float) rate;
        rmsC = mmc::makeCoeff (mmc::kRmsTimeMs, sr);
        crestC = std::exp (-1.0 / (rate * 0.2));
        reset();
    }

    void reset() noexcept { rms = 0.0f; env = slow = mmc::kMinDb; crestPeak = crestRms = 0.0; count = 0; primed = false; }

    // Per block. band: 0 low, 1 mid, 2 high
    void configure (DynSpeed s, int band, bool autoAttack, bool autoRelease, float attackMs, float releaseMs) noexcept
    {
        const auto* newProf = &dynSpeedProfile (s);
        const int newBand = std::clamp (band, 0, 2);
        const float newAtt = std::clamp (mmc::sanitize (attackMs, 10.0f), 0.1f, 100.0f), newRel = std::clamp (mmc::sanitize (releaseMs, 120.0f), 1.0f, 2000.0f);
        // unchanged settings: keep the 32-sample update grid, so that the block size has no influence
        if (primed && newProf == prof && newBand == bandIdx && autoAttack == autoAtt && autoRelease == autoRel && newAtt == manAtt && newRel == manRel) return;
        primed = true;
        prof = newProf; bandIdx = newBand;
        if (autoRelease && ! autoRel) slow = env;   // switching on: start from the running envelope
        autoAtt = autoAttack; autoRel = autoRelease;
        manAtt = newAtt; manRel = newRel;
        updateTimes();
    }

    // With both times set by hand no speed is active, so its knee is not used either
    float kneeDb() const noexcept { return autoAtt || autoRel ? prof->kneeDb : manualKneeDb; }
    float attackMs() const noexcept { return attMs; }
    float releaseMs() const noexcept { return relMs; }

    // One linked detector sample (>= 0) -> envelope in dB
    float process (float e) noexcept
    {
        e = mmc::sanitize (e, 0.0f);
        const float power = e * e;
        rms = mmc::flushDenormal (rmsC * rms + (1.0f - rmsC) * power);
        if (autoAtt || autoRel)
        {
            crestPeak = std::max ((double) power, crestC * crestPeak + (1.0 - crestC) * power);
            crestRms = crestC * crestRms + (1.0 - crestC) * power;
            if (++count >= updateEvery) { count = 0; updateTimes(); }   // independent of the host block size
        }
        // 70 % peak, 30 % RMS (10 ms)
        const float inDb = mmc::linToDb (mmc::lerp (e, std::sqrt (std::max (rms, 0.0f)), 0.3f));
        const float c = inDb > env ? attC : relC;
        env = std::clamp (c * env + (1.0f - c) * inDb, mmc::kMinDb, mmc::kMaxDb);
        if (! autoRel) return env;
        const float cs = inDb > slow ? chargeC : holdC;
        slow = std::clamp (cs * slow + (1.0f - cs) * inDb, mmc::kMinDb, mmc::kMaxDb);
        return std::max (env, slow);
    }

private:
    static constexpr int updateEvery = 32;

    void updateTimes() noexcept
    {
        static constexpr float bandScale[3] = { 1.5f, 1.0f, 0.6f };
        static constexpr float attFloor[3] = { 3.0f, 0.3f, 0.1f }, relFloor[3] = { 80.0f, 25.0f, 15.0f };
        const float bs = bandScale[bandIdx];
        attMs = manAtt; relMs = manRel;
        if (autoAtt || autoRel)
        {
            const float cf2 = crestRms > 1.0e-12 ? std::max (1.0f, (float) (crestPeak / crestRms)) : 2.0f;   // silence: like a sine
            const float a = 160.0f / cf2, r = 2000.0f / cf2 - a;
            if (autoAtt) attMs = std::max (attFloor[bandIdx], bs * std::clamp (prof->attScale * a, prof->attMin, prof->attMax));
            if (autoRel) relMs = std::max (relFloor[bandIdx], bs * std::clamp (prof->relScale * r, prof->relMin, prof->relMax));
        }
        attC = mmc::makeCoeff (attMs, sr);
        relC = mmc::makeCoeff (relMs, sr);
        if (autoRel)
        {
            chargeC = mmc::makeCoeff (std::max (attMs, bs * prof->chargeMs), sr);
            holdC = mmc::makeCoeff (std::max (relMs, bs * std::clamp (prof->holdScale * relMs / bs, prof->holdMin, prof->holdMax)), sr);
        }
    }

    const DynSpeedProfile* prof = &dynSpeedProfile (DynSpeed::Medium);
    int bandIdx = 1, count = 0;
    bool autoAtt = false, autoRel = false, primed = false;
    float sr = 48000.0f, manAtt = 10.0f, manRel = 120.0f, attMs = 10.0f, relMs = 120.0f;
    float rmsC = 0.0f, attC = 0.0f, relC = 0.0f, chargeC = 0.0f, holdC = 0.0f;
    double crestC = 0.0, crestPeak = 0.0, crestRms = 0.0;
    float rms = 0.0f, env = mmc::kMinDb, slow = mmc::kMinDb;
};
} // namespace clarity
