#pragma once
#include "Controls.h"

// Input / output level meters (L/R, RMS bar + peak line, peak hold, clip)
class MeterStrip : public juce::Component, private juce::Timer
{
public:
    explicit MeterStrip (ClarityAudioProcessor& p) : proc (p) { startTimerHz (30); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { holdDb = { -120.0f, -120.0f }; clip = { false, false }; repaint(); }

private:
    void timerCallback() override;
    struct Ch { float rmsDb = -120.0f, peakDb = -120.0f, holdDb = -120.0f; int holdAge = 0; };
    ClarityAudioProcessor& proc;
    std::array<std::array<Ch, 2>, 2> m {};       // [in/out][L/R]
    std::array<float, 2> holdDb { -120.0f, -120.0f };   // numeric max per group
    std::array<bool, 2> clip { false, false };
};
