#pragma once
// Harmonic EQ: a three-band equaliser that boosts with new harmonics instead of gain.
//
// The input is split into 48 narrow complex bands (4th-order gammatone, 0.75 ERB apart). Inside a band there is mostly
// one partial, z = a * exp (j phi). Its harmonics are computed directly, a * cos (n phi) for n = 2, 3, 4:
//  - their level follows the partial, quiet and loud passages are coloured alike (a waveshaper only reacts when loud),
//  - partials in different bands do not meet in one nonlinearity, so there is little intermodulation,
//  - the target frequency n * f is known: it selects the EQ gain, and harmonics above the audible range are never made
//    (no aliasing, no oversampling).
//
// A partial shows up in several neighbouring bands. The measured frequency gives every band the exact inverse of its
// own filter response, so all of them see the same amplitude and phase; triangular weights over the band centres then
// add up to one. Leakage from a partial that belongs to another band gets weight 0.
//
// Zero latency. Only the harmonics are returned, the caller adds them to the dry signal.

#include <array>
#include <vector>

namespace clarity
{

struct HarmonicEqParams
{
    // amount 0..1 per band; the bands select where the harmonics land
    float low = 0.0f, mid = 0.0f, high = 0.0f;
    float lowHz = 200.0f;     // shelf: harmonics below this frequency
    float midHz = 900.0f;     // bell, about 15 ERB (3 octaves) wide
    float highHz = 4000.0f;   // shelf: harmonics above this frequency
    float color = 0.35f;      // 0 = 2nd harmonic only (warm) .. 1 = 3rd and 4th (bright)

    bool active() const noexcept { return low > 0.001f || mid > 0.001f || high > 0.001f; }
    bool operator== (const HarmonicEqParams& o) const noexcept
    {
        return low == o.low && mid == o.mid && high == o.high && lowHz == o.lowHz && midHz == o.midHz && highHz == o.highHz && color == o.color;
    }
};

class HarmonicEq
{
public:
    static constexpr int numBands = 48;   // multiple of 4 (SIMD)
    static constexpr float maxLevel = 0.5f;   // a harmonic at 100 % is 6 dB below its partial

    void prepare (double sampleRate, int numChannels);
    void reset() noexcept;
    // adds the harmonics of in[] to out[] (in and out may be the same buffers)
    void process (const float* const* in, float* const* out, int numChannels, int numSamples, const HarmonicEqParams& p) noexcept;
    bool isIdle() const noexcept { return idle; }

    // EQ weight 0.. at the frequency a harmonic lands on (also used by the display)
    static float weightAt (float hz, const HarmonicEqParams& p) noexcept;
    static double centreHz (int band) noexcept;

private:
    using Row = std::array<float, numBands>;
    struct Chan
    {
        std::array<Row, 4> yr {}, yi {};
    };
    void updateTargets (const HarmonicEqParams& p) noexcept;
    void run (Chan& c, const float* in, float* out, int n) noexcept;

    double sr = 48000.0;
    std::vector<Chan> chans;
    Row poleR {}, poleI {}, gain {}, invGain {}, cosC {}, sinC {}, invUp {}, invDown {};
    std::array<Row, 3> g {}, target {}, gFrom {};
    static constexpr int step = 32;          // samples per parameter update
    std::array<float, step> acc {};          // harmonics of one chunk (in and out may be the same buffer)
    HarmonicEqParams last;
    bool haveTargets = false, idle = true;
};

} // namespace clarity
