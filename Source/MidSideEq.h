#pragma once
// The Mid/Side EQ of one channel: high pass - bell - low pass, each switchable, with a choice of phase and an optional
// dynamic bell. Only the design lives here; StereoTools convolves with the result.
//
//  Phase     Linear    no phase shift, rings before and after a hit
//            Minimum   rings only after it, like a digital EQ without latency
//            Analog    Minimum with gentler cuts, 12 instead of 24 dB/oct
//            Mixed     bands below the split are Minimum, bands above are Linear: no pre-ringing in the bass, no phase shift on top
//  Dynamic   the bell works only while its own frequency range is louder than the threshold (DynamicBell.h). The filter is
//            split into   base + w * bell part,   w = 0..1 follows the level, so nothing has to be redesigned while it moves.

#include "FirDesigner.h"
#include <complex>
#include <vector>

namespace clarity
{

enum class EqPhase { Linear = 0, Minimum, Analog, Mixed };

struct MsEq
{
    bool  hpOn = false, bellOn = false, lpOn = false;
    float lowCut = 80.0f;
    float bellFreq = 1000.0f, bellGain = 0.0f, bellQ = 0.7f;
    float highCut = 12000.0f;
    EqPhase phase = EqPhase::Linear;
    float splitHz = 160.0f;                        // Mixed
    bool  bellDynamic = false;
    float bellThreshold = -30.0f;                  // dB. From here on read while running: not part of the design
    bool  bellAutoTimes = true;                    // attack and release adapt to the material
    float bellAttackMs = 10.0f, bellReleaseMs = 120.0f;

    double magnitude (double hz) const noexcept;   // gain with the whole bell
    double cutMagnitude (double hz) const noexcept;
    double magnitudeAt (double hz, double weight) const noexcept;   // gain with this share of the bell (0..1)
    bool bellWorks() const noexcept   { return bellOn && std::abs (bellGain) >= 0.01f; }
    bool isDynamic() const noexcept   { return bellWorks() && bellDynamic; }
    bool isMinPhase (float bandHz) const noexcept;
    bool hasMinPhaseBand() const noexcept;
    bool sameDesign (const MsEq&) const noexcept;
};

// Complex response of an EQ with minimum-phase bands, one value per bin of FirDesigner::fromSpectrum.
class EqResponse
{
public:
    void prepare (int longest) { base.reserve ((size_t) (4 * longest + 1)); bell.reserve (base.capacity()); }
    void compute (FirDesigner&, double sr, int N, const MsEq&);
    // base: everything but a dynamic bell. bell: what a dynamic bell adds at its full gain (empty: the bell is not dynamic).
    std::vector<std::complex<float>> base, bell;
};

} // namespace clarity
