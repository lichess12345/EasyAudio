#pragma once
// Real FFT, computed by KFR (https://kfr.dev, GPL 2 or later). KFR chooses SSE2 ... AVX2 at runtime.
//  The KFR headers need C++20 and stay in RealFft.cpp; the rest of the plugin does not see them.
//
//  forward / inverse work on split spectra (N/2 + 1 bins); the perform... functions use JUCE's interleaved layout.
//  Scaling matches JUCE (inverse (forward (x)) == x). One object must not be used by two threads at once.
//  Only the constructor takes memory from the heap.

#include <cstddef>
#include <memory>

namespace clarity
{

class RealFft
{
public:
    // size = 2^order, order >= 5
    explicit RealFft (int order);
    ~RealFft();
    RealFft (RealFft&&) noexcept;
    RealFft& operator= (RealFft&&) noexcept;

    size_t getSize() const noexcept { return N; }

    // x[N] real -> re / im [N/2 + 1]
    void forward (const float* x, float* re, float* im) noexcept;
    // re / im [N/2 + 1] -> x[N] real, scaled by 1/N (the imaginary parts of DC and Nyquist are ignored)
    void inverse (const float* re, const float* im, float* x) noexcept;

    // JUCE layout: d[2N], real input in d[0..N) -> interleaved bins 0..N/2 (the negative frequencies are not written)
    void performRealOnlyForwardTransform (float* d, bool = true) noexcept;
    // interleaved bins 0..N/2 -> d[0..N) real (d[N..2N) keeps old data)
    void performRealOnlyInverseTransform (float* d) noexcept;
    // real input in d[0..N) -> magnitudes of the bins 0..N/2 in d[0..N/2]
    void performFrequencyOnlyForwardTransform (float* d, bool = true) noexcept;

private:
    struct Impl;
    size_t N;
    std::unique_ptr<Impl> impl;
};

} // namespace clarity
