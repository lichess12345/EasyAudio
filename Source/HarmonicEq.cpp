// RESYNTH Low / Mid / High: harmonics from 48 narrow bands. Theory and layout: HarmonicEq.h.
#include "HarmonicEq.h"
#include "Erb.h"
#include <algorithm>
#include <cmath>
#if defined(__SSE2__) || defined(_M_X64)
  #include <emmintrin.h>
  #define CLARITY_HEQ_SSE 1
#elif defined(__aarch64__) || defined(_M_ARM64)
  #include <arm_neon.h>
  #define CLARITY_HEQ_NEON 1
#endif

namespace clarity
{

static constexpr double twoPi = 6.283185307179586;

// Four bands at once: SSE2 (every x64 CPU), NEON (ARM64) or plain floats. Only what run() needs.
namespace
{
#if CLARITY_HEQ_SSE
struct V { __m128 v; static constexpr int width = 4; };
inline V load (const float* p) noexcept { return { _mm_loadu_ps (p) }; }
inline void store (float* p, V a) noexcept { _mm_storeu_ps (p, a.v); }
inline V set (float x) noexcept { return { _mm_set1_ps (x) }; }
inline V operator+ (V a, V b) noexcept { return { _mm_add_ps (a.v, b.v) }; }
inline V operator- (V a, V b) noexcept { return { _mm_sub_ps (a.v, b.v) }; }
inline V operator* (V a, V b) noexcept { return { _mm_mul_ps (a.v, b.v) }; }
inline V operator/ (V a, V b) noexcept { return { _mm_div_ps (a.v, b.v) }; }
inline V vmax (V a, V b) noexcept { return { _mm_max_ps (a.v, b.v) }; }
inline V root (V a) noexcept { return { _mm_sqrt_ps (a.v) }; }
inline V keepIfPositive (V a, V c) noexcept { return { _mm_and_ps (a.v, _mm_cmpgt_ps (c.v, _mm_setzero_ps())) }; }
#elif CLARITY_HEQ_NEON
struct V { float32x4_t v; static constexpr int width = 4; };
inline V load (const float* p) noexcept { return { vld1q_f32 (p) }; }
inline void store (float* p, V a) noexcept { vst1q_f32 (p, a.v); }
inline V set (float x) noexcept { return { vdupq_n_f32 (x) }; }
inline V operator+ (V a, V b) noexcept { return { vaddq_f32 (a.v, b.v) }; }
inline V operator- (V a, V b) noexcept { return { vsubq_f32 (a.v, b.v) }; }
inline V operator* (V a, V b) noexcept { return { vmulq_f32 (a.v, b.v) }; }
inline V operator/ (V a, V b) noexcept { return { vdivq_f32 (a.v, b.v) }; }
inline V vmax (V a, V b) noexcept { return { vmaxq_f32 (a.v, b.v) }; }
inline V root (V a) noexcept { return { vsqrtq_f32 (a.v) }; }
inline V keepIfPositive (V a, V c) noexcept { return { vreinterpretq_f32_u32 (vandq_u32 (vreinterpretq_u32_f32 (a.v), vcgtq_f32 (c.v, vdupq_n_f32 (0.0f)))) }; }
#else
struct V { float v; static constexpr int width = 1; };
inline V load (const float* p) noexcept { return { *p }; }
inline void store (float* p, V a) noexcept { *p = a.v; }
inline V set (float x) noexcept { return { x }; }
inline V operator+ (V a, V b) noexcept { return { a.v + b.v }; }
inline V operator- (V a, V b) noexcept { return { a.v - b.v }; }
inline V operator* (V a, V b) noexcept { return { a.v * b.v }; }
inline V operator/ (V a, V b) noexcept { return { a.v / b.v }; }
inline V vmax (V a, V b) noexcept { return { std::max (a.v, b.v) }; }
inline V root (V a) noexcept { return { std::sqrt (a.v) }; }
inline V keepIfPositive (V a, V c) noexcept { return { c.v > 0.0f ? a.v : 0.0f }; }
#endif
} // namespace

double HarmonicEq::centreHz (int band) noexcept   // 0.75 ERB apart, 40 Hz .. 11.7 kHz (Glasberg & Moore)
{
    return erb::hz (1.5 + 0.75 * band);
}

void HarmonicEq::prepare (double sampleRate, int numChannels)
{
    sr = sampleRate > 0.0 ? sampleRate : 48000.0;
    chans.assign ((size_t) std::max (1, numChannels), Chan {});
    for (int k = 0; k < numBands; ++k)
    {
        const double fc = centreHz (k), w = twoPi * fc / sr;
        // 0.75 ERB wide; not below 40 Hz, narrower filters would smear the harmonics of a kick over 50 ms and more
        const double b = std::max (40.0, 0.75 * 1.019 * erb::width (fc));
        const double r = std::exp (-twoPi * b / sr);
        const auto i = (size_t) k;
        poleR[i] = (float) (r * std::cos (w)); poleI[i] = (float) (r * std::sin (w));
        gain[i] = (float) (1.0 - r); invGain[i] = (float) (1.0 / (1.0 - r));
        cosC[i] = (float) std::cos (w); sinC[i] = (float) std::sin (w);
        // distance to the neighbouring centres, as the sine of the phase step difference
        invUp[i]   = (float) (1.0 / std::sin (std::min (1.5, twoPi * (centreHz (k + 1) - fc) / sr)));
        invDown[i] = (float) (1.0 / std::sin (std::min (1.5, twoPi * (fc - centreHz (k - 1)) / sr)));
    }
    haveTargets = false;
    reset();
}

void HarmonicEq::reset() noexcept
{
    for (auto& c : chans) c = Chan {};
    for (auto& r : g) r.fill (0.0f);
    idle = true;
}

float HarmonicEq::weightAt (float hz, const HarmonicEqParams& p) noexcept
{
    // distances in ERB: shelves about 8 ERB wide, bell 15 ERB wide at half height
    const float e = (float) erb::number (hz);
    const float lo = 1.0f / (1.0f + std::exp (0.5f * (e - (float) erb::number (p.lowHz))));
    const float d = e - (float) erb::number (p.midHz);
    const float mi = std::exp (-0.0123f * d * d);
    const float hi = 1.0f / (1.0f + std::exp (0.5f * ((float) erb::number (p.highHz) - e)));
    return p.low * lo + p.mid * mi + p.high * hi;
}

void HarmonicEq::updateTargets (const HarmonicEqParams& p) noexcept
{
    if (haveTargets && p == last) return;
    last = p; haveTargets = true;
    const float c = std::clamp (p.color, 0.0f, 1.0f) * 1.5707963f;
    const float mix[3] = { std::cos (c), std::sin (c), 0.6f * std::sin (c) };
    const double top = std::min (20000.0, 0.45 * sr);
    for (int h = 0; h < 3; ++h)
        for (int k = 0; k < numBands; ++k)
        {
            const double hz = (h + 2) * centreHz (k);
            const bool audible = hz < top && (h + 2) * centreHz (k + 1) < 0.49 * sr;   // the whole cell stays below Nyquist
            target[(size_t) h][(size_t) k] = audible ? maxLevel * mix[h] * weightAt ((float) hz, p) : 0.0f;
        }
}

void HarmonicEq::run (Chan& c, const float* in, float* out, int n) noexcept
{
    static_assert (numBands % V::width == 0, "whole vectors only");
    // Scaled up: far away from the partial the band output is so small that its 4th power leaves the float range.
    // 2: the complex band holds half the amplitude of a real partial.
    static constexpr float scale = 1.0e6f, unscale = 2.0f / scale;
    const V tiny = set (1.0e-36f), one = set (1.0f), zero = set (0.0f), two = set (2.0f);

    // Vector by vector over the whole chunk: the state of four bands stays in registers
    for (int k = 0; k < numBands; k += V::width)
    {
        const V aR = load (&poleR[(size_t) k]), aI = load (&poleI[(size_t) k]), gn = load (&gain[(size_t) k]), ig = load (&invGain[(size_t) k]);
        const V cC = load (&cosC[(size_t) k]), sC = load (&sinC[(size_t) k]), iu = load (&invUp[(size_t) k]), id = load (&invDown[(size_t) k]);
        // amounts glide per sample from the last chunk to this one
        const V us = set (unscale), inc = set (unscale / (float) n);
        V g2 = us * load (&gFrom[0][(size_t) k]), g3 = us * load (&gFrom[1][(size_t) k]), g4 = us * load (&gFrom[2][(size_t) k]);
        const V d2 = inc * (load (&g[0][(size_t) k]) - load (&gFrom[0][(size_t) k])), d3 = inc * (load (&g[1][(size_t) k]) - load (&gFrom[1][(size_t) k])),
                d4 = inc * (load (&g[2][(size_t) k]) - load (&gFrom[2][(size_t) k]));
        const V gIn = gn * set (scale);
        V r0 = load (&c.yr[0][(size_t) k]), r1 = load (&c.yr[1][(size_t) k]), r2 = load (&c.yr[2][(size_t) k]), r3 = load (&c.yr[3][(size_t) k]);
        V q0 = load (&c.yi[0][(size_t) k]), q1 = load (&c.yi[1][(size_t) k]), q2 = load (&c.yi[2][(size_t) k]), q3 = load (&c.yi[3][(size_t) k]);
        for (int i = 0; i < n; ++i)
        {
            const V pr = r3, pi = q3;
            // four complex one-poles
            auto pole = [&] (V& r, V& q, V ur, V ui) { const V t = gn * ur + aR * r - aI * q; q = gn * ui + aR * q + aI * r; r = t; };
            { const V t = gIn * set (in[i]) + aR * r0 - aI * q0; q0 = aR * q0 + aI * r0; r0 = t; }
            pole (r1, q1, r0, q0); pole (r2, q2, r1, q1); pole (r3, q3, r2, q2);

            // u = exp (-j w): phase step of the partial in this band
            V ur = pr * r3 + pi * q3, ui = pi * r3 - pr * q3;
            const V un = one / root (ur * ur + ui * ui + tiny);
            ur = ur * un; ui = ui * un;
            // distance to the band centre in units of the band spacing -> triangular weight. The sine is ambiguous beyond
            // 90 degrees per sample, there the cosine is negative: weight 0.
            const V d = zero - (sC * ur + cC * ui);
            const V w = keepIfPositive (vmax (zero, one - vmax (d * iu, zero - d * id)), cC * ur - sC * ui);
            // exact inverse of the filter at that frequency: ((1 - pole * u) / gain) ^ 4
            const V qr = (one - (aR * ur - aI * ui)) * ig, qi = zero - (aR * ui + aI * ur) * ig;
            const V s2r = qr * qr - qi * qi, s2i = two * qr * qi;
            const V s4r = s2r * s2r - s2i * s2i, s4i = two * s2r * s2i;
            const V br = r3 * s4r - q3 * s4i, bi = r3 * s4i + q3 * s4r;
            // harmonics by powers of the unit phasor; minus: the 3rd lowers the peaks, like soft clipping
            const V a = root (br * br + bi * bi + tiny), ia = one / a;
            const V er = br * ia, ei = bi * ia;
            const V e2r = er * er - ei * ei, e2i = two * er * ei;
            const V e3r = e2r * er - e2i * ei, e4r = e2r * e2r - e2i * e2i;
            float o[V::width];
            g2 = g2 + d2; g3 = g3 + d3; g4 = g4 + d4;
            store (o, w * a * (g2 * e2r - g3 * e3r + g4 * e4r));
            float sum = 0.0f;
            for (float v : o) sum += v;
            acc[(size_t) i] += sum;
        }
        store (&c.yr[0][(size_t) k], r0); store (&c.yr[1][(size_t) k], r1); store (&c.yr[2][(size_t) k], r2); store (&c.yr[3][(size_t) k], r3);
        store (&c.yi[0][(size_t) k], q0); store (&c.yi[1][(size_t) k], q1); store (&c.yi[2][(size_t) k], q2); store (&c.yi[3][(size_t) k], q3);
    }
    for (int i = 0; i < n; ++i) { out[i] += acc[(size_t) i]; acc[(size_t) i] = 0.0f; }
}

void HarmonicEq::process (const float* const* in, float* const* out, int numChannels, int numSamples, const HarmonicEqParams& p) noexcept
{
    updateTargets (p);
    const int nc = std::min (numChannels, (int) chans.size());
    const float coef = 1.0f - (float) std::exp (-step / (0.01 * sr));   // 10 ms parameter smoothing
    for (int off = 0; off < numSamples; off += step)
    {
        const int n = std::min (step, numSamples - off);
        float most = 0.0f;
        gFrom = g;
        for (size_t h = 0; h < 3; ++h)
            for (size_t k = 0; k < (size_t) numBands; ++k)
            {
                g[h][k] += coef * (target[h][k] - g[h][k]);
                most = std::max (most, g[h][k]);
            }
        if (most < 1.0e-5f && ! p.active())   // faded out: stop and start clean next time
        {
            if (! idle) reset();
            return;
        }
        idle = false;
        for (int c = 0; c < nc; ++c) run (chans[(size_t) c], in[c] + off, out[c] + off, n);
    }
}

} // namespace clarity
