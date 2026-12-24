// Bass mono, WIDTH, Mid/Side EQ and air band: designs one FIR pair per channel and convolves with it.
#include "StereoTools.h"
#include <cmath>
#include <complex>

namespace clarity
{

using C = std::complex<double>;

// analog RBJ prototype evaluated on the j-omega axis (magnitude only: the FIR is linear phase)
static double bellMag (double hz, double f0, double gainDb, double q)
{
    if (std::abs (gainDb) < 0.01) return 1.0;
    const double A = std::pow (10.0, gainDb / 40.0);
    const C s (0.0, hz / f0);
    return std::abs ((s * s + s * (A / q) + 1.0) / (s * s + s / (A * q) + 1.0));
}

double MsEq::magnitude (double hz) const noexcept
{
    double m = 1.0;
    if (hpOn)   m *= 1.0 / std::sqrt (1.0 + std::pow ((double) lowCut / std::max (hz, 1e-3), 8.0));
    if (lpOn)   m *= 1.0 / std::sqrt (1.0 + std::pow (hz / (double) highCut, 8.0));
    if (bellOn) m *= bellMag (hz, bellFreq, bellGain, std::max (0.1f, bellQ));
    return m;
}

double StereoParams::airMagnitude (double hz, double f0, double gainDb) noexcept
{
    // broad analog high shelf (Q 0.5): the transition reaches well below the corner,
    // so even a 40 kHz setting opens the audible top end. Evaluated in the analog domain,
    // hence no cramping near Nyquist.
    if (gainDb < 0.01) return 1.0;
    const double A = std::pow (10.0, gainDb / 40.0), q = 0.5;
    const C s (0.0, hz / f0);
    const double sa = std::sqrt (A) / q;
    return std::abs (A * (A * s * s + sa * s + 1.0) / (s * s + sa * s + A));
}

bool MsEq::operator== (const MsEq& o) const noexcept
{
    auto eq = [] (float a, float b) { return std::abs (a - b) <= 1e-4f * std::max (1.0f, std::abs (a)); };
    return hpOn == o.hpOn && bellOn == o.bellOn && lpOn == o.lpOn
        && eq (lowCut, o.lowCut) && eq (bellFreq, o.bellFreq) && eq (bellGain, o.bellGain) && eq (bellQ, o.bellQ) && eq (highCut, o.highCut);
}

void StereoTools::design (std::vector<float>& h, double sr, int N, const MsEq& eq, const StereoParams& p, bool low)
{
    BandSplitter::designFromMagnitude (h, sr, N, [&] (double hz)
    {
        const double lp = 1.0 / (1.0 + std::pow (hz / (double) p.monoHz, (double) p.slope));
        return eq.magnitude (hz) * StereoParams::airMagnitude (hz, p.airHz, p.airDb) * (low ? lp : 1.0 - lp);
    }, false);
}

void StereoTools::prepare (double sampleRate, int maxBlock, int firLength, int firBlock, bool live)
{
    sr = sampleRate; firLen = firLength; liveMode = live;
    mFir.prepare (firLen, firBlock, 1);
    sFir.prepare (firLen, firBlock, 1);
    M.assign ((size_t) std::max (16, maxBlock), 0.0f); S = M; dL = M; dR = M;
    if (! liveMode) ambience.prepare (sr, firLen / 2, getLatency());   // same latency as the FIRs: nothing is added
    prepareGlides();
    hasDesign = false; blocksSinceDesign = 1000;
    if (liveMode) redesignLive (designed);
    else          redesign (designed);
    mFir.reset(); sFir.reset();
    delay.prepare (2, getLatency());
}

void StereoTools::prepareGlides() noexcept
{
    for (auto* g : { &lowGlide, &highGlide, &ambGlide, &midGlide, &sideGlide, &leftGlide, &rightGlide, &listenGlide }) g->prepare (sr);
}

void StereoTools::redesign (const StereoParams& p)
{
    irs.resize (2);
    design (irs[0], sr, firLen, p.mid, p, true);
    design (irs[1], sr, firLen, p.mid, p, false);
    mFir.setIRs (irs);
    design (irs[0], sr, firLen, p.side, p, true);
    design (irs[1], sr, firLen, p.side, p, false);
    sFir.setIRs (irs);
    updateAmbienceTone (p);
    designed = p; hasDesign = true; blocksSinceDesign = 0;
}

void StereoTools::updateAmbienceTone (const StereoParams& p)
{
    // same curve as the "high side" FIR: side EQ * air band * (1 - bass-mono low pass)
    auto& t = ambience.tone();
    for (int k = 0; k < (int) t.size(); ++k)
    {
        const double hz = ambience.binHz (k), lp = 1.0 / (1.0 + std::pow (hz / (double) p.monoHz, (double) p.slope));
        t[(size_t) k] = (float) (p.side.magnitude (hz) * StereoParams::airMagnitude (hz, p.airHz, p.airDb) * (1.0 - lp));
    }
}

bool StereoTools::redesignLive (const StereoParams& p)
{
    // gains that the linear-phase path applies in the time domain are folded into the magnitude
    const double gLo = p.monoAll ? 0.0 : 1.0 - p.monoAmt, gHi = p.monoAll ? 0.0 : p.width;
    auto lp = [&p] (double hz) { return 1.0 / (1.0 + std::pow (hz / (double) p.monoHz, (double) p.slope)); };
    irs.resize (1);
    BandSplitter::designMinPhaseFromMagnitude (irs[0], sr, firLen, [&] (double hz)
        { return p.mid.magnitude (hz) * StereoParams::airMagnitude (hz, p.airHz, p.airDb) * (p.audition ? lp (hz) : 1.0); });
    if (! mFir.setIRs (irs)) return false;
    BandSplitter::designMinPhaseFromMagnitude (irs[0], sr, firLen, [&] (double hz)
        { const double l = lp (hz);
          return p.side.magnitude (hz) * StereoParams::airMagnitude (hz, p.airHz, p.airDb) * (gLo * l + (p.audition ? 0.0 : gHi * (1.0 - l))); });
    if (! sFir.setIRs (irs)) return false;
    designed = p; hasDesign = true; blocksSinceDesign = 0;
    return true;
}

void StereoTools::processLive (float* L, float* R, int n, const StereoParams& pIn, bool apply)
{
    StereoParams p = pIn;
    if (! apply) { p = StereoParams {}; }   // neutral design: flat (min-phase of a flat response = impulse)
    auto same = [] (float a, float b, float tol) { return std::abs (a - b) <= tol; };
    const bool changed = ! hasDesign || ! (p.mid == designed.mid) || ! (p.side == designed.side)
        || ! same (p.monoHz, designed.monoHz, 0.05f) || p.slope != designed.slope
        || ! same (p.airDb, designed.airDb, 0.01f) || ! same (p.airHz, designed.airHz, 1.0f)
        || ! same (p.monoAmt, designed.monoAmt, 0.002f) || ! same (p.width, designed.width, 0.002f)
        || p.monoAll != designed.monoAll || p.audition != designed.audition;
    if (changed && ++blocksSinceDesign >= 4) redesignLive (p);   // rate limited, IR changes crossfade

    const bool stereo = R != nullptr;
    const float gM = std::pow (10.0f, p.midDb / 20.0f), gS = std::pow (10.0f, p.sideDb / 20.0f);
    const float bl = std::min (1.0f, 1.0f - p.balance), br = std::min (1.0f, 1.0f + p.balance);
    float y[PartitionedFir::maxIRs], z[PartitionedFir::maxIRs];
    for (int i = 0; i < n; ++i)
    {
        const float l = L[i], r = stereo ? R[i] : l;
        mFir.push (0, 0.5f * (l + r), y);
        sFir.push (0, 0.5f * (l - r), z);
        const float m = midGlide.step (gM) * y[0], s = sideGlide.step (gS) * z[0];
        const float a = leftGlide.step (bl), b = rightGlide.step (br);
        L[i] = (m + s) * a;
        if (stereo) R[i] = (m - s) * b;
    }
}

void StereoTools::process (float* L, float* R, int n, const StereoParams& p, bool apply)
{
    if (liveMode) { processLive (L, R, n, p, apply); return; }

    const bool filterChanged = ! hasDesign || ! (p.mid == designed.mid) || ! (p.side == designed.side)
                               || std::abs (p.monoHz - designed.monoHz) > 0.05f || p.slope != designed.slope
                               || std::abs (p.airDb - designed.airDb) > 0.01f || std::abs (p.airHz - designed.airHz) > 1.0f;
    // EQ redesign is rate limited (~every 4th block while a control moves); IR changes crossfade
    if (filterChanged && ++blocksSinceDesign >= 4) redesign (p);

    const bool stereo = R != nullptr;
    if ((int) M.size() < n) { M.resize ((size_t) n); S.resize ((size_t) n); }
    float y[PartitionedFir::maxIRs], z[PartitionedFir::maxIRs];

    float gLo = apply ? 1.0f - p.monoAmt : 1.0f, gHi = apply ? p.width : 1.0f;
    // Ambience: the side signal stays at 100 %, only its diffuse part is added (wider) or taken away (narrower)
    float gAmb = 0.0f;
    if (apply) { gAmb = p.width - 1.0f; gHi = 1.0f; }
    if (apply && p.monoAll) gLo = gHi = gAmb = 0.0f;
    const bool ambOn = stereo && (std::abs (gAmb) > 1.0e-4f || std::abs (ambGlide.get()) > 1.0e-4f);
    const float gM = apply ? std::pow (10.0f, p.midDb / 20.0f) : 1.0f, gS = apply ? std::pow (10.0f, p.sideDb / 20.0f) : 1.0f;
    const float bl = apply ? std::min (1.0f, 1.0f - p.balance) : 1.0f, br = apply ? std::min (1.0f, 1.0f + p.balance) : 1.0f;
    const float listen = apply && p.audition ? 1.0f : 0.0f;

    // pure-delay copy of the input (used for bypass / delta, always fed so switching is seamless)
    if ((int) dL.size() < n) { dL.resize ((size_t) n); dR.resize ((size_t) n); }
    std::copy (L, L + n, dL.begin());
    std::copy (stereo ? R : L, (stereo ? R : L) + n, dR.begin());
    { float* ch[2] = { dL.data(), dR.data() }; delay.process (ch, 2, n); }

    if (! apply)   // filters keep running (warm state), output = pure delay
    {
        for (int i = 0; i < n; ++i)
        {
            const float l = L[i], r = stereo ? R[i] : l;
            mFir.push (0, 0.5f * (l + r), y);
            sFir.push (0, 0.5f * (l - r), z);
            ambience.push (l, r, false);
        }
        std::copy (dL.begin(), dL.begin() + n, L);
        if (stereo) std::copy (dR.begin(), dR.begin() + n, R);
        prepareGlides();   // start at the settings again
        return;
    }
    for (int i = 0; i < n; ++i)
    {
        const float l = L[i], r = stereo ? R[i] : l;
        mFir.push (0, 0.5f * (l + r), y);
        sFir.push (0, 0.5f * (l - r), z);
        const float above = 1.0f - listenGlide.step (listen);   // 0 = only the bass is heard
        M[(size_t) i] = y[0] + above * y[1];
        S[(size_t) i] = lowGlide.step (gLo) * z[0] + above * (highGlide.step (gHi) * z[1]
                                                             + ambGlide.step (gAmb) * ambience.push (l, r, ambOn));   // low side, high side, room
    }
    for (int i = 0; i < n; ++i)
    {
        const float m = midGlide.step (gM) * M[(size_t) i], s = sideGlide.step (gS) * S[(size_t) i];
        const float a = leftGlide.step (bl), b = rightGlide.step (br);
        L[i] = (m + s) * a;
        if (stereo) R[i] = (m - s) * b;
    }
}

} // namespace clarity
