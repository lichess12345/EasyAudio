#pragma once
// Colours and drawing style of all controls.
#include <juce_gui_extra/juce_gui_extra.h>

namespace ClarityColours
{
    const juce::Colour bg        { 0xff0c1015 };
    const juce::Colour panel     { 0xff131922 };
    const juce::Colour panelLine { 0xff222b38 };
    const juce::Colour grid      { 0xff1c2430 };
    const juce::Colour text      { 0xffd7dee8 };
    const juce::Colour textDim   { 0xff7b8797 };
    const juce::Colour accent    { 0xff36d6c8 };   // teal
    const juce::Colour accent2   { 0xff8f7bff };   // violet
    const juce::Colour warn      { 0xffff6b81 };
}

class ClarityLookAndFeel : public juce::LookAndFeel_V4
{
public:
    ClarityLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float start, float end, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float min, float max,
                           juce::Slider::SliderStyle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    juce::Font getLabelFont (juce::Label&) override;
    int getSliderThumbRadius (juce::Slider&) override { return 7; }          // longer tracks
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int, int, int, int, juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;      // small arrow, more room for the text
};
