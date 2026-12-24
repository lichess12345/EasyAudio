// Response of the Mid/Side EQ: magnitude of the bands and the phase that belongs to it.
#include "MidSideEq.h"

namespace clarity
{

using C = std::complex<double>;

// analog RBJ prototype on the j-omega axis: no cramping near Nyquist
static C bellResponse (double hz, double f0, double gainDb, double q)
{
    const double A = std::pow (10.0, gainDb / 40.0);
    const C s (0.0, hz / f0);
    return (s * s + s * (A / q) + 1.0) / (s * s + s / (A * q) + 1.0);
}

static double bellMag (double hz, double f0, double gainDb, double q)
{
    return std::abs (gainDb) < 0.01 ? 1.0 : std::abs (bellResponse (hz, f0, gainDb, q));
}

static double cutOrder (EqPhase p) noexcept { return p == EqPhase::Analog ? 4.0 : 8.0; }   // 12 or 24 dB/oct

double MsEq::cutMagnitude (double hz) const noexcept
{
    double m = 1.0;
    if (hpOn) m *= 1.0 / std::sqrt (1.0 + std::pow ((double) lowCut / std::max (hz, 1e-3), cutOrder (phase)));
    if (lpOn) m *= 1.0 / std::sqrt (1.0 + std::pow (hz / (double) highCut, cutOrder (phase)));
    return m;
}

double MsEq::magnitude (double hz) const noexcept
{
    const double m = cutMagnitude (hz);
    return bellOn ? m * bellMag (hz, bellFreq, bellGain, std::max (0.1f, bellQ)) : m;
}

double MsEq::magnitudeAt (double hz, double weight) const noexcept
{
    const double m = cutMagnitude (hz);
    return bellWorks() ? m * std::abs (1.0 + weight * (bellResponse (hz, bellFreq, bellGain, std::max (0.1f, bellQ)) - 1.0)) : m;
}

bool MsEq::isMinPhase (float bandHz) const noexcept
{
    return phase == EqPhase::Minimum || phase == EqPhase::Analog || (phase == EqPhase::Mixed && bandHz < splitHz);
}

bool MsEq::hasMinPhaseBand() const noexcept
{
    return (hpOn && isMinPhase (lowCut)) || (bellWorks() && isMinPhase (bellFreq)) || (lpOn && isMinPhase (highCut));
}

bool MsEq::sameDesign (const MsEq& o) const noexcept
{
    auto eq = [] (float a, float b) { return std::abs (a - b) <= 1e-4f * std::max (1.0f, std::abs (a)); };
    return hpOn == o.hpOn && bellOn == o.bellOn && lpOn == o.lpOn && phase == o.phase && isDynamic() == o.isDynamic()
        && eq (lowCut, o.lowCut) && eq (bellFreq, o.bellFreq) && eq (bellGain, o.bellGain) && eq (bellQ, o.bellQ) && eq (highCut, o.highCut)
        && (phase != EqPhase::Mixed || eq (splitHz, o.splitHz));
}

void EqResponse::compute (FirDesigner& designer, double sr, int N, const MsEq& eq)
{
    const int bins = FirDesigner::spectrumBins (N);
    const double step = 0.5 * sr / (double) (bins - 1);

    // each band as a function of the frequency, without std::pow: this runs while a control moves
    const bool gentle = eq.phase == EqPhase::Analog, dynamic = eq.isDynamic();
    auto cut = [gentle] (double ratio) { const double r2 = ratio * ratio, r4 = r2 * r2; return 1.0 / std::sqrt (1.0 + (gentle ? r4 : r4 * r4)); };
    auto highPass = [&] (double hz) { return cut ((double) eq.lowCut / std::max (hz, 1e-3)); };
    auto lowPass  = [&] (double hz) { return cut (hz / (double) eq.highCut); };
    const double A = std::pow (10.0, (double) eq.bellGain / 40.0), Q = std::max (0.1f, eq.bellQ);
    const double top = A / Q, bottom = 1.0 / (A * Q);
    auto bellGain = [&] (double hz)
    {
        const double u = hz / (double) eq.bellFreq, d = (1.0 - u * u) * (1.0 - u * u), n = u * u;
        return std::sqrt ((d + n * top * top) / (d + n * bottom * bottom));
    };

    const bool hpMin = eq.isMinPhase (eq.lowCut), lpMin = eq.isMinPhase (eq.highCut), bellMin = eq.isMinPhase (eq.bellFreq);
    const bool useBell = eq.bellWorks(), bellInBase = useBell && ! dynamic;
    auto magnitude = [&] (double hz, bool minPart)
    {
        double m = 1.0;
        if (eq.hpOn && hpMin == minPart) m *= highPass (hz);
        if (eq.lpOn && lpMin == minPart) m *= lowPass (hz);
        if (bellInBase && bellMin == minPart) m *= bellGain (hz);
        return m;
    };

    base.resize ((size_t) bins);
    if ((eq.hpOn && hpMin) || (eq.lpOn && lpMin) || (bellInBase && bellMin))
    {
        const auto& phase = designer.minPhaseOf (sr, N, [&] (double hz) { return magnitude (hz, true); });
        for (int k = 0; k < bins; ++k)
        {
            const double hz = (double) k * step;
            base[(size_t) k] = std::polar ((float) (magnitude (hz, true) * magnitude (hz, false)), phase[(size_t) k]);
        }
    }
    else
        for (int k = 0; k < bins; ++k) base[(size_t) k] = (float) magnitude ((double) k * step, false);

    if (! dynamic) { bell.clear(); return; }
    bell.resize ((size_t) bins);
    if (bellMin)
    {
        const auto& phase = designer.minPhaseOf (sr, N, bellGain);
        for (int k = 0; k < bins; ++k)
            bell[(size_t) k] = base[(size_t) k] * (std::polar ((float) bellGain ((double) k * step), phase[(size_t) k]) - 1.0f);
    }
    else
        for (int k = 0; k < bins; ++k) bell[(size_t) k] = base[(size_t) k] * (float) (bellGain ((double) k * step) - 1.0);
}

} // namespace clarity
