// Bass mono, WIDTH, Mid/Side EQ and air band: designs one FIR pair per channel and convolves with it.
#include "StereoTools.h"
#include <cmath>
#include <complex>

namespace clarity
{

using C = std::complex<double>;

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

// share of the low band at the bass-mono split
static double lowShare (double hz, const StereoParams& p) { return 1.0 / (1.0 + std::pow (hz / (double) p.monoHz, (double) p.slope)); }

bool StereoTools::sameFilters (const StereoParams& a, const StereoParams& b) noexcept
{
    return a.mid.sameDesign (b.mid) && a.side.sameDesign (b.side) && sameSplitAndAir (a, b);
}

bool StereoTools::sameSplitAndAir (const StereoParams& a, const StereoParams& b) noexcept
{
    return std::abs (a.monoHz - b.monoHz) <= 0.05f && a.slope == b.slope
        && std::abs (a.airDb - b.airDb) <= 0.01f && std::abs (a.airHz - b.airHz) <= 1.0f;
}

// IRs of one channel: low, high and with a dynamic bell also bell low, bell high.
// The side channel passes its high part on to the room signal of WIDTH.
void StereoTools::design (PartitionedFir& fir, const MsEq& eq, const StereoParams& p, bool isSide)
{
    const bool dynamic = eq.isDynamic();
    const int count = dynamic ? 4 : 2, ambienceBins = ambience.getNumBins();
    auto& tone = ambience.tone();
    auto split = [&p] (double hz, bool low) { const double l = lowShare (hz, p); return low ? l : 1.0 - l; };

    if (! eq.hasMinPhaseBand())
    {
        auto gain = [&] (double hz, bool low, bool bellPart)
        {
            const double e = ! dynamic ? eq.magnitude (hz) : bellPart ? eq.magnitude (hz) - eq.cutMagnitude (hz) : eq.cutMagnitude (hz);
            return e * StereoParams::airMagnitude (hz, p.airHz, p.airDb) * split (hz, low);
        };
        for (int j = 0; j < count; ++j)
            designer.linear (irs[(size_t) j], sr, firLen, [&, j] (double hz) { return gain (hz, j % 2 == 0, j >= 2); }, false);
        if (isSide)
            for (int k = 0; k < ambienceBins; ++k)
            {
                const auto i = (size_t) k; const double hz = ambience.binHz (k);
                tone.re[i] = (float) gain (hz, false, false); tone.im[i] = 0.0f;
                tone.bellRe[i] = dynamic ? (float) gain (hz, false, true) : 0.0f; tone.bellIm[i] = 0.0f;
            }
    }
    else
    {
        response.compute (designer, sr, firLen, eq);
        const int step = (FirDesigner::spectrumBins (firLen) - 1) / (ambienceBins - 1);
        for (int k = 0; k < FirDesigner::spectrumBins (firLen); ++k)   // bass split and air band are common to all IRs
        {
            const double hz = (double) k * sr / (8.0 * (double) firLen);
            shared[(size_t) k] = { (float) StereoParams::airMagnitude (hz, p.airHz, p.airDb), (float) lowShare (hz, p) };
        }
        auto gain = [this] (int k, bool low) { const auto& s = shared[(size_t) k]; return s.air * (low ? s.low : 1.0f - s.low); };
        for (int j = 0; j < count; ++j)
        {
            const auto& r = j < 2 ? response.base : response.bell;
            designer.fromSpectrum (irs[(size_t) j], sr, firLen, [&, j] (int k, double) { return r[(size_t) k] * gain (k, j % 2 == 0); }, false);
        }
        if (isSide)
            for (int k = 0; k < ambienceBins; ++k)
            {
                const auto i = (size_t) k; const float g = gain (k * step, false);
                const auto b = response.base[i * (size_t) step] * g, d = dynamic ? response.bell[i * (size_t) step] * g : std::complex<float>();
                tone.re[i] = b.real(); tone.im[i] = b.imag(); tone.bellRe[i] = d.real(); tone.bellIm[i] = d.imag();
            }
    }
    if (isSide) ambience.setTone (eq.hasMinPhaseBand(), dynamic);
    fir.setIRs (irs, count);
}

void StereoTools::prepare (double sampleRate, int maxBlock, int firLength, int firBlock, bool live)
{
    sr = sampleRate; firLen = firLength; liveMode = live;
    mFir.prepare (firLen, firBlock, 1);
    sFir.prepare (firLen, firBlock, 1);
    M.assign ((size_t) std::max (16, maxBlock), 0.0f); S = M; dL = M; dR = M;
    if (! liveMode) ambience.prepare (sr, firLen / 2, getLatency());   // same latency as the FIRs: nothing is added
    designer.prepare (firLen);
    response.prepare (firLen);
    shared.resize ((size_t) FirDesigner::spectrumBins (firLen));
    irs.resize ((size_t) PartitionedFir::maxIRs);
    for (auto& h : irs) h.assign ((size_t) firLen, 0.0f);
    for (auto* b : { &midBell, &sideBell }) b->prepare (sr, getLatency());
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
    // Only what was changed. A channel that stays keeps its old values in "designed", so slow automation cannot drift away.
    const bool both = ! hasDesign || ! sameSplitAndAir (p, designed);
    const bool mid = both || ! p.mid.sameDesign (designed.mid), side = both || ! p.side.sameDesign (designed.side);
    if (mid)  design (mFir, p.mid, p, false);
    if (side) design (sFir, p.side, p, true);
    const auto before = designed;
    designed = p; hasDesign = true; blocksSinceDesign = 0;
    if (! both) { designed.monoHz = before.monoHz; designed.airDb = before.airDb; designed.airHz = before.airHz; }
    if (! mid)  designed.mid = before.mid;
    if (! side) designed.side = before.side;
}

// The gain is the designed one: the weight belongs to the filter that is in use.
void StereoTools::configureBells (const StereoParams& p) noexcept
{
    auto set = [] (DynamicBell& bell, const MsEq& now, const MsEq& inUse)
        { bell.configure (inUse.isDynamic(), inUse.bellFreq, inUse.bellQ, inUse.bellGain,
                          { now.bellThreshold, now.bellAutoTimes, now.bellAttackMs, now.bellReleaseMs }); };
    set (midBell, p.mid, designed.mid);
    set (sideBell, p.side, designed.side);
}

bool StereoTools::redesignLive (const StereoParams& p)
{
    // Gains that the linear-phase path applies in the time domain are folded into the magnitude.
    const double gLo = p.monoAll ? 0.0 : 1.0 - p.monoAmt, gHi = p.monoAll ? 0.0 : p.width;
    auto gain = [&p, gLo, gHi] (double hz, double eqGain, bool isSide)
    {
        const double l = lowShare (hz, p), air = StereoParams::airMagnitude (hz, p.airHz, p.airDb);
        return eqGain * air * (isSide ? gLo * l + (p.audition ? 0.0 : gHi * (1.0 - l)) : p.audition ? l : 1.0);
    };
    auto channel = [&] (PartitionedFir& fir, const MsEq& eq, bool isSide)
    {
        const bool dynamic = eq.isDynamic();
        designer.minPhase (irs[0], sr, firLen, [&] (double hz) { return gain (hz, dynamic ? eq.cutMagnitude (hz) : eq.magnitude (hz), isSide); });
        if (dynamic)   // the same with the whole bell, minus the part without it
        {
            designer.minPhase (irs[1], sr, firLen, [&] (double hz) { return gain (hz, eq.magnitude (hz), isSide); });
            for (size_t i = 0; i < irs[1].size(); ++i) irs[1][i] -= irs[0][i];
        }
        return fir.setIRs (irs, dynamic ? 2 : 1);
    };
    if (! channel (mFir, p.mid, false) || ! channel (sFir, p.side, true)) return false;
    designed = p; hasDesign = true; blocksSinceDesign = 0;
    return true;
}

void StereoTools::processLive (float* L, float* R, int n, const StereoParams& pIn, bool apply)
{
    StereoParams p = pIn;
    if (! apply) { p = StereoParams {}; }   // neutral design: flat (min-phase of a flat response = impulse)
    auto same = [] (float a, float b, float tol) { return std::abs (a - b) <= tol; };
    const bool changed = ! hasDesign || ! sameFilters (p, designed)
        || ! same (p.monoAmt, designed.monoAmt, 0.002f) || ! same (p.width, designed.width, 0.002f)
        || p.monoAll != designed.monoAll || p.audition != designed.audition;
    if (changed && ++blocksSinceDesign >= 4) redesignLive (p);   // rate limited, IR changes crossfade
    configureBells (p);

    const bool stereo = R != nullptr;
    const float gM = std::pow (10.0f, p.midDb / 20.0f), gS = std::pow (10.0f, p.sideDb / 20.0f);
    const float bl = std::min (1.0f, 1.0f - p.balance), br = std::min (1.0f, 1.0f + p.balance);
    float y[PartitionedFir::maxIRs], z[PartitionedFir::maxIRs];
    for (int i = 0; i < n; ++i)
    {
        const float l = L[i], r = stereo ? R[i] : l;
        const float mid = 0.5f * (l + r), side = 0.5f * (l - r);
        mFir.push (0, mid, y);
        sFir.push (0, side, z);
        const float m = midGlide.step (gM) * (y[0] + midBell.push (mid) * y[1]), s = sideGlide.step (gS) * (z[0] + sideBell.push (side) * z[1]);
        const float a = leftGlide.step (bl), b = rightGlide.step (br);
        L[i] = (m + s) * a;
        if (stereo) R[i] = (m - s) * b;
    }
    midBell.publish(); sideBell.publish();
}

void StereoTools::process (float* L, float* R, int n, const StereoParams& p, bool apply)
{
    if (liveMode) { processLive (L, R, n, p, apply); return; }

    // redesign is rate limited (~every 4th block while a control moves); IR changes crossfade
    if ((! hasDesign || ! sameFilters (p, designed)) && ++blocksSinceDesign >= 4) redesign (p);
    configureBells (p);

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
            const float mid = 0.5f * (l + r), side = 0.5f * (l - r);
            mFir.push (0, mid, y); midBell.push (mid);
            sFir.push (0, side, z); sideBell.push (side);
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
        const float mid = 0.5f * (l + r), side = 0.5f * (l - r);
        mFir.push (0, mid, y);
        sFir.push (0, side, z);
        const float wM = midBell.push (mid), wS = sideBell.push (side);
        for (size_t j : { 0u, 1u }) { y[j] += wM * y[j + 2]; z[j] += wS * z[j + 2]; }   // dynamic bell: [2] and [3] are 0 without one
        if (ambience.atFrame()) ambience.setBellWeight (sideBell.weightFor (firLen / 4));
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
    midBell.publish(); sideBell.publish();
}

} // namespace clarity
