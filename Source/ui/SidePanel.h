#pragma once
#include "Controls.h"
#include "DeClickPanel.h"

// Right side of the window, visible on every page: LISTEN, CLEAN (with ADVANCED), DE-CLICK and VOLUME.
class SidePanel : public juce::Component, private juce::Timer
{
public:
    explicit SidePanel (ClarityAudioProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void layoutClean();
    void linkVolumes (ui::Control& moved, const char* movedId, const char* otherId);
    juce::String matchText() const;                      // "A/B +1.8 dB" while MATCH adjusts the bypassed signal

    ClarityAudioProcessor& proc;

    // LISTEN
    ui::ParamButton bypass { "Bypass" }, delta { "Delta" }, match { "MATCH" };
    juce::String shownMatch;

    // CLEAN
    ui::Control strength;
    std::array<ui::Control, 3> basic;
    std::array<ui::Control, 12> advanced;                // folded away behind the ADVANCED line
    juce::TextButton advancedFold { "ADVANCED" };
    DeClickPanel declick;

    // VOLUME
    ui::ParamButton autoGain { "AUTO GAIN" }, link { "LINK" }, ceilingOn { "CEILING" };
    ui::Control input, output, wet, ceiling;
};
