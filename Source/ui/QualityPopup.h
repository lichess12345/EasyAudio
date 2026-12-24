#pragma once
#include "Controls.h"

// Opened by QUALITY: resolution of CLEAN, oversampling and the band filter of MOTION and SHAPER.
// Covers the whole window, so a click outside the box closes it.
class QualityPopup : public juce::Component, private juce::Timer
{
public:
    explicit QualityPopup (ClarityAudioProcessor&);
    void setBox (juce::Point<int> topLeft);
    void visibilityChanged() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    void timerCallback() override;

    juce::AudioProcessorValueTreeState& apvts;
    juce::Rectangle<int> box { 240, 214 };
    ui::ChoiceBox resolution, osLive, osRender, filter, slope;
    ui::Control mixedSplit;
    std::array<juce::Label, 5> names;                    // of the five boxes, in the order above
};
