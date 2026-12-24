// Chooses the vector kernels for this CPU once, at the first call.
#include "SimdMath.h"
#include <kfr/base.hpp>

namespace clarity::simd
{

const Kernels& kernels() noexcept
{
   #if CLARITY_HAS_AVX2_KERNELS
    static const Kernels& best = kfr::get_cpu() >= kfr::cpu_t::avx2 ? avx2Kernels : baseKernels;
    return best;
   #else
    return baseKernels;
   #endif
}

} // namespace clarity::simd
