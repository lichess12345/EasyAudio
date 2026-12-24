#pragma once
#include "ui/MainView.h"

// Host-facing editor: freely resizable (fixed aspect), scales the whole UI as one unit.
class ClarityEditor : public juce::AudioProcessorEditor
{
public:
    explicit ClarityEditor (ClarityAudioProcessor&);
    void resized() override;
    void paint (juce::Graphics& g) override { g.fillAll (ClarityColours::bg); }

private:
    ClarityAudioProcessor& proc;
    ClarityMainView view;
    bool ready = false;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ClarityEditor)
};
