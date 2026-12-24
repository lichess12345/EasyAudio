// The only file that talks to the KFR FFT. Copies in and out of aligned memory and scales like JUCE.
#include "RealFft.h"
#include <kfr/base.hpp>
#include <kfr/dft.hpp>
#include <cassert>
#include <cmath>
#include <cstring>

namespace clarity
{

struct RealFft::Impl
{
    explicit Impl (size_t n) : plan (n), time (n, 0.0f), freq (n / 2 + 1), temp (plan.temp_size) {}

    void toFreq (const float* x) noexcept
    {
        std::memcpy (time.data(), x, time.size() * sizeof (float));
        plan.execute (freq.data(), time.data(), temp.data());
    }
    // KFR does not scale
    void toTime (float* x) noexcept
    {
        const size_t n = time.size();
        float* f = bins(); f[1] = 0.0f; f[n + 1] = 0.0f;
        plan.execute (time.data(), freq.data(), temp.data());
        const float g = 1.0f / (float) n; const float* t = time.data();
        for (size_t i = 0; i < n; ++i) x[i] = t[i] * g;
    }
    float* bins() noexcept { return reinterpret_cast<float*> (freq.data()); }   // re, im, re, im ...

    kfr::dft_plan_real<float> plan;
    kfr::univector<float> time;                  // KFR wants aligned memory
    kfr::univector<kfr::complex<float>> freq;
    kfr::univector<kfr::u8> temp;
};

RealFft::RealFft (int order) : N ((size_t) 1 << order), impl (std::make_unique<Impl> (N)) { assert (order >= 5); }
RealFft::~RealFft() = default;
RealFft::RealFft (RealFft&&) noexcept = default;
RealFft& RealFft::operator= (RealFft&&) noexcept = default;

void RealFft::forward (const float* x, float* re, float* im) noexcept
{
    impl->toFreq (x);
    const float* f = impl->bins();
    for (size_t k = 0; k <= N / 2; ++k) { re[k] = f[2 * k]; im[k] = f[2 * k + 1]; }
}

void RealFft::inverse (const float* re, const float* im, float* x) noexcept
{
    float* f = impl->bins();
    for (size_t k = 0; k <= N / 2; ++k) { f[2 * k] = re[k]; f[2 * k + 1] = im[k]; }
    impl->toTime (x);
}

void RealFft::performRealOnlyForwardTransform (float* d, bool) noexcept
{
    impl->toFreq (d);
    std::memcpy (d, impl->bins(), (N + 2) * sizeof (float));
}

void RealFft::performRealOnlyInverseTransform (float* d) noexcept
{
    std::memcpy (impl->bins(), d, (N + 2) * sizeof (float));
    impl->toTime (d);
}

void RealFft::performFrequencyOnlyForwardTransform (float* d, bool) noexcept
{
    impl->toFreq (d);
    const float* f = impl->bins();
    for (size_t k = 0; k <= N / 2; ++k) d[k] = std::sqrt (f[2 * k] * f[2 * k] + f[2 * k + 1] * f[2 * k + 1]);
}

} // namespace clarity
