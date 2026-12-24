#pragma once
#include "Controls.h"

// RESYNTH, below every page: adds what is missing in the material.
// One pattern for all of it: the knob sets how much, the field below it sets where (note or frequency).
class ResynthStrip : public juce::Component, private juce::Timer
{
public:
    explicit ResynthStrip (ClarityAudioProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void useCurrentSound();

    juce::AudioProcessorValueTreeState& apvts;
    ui::ParamButton power;
    ui::Control sub, low, mid, high, color, airBand, airRegen;        // how much
    ui::Control subNote, lowHz, midHz, highHz, airHz;                 // where; airHz belongs to both AIR knobs
    // Projects saved with 1.0 keep the old three-band exciter until this button is clicked.
    juce::TextButton updateSound { "1.0 SOUND  -  CLICK TO UPDATE" };
};
