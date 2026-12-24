#pragma once
// ERB scale (equivalent rectangular bandwidth, Glasberg & Moore 1990): the filter widths of human hearing.
// Everything in Lite that follows hearing uses it: harmonic EQ, masking, resonance search, hole fill, analyser smoothing.
#include <cmath>

namespace clarity::erb
{
// width of the hearing filter at f (Hz)
inline double width (double f) noexcept { return 24.7 * (1.0 + 0.00437 * f); }
// position on the scale (number of filters below f): 100 Hz = 3.4, 1 kHz = 15.6, 10 kHz = 35.3
inline double number (double f) noexcept { return 21.4 * std::log10 (1.0 + 0.00437 * f); }
inline double hz (double number) noexcept { return (std::pow (10.0, number / 21.4) - 1.0) / 0.00437; }
}
