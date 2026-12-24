// Harmonic EQ (plain C++, no JUCE): level and flatness of the harmonics, intermodulation against a waveshaper, aliasing,
// level independence, on/off behaviour and CPU.
#include "../Source/HarmonicEq.h"
#include <chrono>
#include <cmath>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>
using namespace clarity;
using Sig = std::vector<float>;
static const double PI = 3.14159265358979323846;
static int fails = 0;
static void check (bool ok, const char* what) { std::printf ("  %s  %s\n", ok ? "OK  " : "FAIL", what); if (! ok) ++fails; }
static double dB (double x) { return 20.0 * std::log10 (x + 1e-12); }
static double tone (const Sig& v, double f, double sr)   // Hann-windowed amplitude over the second half
{
    const size_t a = v.size() / 2, n = v.size() - a; double re = 0, im = 0, w = 0;
    for (size_t i = 0; i < n; ++i) { const double h = 0.5 - 0.5 * std::cos (2 * PI * i / n), p = 2 * PI * f * i / sr; re += h * v[a + i] * std::cos (p); im += h * v[a + i] * std::sin (p); w += h; }
    return 2.0 * std::sqrt (re * re + im * im) / w;
}
static double rms (const Sig& v) { double s = 0; const size_t a = v.size() / 2; for (size_t i = a; i < v.size(); ++i) s += (double) v[i] * v[i]; return std::sqrt (s / (v.size() - a)); }
static Sig harm (const Sig& x, const HarmonicEqParams& p, double sr, int block = 256)
{
    HarmonicEq h; h.prepare (sr, 1); Sig out (x.size(), 0.0f);
    for (size_t o = 0; o < x.size(); o += (size_t) block)
    { const float* in = x.data() + o; float* ou = out.data() + o; h.process (&in, &ou, 1, (int) std::min ((size_t) block, x.size() - o), p); }
    return out;
}
static Sig sines (std::vector<std::pair<double, double>> f, double sr, double sec = 2.0)
{
    Sig v ((size_t) (sr * sec)); double ph = 0.3;
    for (auto& [hz, a] : f) { for (size_t i = 0; i < v.size(); ++i) v[i] += (float) (a * std::sin (2 * PI * hz * i / sr + ph)); ph += 1.1; }
    return v;
}
static HarmonicEqParams flat (float color) { HarmonicEqParams p; p.low = p.high = 1.0f; p.lowHz = 1.0e6f; p.highHz = 1.0e9f; p.color = color; p.high = 0.0f; return p; }   // weight 1 everywhere

