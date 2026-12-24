#pragma once
// Designs FIR filters from a frequency response. Owns its FFTs and work memory, so that a filter can be redesigned on the
// audio thread while a control moves without taking memory from the heap (after prepare).
//   linear    symmetric around N/2: no phase shift, rings before and after a hit
//   minPhase  starts at sample 0: rings only after it, almost no delay
//   response  any phase, relative to the centre N/2

#include "RealFft.h"
#include <algorithm>
#include <cmath>
#include <complex>
#include <memory>
#include <vector>

namespace clarity
{

class FirDesigner
{
public:
    // Largest filter length N (a power of two) this object will be asked for.
    void prepare (int longest)
    {
        coarse.prepare (4 * longest); fine.prepare (8 * longest);
        phases.reserve ((size_t) (4 * longest + 1));
    }

    // mag (hz) -> gain. Hann window: short, symmetric ringing. unityDc: exactly 1 at 0 Hz.
    template <typename Mag>
    void linear (std::vector<float>& h, double sr, int N, Mag&& mag, bool unityDc)
    {
        const int M = 4 * N; auto& buf = coarse.start (M);
        for (int k = 0; k <= M / 2; ++k) buf[(size_t) (2 * k)] = (float) mag ((double) k * sr / (double) M);
        coarse.fft->performRealOnlyInverseTransform (buf.data());
        const int c = N / 2;
        cut (h, buf, N, M, unityDc, [c] (int t) { return 0.5 + 0.5 * std::cos (pi * (double) t / (double) c); });
    }

    // Homomorphic (real cepstrum) method, short fade-out at the end.
    template <typename Mag>
    void minPhase (std::vector<float>& h, double sr, int N, Mag&& mag)
    {
        const int M = 8 * N; auto& buf = logMinPhaseSpectrum (sr, M, mag);
        for (int k = 0; k <= M / 2; ++k)
        {
            const double a = std::exp ((double) buf[(size_t) (2 * k)]), ph = buf[(size_t) (2 * k + 1)];
            buf[(size_t) (2 * k)] = (float) (a * std::cos (ph));
            buf[(size_t) (2 * k + 1)] = (float) (a * std::sin (ph));
        }
        fine.fft->performRealOnlyInverseTransform (buf.data());
        h.assign ((size_t) N, 0.0f);
        const int fade = std::max (1, N / 8);
        for (int n = 0; n < N; ++n)
        {
            const int t = n - (N - fade);
            const double w = t <= 0 ? 1.0 : 0.5 + 0.5 * std::cos (pi * (double) t / (double) fade);
            h[(size_t) n] = (float) (buf[(size_t) n] * w);
        }
    }

    // Any response, relative to the centre N/2: bin (k, hz) -> complex gain, k < spectrumBins (N). The gains at 0 Hz and at
    // Nyquist have to be real; their imaginary part is ignored.
    // Tukey window (flat to +-N/4, cosine to +-N/2): keeps the longer ringing of a lagging phase.
    static int spectrumBins (int N) noexcept { return 4 * N + 1; }
    template <typename Bin>
    void fromSpectrum (std::vector<float>& h, double sr, int N, Bin&& bin, bool unityDc)
    {
        const int M = 8 * N; auto& buf = fine.start (M);
        for (int k = 0; k <= M / 2; ++k)
        {
            const std::complex<float> v = bin (k, (double) k * sr / (double) M);
            buf[(size_t) (2 * k)] = v.real();
            buf[(size_t) (2 * k + 1)] = k == 0 || k == M / 2 ? 0.0f : v.imag();
        }
        fine.fft->performRealOnlyInverseTransform (buf.data());
        const int c = N / 2, flat = c / 2;
        cut (h, buf, N, M, unityDc, [c, flat] (int t)
        {
            const int at = std::abs (t);
            return at <= flat ? 1.0 : 0.5 + 0.5 * std::cos (pi * (double) (at - flat) / (double) (c - flat));
        });
    }

    // mag (hz) -> gain, phase (hz) in radians
    template <typename Mag, typename Phase>
    void response (std::vector<float>& h, double sr, int N, Mag&& mag, Phase&& phase, bool unityDc)
    {
        const int last = spectrumBins (N) - 1;
        fromSpectrum (h, sr, N, [&] (int k, double hz)
        {
            const double a = mag (hz), ph = (k == 0 || k == last) ? 0.0 : phase (hz);
            return std::complex<float> ((float) (a * std::cos (ph)), (float) (a * std::sin (ph)));
        }, unityDc);
    }

    // Phase of the minimum-phase filter with this gain, one value per bin of fromSpectrum. Valid until the next call.
    template <typename Mag>
    const std::vector<float>& minPhaseOf (double sr, int N, Mag&& mag)
    {
        const int M = 8 * N; const auto& buf = logMinPhaseSpectrum (sr, M, mag);
        phases.resize ((size_t) (M / 2 + 1));
        for (int k = 0; k <= M / 2; ++k) phases[(size_t) k] = buf[(size_t) (2 * k + 1)];
        return phases;
    }

private:
    static constexpr double pi = 3.14159265358979323846;

    struct Work
    {
        std::unique_ptr<RealFft> fft; std::vector<float> buf;
        void prepare (int M)
        {
            if (fft != nullptr && (int) fft->getSize() == M) return;
            int order = 0; while ((1 << order) < M) ++order;
            fft = std::make_unique<RealFft> (order); buf.assign ((size_t) (2 * M), 0.0f);
        }
        std::vector<float>& start (int M) { prepare (M); std::fill (buf.begin(), buf.end(), 0.0f); return buf; }
    };

    // 1) log gain  2) real cepstrum  3) fold the part before 0 onto the part after it  4) back: log gain and phase
    template <typename Mag>
    std::vector<float>& logMinPhaseSpectrum (double sr, int M, Mag&& mag)
    {
        auto& buf = fine.start (M);
        for (int k = 0; k <= M / 2; ++k) buf[(size_t) (2 * k)] = (float) std::log (std::max (1e-9, (double) mag ((double) k * sr / (double) M)));
        fine.fft->performRealOnlyInverseTransform (buf.data());
        for (int n = 1; n < M / 2; ++n) buf[(size_t) n] *= 2.0f;
        std::fill (buf.begin() + M / 2 + 1, buf.end(), 0.0f);
        fine.fft->performRealOnlyForwardTransform (buf.data());
        return buf;
    }

    // Takes N samples around 0 out of the long response and windows them.
    template <typename Window>
    static void cut (std::vector<float>& h, const std::vector<float>& buf, int N, int M, bool unityDc, Window&& window)
    {
        h.assign ((size_t) N, 0.0f);
        const int c = N / 2;
        double sum = 0.0;
        for (int n = 1; n < N; ++n)
        {
            const int t = n - c;
            const double w = window (t);
            h[(size_t) n] = (float) (buf[(size_t) ((t + M) % M)] * w);
            sum += h[(size_t) n];
        }
        if (unityDc && std::abs (sum) > 1e-9) for (auto& v : h) v = (float) (v / sum);
    }

    Work coarse, fine;                       // 4 and 8 times the filter length
    std::vector<float> phases;
};

} // namespace clarity
