// Compiled once per instruction set (see CMakeLists.txt): CLARITY_KERNELS is the name of the table,
// KFR picks the vector width from the compiler flags. No std:: algorithms here: their inline code would be shared
// between the variants, and a CPU without AVX2 could get the AVX2 copy.
#include "SimdMath.h"
#include <kfr/base.hpp>

namespace clarity::simd
{
namespace
{
constexpr size_t W = kfr::vector_width<float>;
template <size_t w> using V = kfr::vec<float, w>;
template <size_t w> KFR_INTRINSIC V<w> load (const float* p) noexcept { return kfr::read<w> (p); }
template <size_t w> KFR_INTRINSIC void store (float* p, const V<w>& v) noexcept { kfr::write (p, v); }

template <size_t w>
KFR_INTRINSIC void cmacStep (float* dr, float* di, const float* xr, const float* xi, const float* hr, const float* hi) noexcept
{
    const V<w> a = load<w> (xr), b = load<w> (xi), c = load<w> (hr), d = load<w> (hi);
    store<w> (dr, kfr::fmsub (a, c, kfr::fmsub (b, d, load<w> (dr))));   // dr + a c - b d
    store<w> (di, kfr::fmadd (b, c, kfr::fmadd (a, d, load<w> (di))));
}

void cmacImpl (float* dr, float* di, const float* xr, const float* xi, const float* hr, const float* hi, size_t n) noexcept
{
    size_t k = 0;
    for (; k + W <= n; k += W) cmacStep<W> (dr + k, di + k, xr + k, xi + k, hr + k, hi + k);
    for (; k < n; ++k)         cmacStep<1> (dr + k, di + k, xr + k, xi + k, hr + k, hi + k);
}

float dotImpl (const float* a, const float* b, size_t n) noexcept
{
    V<W> s0 (0.0f), s1 (0.0f);
    size_t k = 0;
    for (; k + 2 * W <= n; k += 2 * W)
    {
        s0 = kfr::fmadd (load<W> (a + k), load<W> (b + k), s0);
        s1 = kfr::fmadd (load<W> (a + k + W), load<W> (b + k + W), s1);
    }
    float sum = kfr::hadd (s0 + s1);
    for (; k < n; ++k) sum += a[k] * b[k];
    return sum;
}

template <size_t w>
KFR_INTRINSIC void sort2 (V<w>& a, V<w>& b) noexcept { const V<w> t = kfr::min (a, b); b = kfr::max (a, b); a = t; }

// Median of n values in each lane, without branches. "Forgetful selection": of any n/2 + 2 values the smallest and
// the largest cannot be the median -> drop both, add the next.
template <size_t w>
KFR_INTRINSIC void medianStep (const float* const* rows, int n, float* out, size_t k) noexcept
{
    V<w> x[32];
    for (int i = 0; i < n; ++i) x[i] = load<w> (rows[i] + k);
    int m = n / 2 + 2, next = m;
    if (m > n) { store<w> (out + k, x[0]); return; }
    for (;; --m)
    {
        // smallest to x[0], largest to x[m - 1]
        for (int i = 0; i < m / 2; ++i) sort2<w> (x[i], x[m - 1 - i]);
        for (int i = 1; i < (m + 1) / 2; ++i) sort2<w> (x[0], x[i]);
        for (int i = m / 2; i < m - 1; ++i) sort2<w> (x[i], x[m - 1]);
        if (next >= n) break;                // three left
        x[0] = x[next++];                    // replaces the smallest; the largest falls off the end
    }
    store<w> (out + k, x[1]);
}

void medianImpl (const float* const* rows, int n, float* out, size_t count) noexcept
{
    size_t k = 0;
    for (; k + W <= count; k += W) medianStep<W> (rows, n, out, k);
    for (; k < count; ++k)         medianStep<1> (rows, n, out, k);
}
} // namespace

extern const Kernels CLARITY_KERNELS { cmacImpl, dotImpl, medianImpl };

} // namespace clarity::simd
