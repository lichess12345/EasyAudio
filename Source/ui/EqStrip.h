#pragma once
#include "Controls.h"

// Row of the ANALYZER page with everything about the Mid/Side EQ that is not a point on the spectrum:
// which channel is edited, the phase, and the level control of the dynamic bell of that channel.
class EqStrip : public juce::Component
{
public:
    explicit EqStrip (ClarityAudioProcessor&);
    void resized() override;
    void refresh (bool stereoActive);                    // from the timer of the page: greys out what has no effect now
    int  target() const noexcept { return channel; }     // 0 mid, 1 side
    std::function<void()> onTargetChanged;

private:
    void edit (int newChannel);                          // connects the controls of the bell to mid or side
    juce::AudioProcessorValueTreeState& apvts;
    int channel = -1;
    std::array<juce::TextButton, 2> channels { juce::TextButton { "EQ MID" }, juce::TextButton { "EQ SIDE" } };
    ui::ChoiceBox phase;
    ui::Control split, threshold, attack, release;
    ui::ParamButton dynamic { "DYNAMIC" }, autoTimes { "AUTO" };
};
