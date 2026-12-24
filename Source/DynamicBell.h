#pragma once
// Level control of the dynamic bell: decides how much of the bell is used at the moment.
//  The detector hears only the range of the bell (band pass with the same frequency and Q, 0 dB at its centre). Above THRESH
//  the bell works in, 0.75 dB per dB, until it has reached its GAIN; attack and release are set by hand or adapt to the material (BandDetector).
//  The FIR path has a constant delay; the weight is delayed by a little less, so that the bell is there when the hit comes.

#include "BandDetector.h"
#include <atomic>
#include <vector>

namespace clarity
{

class DynamicBell
{
public:
    static constexpr float amount = 0.75f, kneeDb = 6.0f, lookAheadMs = 5.0f;

    struct Level { float thresholdDb; bool autoTimes; float attackMs, releaseMs; };

    // latency: delay of the filtered signal in samples
    void prepare (double sampleRate, int latency)
    {
        sr = sampleRate;
        delay = std::max (0, latency - (int) (lookAheadMs * 0.001 * sr));
        ring.assign ((size_t) (latency + 2), 0.0f);
        detector.prepare (sr);
        pos = 0; z1 = z2 = 0.0; running = false; shownDb.store (0.0f);
    }

    // Per block. Off: the last weight is held, so that a filter that fades out keeps its sound.
    void configure (bool on, float hz, float q, float gainDb, const Level& level) noexcept
    {
        if (on && ! running) { detector.reset(); z1 = z2 = 0.0; std::fill (ring.begin(), ring.end(), 0.0f); }
        running = on;
        if (! on) { shownDb.store (0.0f, std::memory_order_relaxed); return; }
        const double w = 2.0 * 3.14159265358979323846 * std::clamp ((double) hz, 10.0, 0.45 * sr) / sr;
        const double alpha = std::sin (w) / (2.0 * std::max (0.1, (double) q));
        b0 = alpha / (1.0 + alpha); a1 = -2.0 * std::cos (w) / (1.0 + alpha); a2 = (1.0 - alpha) / (1.0 + alpha);
        detector.configure (DynSpeed::Medium, hz < 250.0f ? 0 : hz < 4000.0f ? 1 : 2, level.autoTimes, level.autoTimes, level.attackMs, level.releaseMs);
        threshold = level.thresholdDb; gain = gainDb;
        const float full = mmc::dbToLin (gainDb) - 1.0f;
        perGain = std::abs (full) > 1.0e-4f ? 1.0f / full : 0.0f;
    }

    // One sample of the unfiltered channel in, the weight for the filtered sample that leaves now out
    float push (float x) noexcept
    {
        if (! running) return at (delay + 1);
        const double y = b0 * x + z1;                       // band pass, b1 = 0, b2 = -b0
        z1 = -a1 * y + z2; z2 = -b0 * x - a2 * y;
        const float over = detector.process (std::abs ((float) y)) - threshold, half = 0.5f * kneeDb;
        const float above = over <= -half ? 0.0f : over < half ? (over + half) * (over + half) / (2.0f * kneeDb) : over;
        const float db = std::min (std::abs (gain), amount * above);
        ring[(size_t) pos] = db > 0.0f ? (mmc::dbToLin (gain < 0.0f ? -db : db) - 1.0f) * perGain : 0.0f;
        const float w = at (delay);
        if (++pos >= (int) ring.size()) pos = 0;
        shown = gain < 0.0f ? -db : db;
        return w;
    }

    // Weight of the input sample that came in this many samples ago (look-ahead included)
    float weightFor (int samplesAgo) const noexcept { return at (std::max (0, samplesAgo - (int) (lookAheadMs * 0.001 * sr)) + 1); }

    void publish() noexcept { if (running) shownDb.store (shown, std::memory_order_relaxed); }
    float currentDb() const noexcept { return shownDb.load (std::memory_order_relaxed); }   // for the window

private:
    float at (int ago) const noexcept
    {
        int i = pos - std::min (ago, (int) ring.size() - 1);
        if (i < 0) i += (int) ring.size();
        return ring[(size_t) i];
    }

    double sr = 48000.0, b0 = 0.0, a1 = 0.0, a2 = 0.0, z1 = 0.0, z2 = 0.0;
    BandDetector detector;
    std::vector<float> ring;                                // pos: where the next weight goes
    int pos = 0, delay = 0;
    bool running = false;
    float threshold = 0.0f, gain = 0.0f, perGain = 0.0f, shown = 0.0f;
    std::atomic<float> shownDb { 0.0f };
};

} // namespace clarity
