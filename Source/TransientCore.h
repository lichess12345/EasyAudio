#pragma once
// Transient / sustain analysis and gain, shared by every place that needs it (1.5).
// Differential envelopes on a (linked) level:
//   onset = fast vs. slow attack  -> how much "attack" is happening right now (dB, >= 0)
//   tail  = long vs. short release -> how much "sustain" is hanging on (dB, >= 0)
// mask() gives 0 (sustain) .. 1 (transient) for the MATRIX trans/sus weighting,
// gain() the attack / sustain shaping gain (same curve as the 1.4 transient shaper).

#include <algorithm>
#include <cmath>

namespace clarity
{

class TransientCore
{
public:
    void prepare (double rate) noexcept
    {
        auto coef = [rate] (double ms) { return (float) std::exp (-1.0 / (0.001 * ms * rate)); };
        aFast = coef (0.1); aSlow = coef (15.0); aLen = aSlow;
        rFast = coef (50.0); rShort = coef (30.0); rLong = coef (300.0);
        smooth = coef (0.2);
        preparedRate = rate;
        focusDb = 0.0f; lengthMs = 15.0f; softness = 0.0f; rise = smooth;
        reset();
    }
    void reset() noexcept { eFast = eSlow = eHold = eShort = eLen = 0.0f; g = 1.0f; }
    // Lite 1.1, for the attack gain only (the HITS/TAILS mask is not affected). Defaults = the 1.0 shaper.
    //  focus 0..1:   only hits that jump by more than 0..12 dB are shaped, weaker ones are left alone
    //  length 3..100 ms: how long a hit is shaped (attack time of the slow follower)
    //  soft 0..1:    the gain rises within 0.2..8 ms, the very first edge of a boosted hit stays round
    void setShape (float focus, float length, float soft) noexcept
    {
        focusDb = 12.0f * std::clamp (focus, 0.0f, 1.0f);
        if (length != lengthMs) { lengthMs = length; aLen = length == 15.0f ? aSlow : coefMs (std::clamp (length, 1.0f, 200.0f)); }
        if (soft != softness) { softness = soft; const float s = std::clamp (soft, 0.0f, 1.0f); rise = s <= 0.0f ? smooth : coefMs (0.2f + 7.8f * s * s); }
    }
    double rate() const noexcept { return preparedRate; }

    void feed (float level) noexcept
    {
        follow (eFast, level, aFast, rFast);
        follow (eSlow, level, aSlow, rFast);
        follow (eLen, level, aLen, rFast);
        follow (eHold, level, aFast, rLong);
        follow (eShort, level, aFast, rShort);
    }
    float onsetDb() const noexcept { return std::clamp (20.0f * std::log10 ((eFast + eps) / (eSlow + eps)), 0.0f, 24.0f); }
    // onset with LENGTH and FOCUS applied
    float hitDb() const noexcept
    {
        const float o = std::clamp (20.0f * std::log10 ((eFast + eps) / (eLen + eps)), 0.0f, 24.0f);
        if (focusDb <= 0.0f) return o;
        return o * std::clamp ((o - 0.75f * focusDb) / (0.5f * focusDb), 0.0f, 1.0f);   // soft gate around the threshold
    }
    float tailDb() const noexcept  { return std::clamp (20.0f * std::log10 ((eHold + eps) / (eShort + eps)), 0.0f, 24.0f); }
    float mask() const noexcept    { return std::clamp (onsetDb() / 6.0f, 0.0f, 1.0f); }

    // attack / sustain -1..1; smoothed linear gain, exactly 1 when both are 0 and the gain has settled
    float gain (float attack, float sustain) noexcept
    {
        const bool on = std::abs (attack) > 1e-4f || std::abs (sustain) > 1e-4f;
        float target = 1.0f;
        if (on)
        {
            const float db = std::clamp (attack * hitDb() * 0.75f + sustain * tailDb() * 0.75f, -18.0f, 18.0f);
            target = std::pow (10.0f, db / 20.0f);
        }
        g = target + (target > g ? rise : smooth) * (g - target);
        if (! on && std::abs (g - 1.0f) < 1e-6f) g = 1.0f;
        return g;
    }

private:
    static void follow (float& e, float x, float a, float r) noexcept { e = x + (x > e ? a : r) * (e - x); }
    float coefMs (float ms) const noexcept { return (float) std::exp (-1.0 / (0.001 * ms * preparedRate)); }
    static constexpr float eps = 1e-6f;
    float aFast = 0, aSlow = 0, rFast = 0, rShort = 0, rLong = 0, smooth = 0;
    float eFast = 0, eSlow = 0, eHold = 0, eShort = 0, eLen = 0, g = 1.0f;
    float aLen = 0, rise = 0, focusDb = 0, lengthMs = 15.0f, softness = 0;
    double preparedRate = 0.0;
};

} // namespace clarity
