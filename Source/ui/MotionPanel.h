#pragma once
#include "Controls.h"

// MOTION page: slow analog-style drift in four bands, each with its own switch.
class MotionPanel : public juce::Component, private juce::Timer
{
public:
    explicit MotionPanel (ClarityAudioProcessor&);
    void visibilityChanged() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void refresh();                                      // greys out what is off

    struct Band
    {
        ui::ParamButton power;
        ui::Control motion, spread, lean;
        ui::Control level;                               // old projects only: the band level is set in SHAPER
        juce::Rectangle<int> area, meter;
        std::array<float, 2> drift {};                   // left / right, shown in the meter
        bool active = false;
    };

    ClarityAudioProcessor& proc;
    std::array<Band, 4> bands;
    std::array<ui::Control, 3> splits;
    ui::Control rate;
    bool showLevel = false;
};
