#pragma once
#include "Controls.h"

// Reduction display with draggable band-weight nodes
class ReductionGraph : public juce::Component, private juce::Timer
{
public:
    explicit ReductionGraph (ClarityAudioProcessor&);
    void visibilityChanged() override { if (isVisible()) startTimerHz (30); else stopTimer(); }
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    void timerCallback() override;
    float yForRed (float db) const;
    float yForWeight (float factor) const;
    float weightForY (float y) const;
    juce::Point<float> nodePos (int i) const;
    int hitNode (juce::Point<float>) const;

    ClarityAudioProcessor& proc;
    juce::Rectangle<float> plot;
    static constexpr int numPts = 400;
    std::array<float, numPts> red {}, peak {};
    clarity::SpectrumComputer spectrum { 300 };
    clarity::SpectrumSettings specSettings;
    int lastVersion = -1;
    int dragNode = -1, hoverNode = -1;
    float shownMax = 0.0f;
    std::array<juce::Colour, 4> nodeColours { juce::Colour (0xffff6b81), juce::Colour (0xff36d6c8),
                                              juce::Colour (0xff5aa7ff), juce::Colour (0xffc77dff) };
};
