#pragma once
// Moves a control value to its new setting without a step (no clicks, no zipper noise).
// Two one-pole filters in a row: the start is soft as well, the value arrives after about 40 ms. Once it has arrived it is
// exactly the setting, so a control that is not being moved never changes the sound.

#include <algorithm>
#include <cmath>

namespace clarity
{

class Glide
{
public:
    static constexpr float normalMs = 8.0f;   // time constant of each filter

    void prepare (double stepsPerSecond, float ms = normalMs) noexcept
    {
        k = 1.0 - std::exp (-1000.0 / ((double) ms * stepsPerSecond));
        fresh = true;                         // the first setting is taken over at once
    }
    void jumpTo (float v) noexcept { first = value = v; fresh = false; }
    bool isAt (float target) const noexcept { return value == (double) target && first == (double) target; }
    float get() const noexcept { return (float) value; }

    float step (float target) noexcept
    {
        if (fresh) jumpTo (target);
        if (isAt (target)) return target;
        first += k * (target - first);
        value += k * (first - value);
        if (std::abs (target - value) < arrived && std::abs (target - first) < arrived) first = value = target;
        return (float) value;
    }

private:
    // double: in float the steps round to zero just before the setting, so it would never arrive (worse at high sample rates)
    static constexpr double arrived = 2.0e-5;
    double k = 1.0, first = 0.0, value = 0.0;
    bool fresh = true;
};

// Volume control: a gain in dB on a whole block, glided sample by sample.
class GainGlide
{
public:
    void prepare (double sampleRate) noexcept { glide.prepare (sampleRate); }
    template <typename Buffer>
    void process (Buffer& buffer, int numChannels, int numSamples, float gainDb) noexcept
    {
        const float target = std::abs (gainDb) > 0.001f ? std::pow (10.0f, gainDb * 0.05f) : 1.0f;
        glide.step (target);
        if (glide.isAt (target))
        {
            if (target != 1.0f) buffer.applyGain (0, numSamples, target);
            return;
        }
        for (int i = 0; i < numSamples; ++i)
        {
            const float g = glide.step (target);
            for (int c = 0; c < numChannels; ++c) buffer.getWritePointer (c)[i] *= g;
        }
    }

private:
    Glide glide;
};

} // namespace clarity
