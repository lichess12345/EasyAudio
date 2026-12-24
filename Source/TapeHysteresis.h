#pragma once
// Magnetic hysteresis for the "Tape" saturation: the magnetisation of the tape depends on the signal AND on where it came
// from, so the transfer is a loop and not a line.
//
//  Model: D. C. Jiles and D. L. Atherton, "Theory of ferromagnetic hysteresis" (1984), used for audio as in J. Chowdhury,
//  "Real-time Physical Modelling for Analog Tape Machines" (DAFx 2019; CHOW Tape Model, GPLv3). This is our own, smaller
//  implementation in the original two-part form:
//    ideal      = L (H / a)                         L (x) = coth (x) - 1 / x   (Langevin function: soft knee, limit 1)
//    pinned'    = (ideal - pinned) / k  along |H|    only while it moves the way H moves (Barkhausen: no way back)
//    tape       = reversible * ideal + (1 - reversible) * pinned
//  The very small feedback term of the full model (alpha = 0.0016) is left out. Then one step can be solved exactly for a
//  straight piece of H: it can not become unstable at any drive and needs one tanh and one exp instead of a solver.
//  Everything is relative to the ceiling (H = 1 is the ceiling); quiet signals pass with gain 1.

#include <algorithm>
#include <cmath>

namespace clarity
{

class TapeHysteresis
{
public:
    static constexpr double reversible = 0.8;    // share without memory; the rest forms the loop
    static constexpr double coercivity = 0.25;   // width of the loop (k)
    static constexpr double slope = 3.0 / reversible;   // 1 / a: gain 1 for quiet signals

    // curve without memory, also the resting point
    static double ideal (double h) noexcept
    {
        const double x = h * slope, x2 = x * x;
        if (x2 < 0.01) return x * (1.0 / 3.0 - x2 * (1.0 / 45.0 - x2 * (2.0 / 945.0)));
        return 1.0 / std::tanh (x) - 1.0 / x;
    }

    void start (double h) noexcept { lastH = h; lastIdeal = pinned = ideal (h); }
    void retune (double h) noexcept { lastH = h; lastIdeal = ideal (h); }   // drive, ceiling or bias moved: keep the memory

    double process (double h) noexcept
    {
        const double now = ideal (h), way = std::abs (h - lastH);
        if (way > 1.0e-12)
        {
            const double dir = h > lastH ? 1.0 : -1.0;
            double gap = lastIdeal - pinned, length = way;       // gap: how far the ideal curve is ahead
            const double rise = (now - lastIdeal) / way;         // of the ideal curve along |H|
            if (gap * dir < 0.0)                                 // the ideal curve has to pass the pinned part first
            {
                if ((now - pinned) * dir <= 0.0) length = 0.0;
                else { length -= -gap / rise; gap = 0.0; }
            }
            if (length > 0.0)
            {
                const double lag = rise * coercivity;
                pinned = now - (lag + (gap - lag) * std::exp (-length / coercivity));
            }
        }
        lastH = h; lastIdeal = now;
        return reversible * now + (1.0 - reversible) * pinned;
    }

private:
    double lastH = 0.0, lastIdeal = 0.0, pinned = 0.0;
};

} // namespace clarity
