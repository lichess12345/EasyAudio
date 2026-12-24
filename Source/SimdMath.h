#pragma once
// Hot inner loops, written once with KFR's vector types (SimdKernels.cpp) and compiled for
//  - the baseline of the target (SSE2 on every x86-64 CPU, NEON on ARM)
//  - AVX2 + FMA on x86 (Intel Haswell+, AMD Ryzen+), used only if the CPU reports support

#include <cstddef>

namespace clarity::simd
{

struct Kernels
{
    void (*cmac) (float* dr, float* di, const float* xr, const float* xi, const float* hr, const float* hi, size_t n) noexcept;
    float (*dot) (const float* a, const float* b, size_t n) noexcept;
    void (*median) (const float* const* rows, int n, float* out, size_t count) noexcept;
};
extern const Kernels baseKernels, avx2Kernels;   // avx2Kernels exists on x86 only
const Kernels& kernels() noexcept;               // the best set for this CPU

// complex multiply-accumulate on split (SoA) arrays: d += x * h
inline void cmac (float* dr, float* di, const float* xr, const float* xi, const float* hr, const float* hi, size_t n) noexcept
{
    kernels().cmac (dr, di, xr, xi, hr, hi, n);
}

// Dot product of two float arrays (FIR taps). Partial sums: differs from a strictly sequential sum only in rounding.
inline float dot (const float* a, const float* b, int n) noexcept { return kernels().dot (a, b, (size_t) n); }

// out[k] = median of rows[0][k] ... rows[n - 1][k] for k < count; n odd, <= 32. Exactly the value a sort would give.
inline void median (const float* const* rows, int n, float* out, size_t count) noexcept { kernels().median (rows, n, out, count); }

} // namespace clarity::simd
