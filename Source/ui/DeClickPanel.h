#pragma once
#include "Controls.h"

// DE-CLICK in the side panel. Folds to one line while it is off.
class DeClickPanel : public juce::Component, private juce::Timer
{
public:
    explicit DeClickPanel (ClarityAudioProcessor&);
    void resized() override;

    std::function<void()> onFold;                        // switched on or off: the owner lays its panel out again
    int wantedHeight() const { return isUnfolded ? 72 : 26; }

private:
    void timerCallback() override;

    ClarityAudioProcessor& proc;
    ui::ParamButton power { "DE-CLICK" };
    ui::Control amount, sensitivity;
    bool isUnfolded = false;
};