int main()
{
    const double sr = 48000.0;
    std::printf ("Harmonic level across frequency (2nd harmonic, expect -6.0 dB)\n");
    // Known and accepted: below 60 Hz the bands stay 40 Hz wide (faster on kicks), neighbours overlap more and the harmonics come out up to 2 dB lower
    double lo = 1e9, hi = -1e9, bass = 1e9;
    for (double f = 45.0; f < 9000.0; f *= 1.037) { const double d = dB (tone (harm (sines ({ { f, 0.25 } }, sr), flat (0.0f), sr), 2 * f, sr) / 0.25); if (f < 60.0) { bass = std::min (bass, d); continue; } lo = std::min (lo, d); hi = std::max (hi, d); }
    std::printf ("  range %.2f .. %.2f dB\n", lo, hi); check (lo > -6.6 && hi < -5.4, "2nd harmonic flat within 0.6 dB from 60 Hz up");
    lo = 1e9; hi = -1e9;
    for (double f = 45.0; f < 6000.0; f *= 1.037) { const double d = dB (tone (harm (sines ({ { f, 0.25 } }, sr), flat (1.0f), sr), 3 * f, sr) / 0.25); if (f < 60.0) { bass = std::min (bass, d); continue; } lo = std::min (lo, d); hi = std::max (hi, d); }
    std::printf ("  3rd: range %.2f .. %.2f dB\n", lo, hi); check (lo > -6.6 && hi < -5.4, "3rd harmonic flat within 0.6 dB from 60 Hz up");
    std::printf ("  45..60 Hz: lowest %.2f dB\n", bass); check (bass > -8.0, "below 60 Hz at most 2 dB lower");

    std::printf ("Level independence\n");
    { const double a = dB (tone (harm (sines ({ { 440, 0.5 } }, sr), flat (0.0f), sr), 880, sr) / 0.5), b = dB (tone (harm (sines ({ { 440, 0.005 } }, sr), flat (0.0f), sr), 880, sr) / 0.005);
      std::printf ("  -6 dBFS: %.2f dB, -46 dBFS: %.2f dB\n", a, b); check (std::abs (a - b) < 0.1, "same colour for loud and quiet"); }

    std::printf ("Intermodulation: chord 220 + 277.18 + 329.63 + 1000 Hz, everything that is not n*f, relative to the wanted harmonics\n");
    {
        const std::vector<double> f { 220, 277.18, 329.63, 1000 };
        auto x = sines ({ { f[0], 0.15 }, { f[1], 0.15 }, { f[2], 0.15 }, { f[3], 0.15 } }, sr, 4.0);
        auto ratio = [&] (const Sig& y) { double want = 0; for (double q : f) for (int n = 1; n <= 4; ++n) { const double a = tone (y, n * q, sr); want += (n > 1) * a * a / 2; }
            Sig r = y; const size_t N = r.size() / 2;   // remove n*f by least squares on the second half (windowed estimate is enough here)
            for (int pass = 0; pass < 6; ++pass) for (double q : f) for (int n = 1; n <= 4; ++n) { double c = 0, s = 0; for (size_t i = 0; i < N; ++i) { const double p = 2 * PI * n * q * i / sr; c += r[N + i] * std::cos (p); s += r[N + i] * std::sin (p); }
                c *= 2.0 / N; s *= 2.0 / N; for (size_t i = 0; i < N; ++i) { const double p = 2 * PI * n * q * i / sr; r[N + i] -= (float) (c * std::cos (p) + s * std::sin (p)); } }
            return 10 * std::log10 (rms (r) * rms (r) / want); };
        const double ours = ratio (harm (x, flat (0.35f), sr));
        Sig ws (x.size()); for (size_t i = 0; i < x.size(); ++i) { const float d = 6.0f, v = x[i]; ws[i] = std::tanh (d * v) / d - v + 0.15f * d * v * v; }   // the classic exciter curve
        double m = 0; for (float v : ws) m += v; m /= ws.size(); for (auto& v : ws) v -= (float) m;
        const double shaper = ratio (ws);
        std::printf ("  harmonic EQ %.1f dB, waveshaper %.1f dB\n", ours, shaper); check (ours < shaper - 10.0, "at least 10 dB cleaner than the waveshaper");
    }

    std::printf ("Aliasing: 9 kHz tone\n");
    for (double rate : { 44100.0, 48000.0, 96000.0 }) { auto y = harm (sines ({ { 9000, 0.5 } }, rate), flat (0.5f), rate); const double a = tone (y, 18000, rate); const double rest = std::sqrt (std::max (0.0, rms (y) * rms (y) - a * a / 2));
        std::printf ("  %.0f Hz: rest %.1f dB\n", rate, dB (rest / 0.5)); check (dB (rest / 0.5) < -60, "no aliases"); }

    std::printf ("EQ bands select where harmonics land (partials 100 Hz .. 6 kHz)\n");
    { HarmonicEqParams p; p.high = 1.0f; p.highHz = 6000; p.color = 0; auto y = harm (sines ({ { 100, 0.2 }, { 5000, 0.2 } }, sr), p, sr);
      const double l = dB (tone (y, 200, sr) / 0.2), h = dB (tone (y, 10000, sr) / 0.2); std::printf ("  HIGH at 6 kHz: 200 Hz %.1f dB, 10 kHz %.1f dB\n", l, h); check (l < -60 && h > -8, "HIGH leaves the bass alone"); }

    std::printf ("Block size, silence, switching\n");
    { auto x = sines ({ { 300, 0.3 }, { 2000, 0.2 } }, sr); auto a = harm (x, flat (0.3f), sr, 32), b = harm (x, flat (0.3f), sr, 480 * 2); double d = 0; for (size_t i = 0; i < a.size(); ++i) d = std::max (d, (double) std::abs (a[i] - b[i])); std::printf ("  block 32 vs 960: %.1f dB\n", dB (d)); check (d < 1e-5, "independent of the block size"); }
    { auto y = harm (Sig (48000, 0.0f), flat (0.5f), sr); double m = 0; for (float v : y) m = std::max (m, (double) std::abs (v)); check (m < 1e-12 && std::isfinite (m), "silence stays silent"); }
    { auto x = sines ({ { 300, 0.3 } }, sr); HarmonicEqParams off; auto y = harm (x, off, sr); double m = 0; for (float v : y) m = std::max (m, (double) std::abs (v)); check (m == 0.0, "off = no change at all"); }
    { Sig x (48000); x[1000] = 1.0f; auto y = harm (x, flat (0.35f), sr); double m = 0; bool fin = true; for (float v : y) { m = std::max (m, (double) std::abs (v)); fin = fin && std::isfinite (v); } std::printf ("  click of 1.0: peak of the harmonics %.3f\n", m); check (fin && m < 1.0, "a click does not blow up"); }

    { Sig x (48000 * 10); unsigned s = 1; for (auto& v : x) { s = s * 1664525u + 1013904223u; v = 0.2f * ((int) s / 2147483648.0f); }
      HarmonicEq h; h.prepare (sr, 2); Sig l (x.size()), r (x.size()); auto t0 = std::chrono::steady_clock::now();
      for (size_t o = 0; o < x.size(); o += 480) { const float* in[2] { x.data() + o, x.data() + o }; float* ou[2] { l.data() + o, r.data() + o }; h.process (in, ou, 2, 480, flat (0.35f)); }
      std::printf ("CPU stereo 48 kHz: %.2f %% of one core\n", std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 10 * 100);
      std::printf ("  noise: harmonics %.1f dB below the input\n", dB (rms (l) / rms (x))); }
    std::printf (fails == 0 ? "ALL PASSED\n" : "%d FAILED\n", fails);
    return fails;
}
