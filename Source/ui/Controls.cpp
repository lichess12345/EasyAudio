// Shared helpers of all panels: create a control with its parameter, read and set values, draw panels.
#include "Controls.h"
#include <cmath>

namespace ui
{
void Control::setVisible (bool shouldShow) { slider.setVisible (shouldShow); label.setVisible (shouldShow); }
void Control::setActive (bool active)      { ui::setActive (slider, active); ui::setActive (label, active); }

void Control::placeRow (juce::Rectangle<int> row, int labelWidth)
{
    label.setBounds (row.removeFromLeft (labelWidth).translated (-4, 0));   // -4: a label has an inner margin
    slider.setBounds (row);
}

void attach (juce::Component& owner, Apvts& apvts, Control& c, const juce::String& id, const juce::String& name, Style style, int valueWidth, const juce::String& tip)
{
    auto& s = c.slider;
    s.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    switch (style)
    {
        case Style::knob:
            s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, valueWidth, 16);
            s.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
            break;
        case Style::row:
            s.setSliderStyle (juce::Slider::LinearHorizontal);
            s.setTextBoxStyle (juce::Slider::TextBoxRight, false, valueWidth, 16);
            break;
        case Style::field:
            s.setSliderStyle (juce::Slider::LinearBar);
            break;
    }
    s.setName (id);                                      // found by this name in the window test
    s.setTooltip (tip);
    c.label.setText (name, juce::dontSendNotification);
    c.label.setJustificationType (style == Style::knob ? juce::Justification::centred : juce::Justification::centredLeft);
    owner.addAndMakeVisible (s);
    if (style != Style::field) owner.addAndMakeVisible (c.label);
    c.attachment = std::make_unique<Apvts::SliderAttachment> (apvts, id, s);
}

void attach (juce::Component& owner, Apvts& apvts, ParamButton& b, const juce::String& id, const juce::String& look, const juce::String& tip)
{
    b.setClickingTogglesState (true);
    b.setName (id);                                      // ClaritySnapshot finds a button by this name
    if (look == "block") b.setComponentID (look); else if (look.isNotEmpty()) b.getProperties().set ("look", look);
    b.setTooltip (tip);
    owner.addAndMakeVisible (b);
    b.attachment = std::make_unique<Apvts::ButtonAttachment> (apvts, id, b);
}

void attach (juce::Component& owner, Apvts& apvts, ChoiceBox& box, const juce::String& id, const juce::String& tip)
{
    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (apvts.getParameter (id))) box.addItemList (choice->choices, 1);
    styleBox (box);
    box.setTooltip (tip);
    owner.addAndMakeVisible (box);
    box.attachment = std::make_unique<Apvts::ComboBoxAttachment> (apvts, id, box);
}

float value (const Apvts& apvts, const juce::String& id) { return apvts.getRawParameterValue (id)->load(); }
bool  isOn (const Apvts& apvts, const juce::String& id)  { return value (apvts, id) > 0.5f; }
bool  isDefault (const Apvts& apvts, const juce::String& id)
{
    const auto* p = apvts.getParameter (id);
    return std::abs (p->getValue() - p->getDefaultValue()) <= 1.0e-4f;
}

void setValue (Apvts& apvts, const juce::String& id, float realValue)
{
    beginDrag (apvts, { id }); dragTo (apvts, id, realValue); endDrag (apvts, { id });
}
void setToDefault (Apvts& apvts, const juce::String& id)
{
    auto* p = apvts.getParameter (id);
    setValue (apvts, id, p->convertFrom0to1 (p->getDefaultValue()));
}
void beginDrag (Apvts& apvts, const juce::StringArray& ids) { for (auto& id : ids) apvts.getParameter (id)->beginChangeGesture(); }
void endDrag (Apvts& apvts, const juce::StringArray& ids)   { for (auto& id : ids) apvts.getParameter (id)->endChangeGesture(); }
void dragTo (Apvts& apvts, const juce::String& id, float realValue)
{
    auto* p = apvts.getParameter (id);
    p->setValueNotifyingHost (p->convertTo0to1 (realValue));   // convertTo0to1 also limits to the range
}

bool neededByOldProject (const Apvts& apvts, const juce::String& id, const Control& c)
{
    return ! isDefault (apvts, id) || (c.slider.isVisible() && c.slider.isMouseOverOrDragging (true));
}

void setActive (juce::Component& c, bool active) { c.setEnabled (active); c.setAlpha (active ? 1.0f : 0.5f); }

void styleBox (juce::ComboBox& box)
{
    box.setColour (juce::ComboBox::backgroundColourId, ClarityColours::panel.brighter (0.05f));
    box.setColour (juce::ComboBox::outlineColourId, ClarityColours::panelLine);
    box.setColour (juce::ComboBox::textColourId, ClarityColours::text);
}

void drawPanel (juce::Graphics& g, juce::Rectangle<int> area)
{
    g.setColour (ClarityColours::panel);     g.fillRoundedRectangle (area.toFloat(), 8.0f);
    g.setColour (ClarityColours::panelLine); g.drawRoundedRectangle (area.toFloat().reduced (0.5f), 8.0f, 1.0f);
}

juce::Font plainFont (float size) { return juce::Font (juce::FontOptions (size)); }
juce::Font boldFont (float size)  { return juce::Font (juce::FontOptions (size, juce::Font::bold)); }

float xForHz (juce::Rectangle<float> plot, float hz)
{
    return plot.getX() + plot.getWidth() * std::log (std::clamp (hz, minHz, maxHz) / minHz) / std::log (maxHz / minHz);
}
float hzForX (juce::Rectangle<float> plot, float x)
{
    return minHz * std::pow (maxHz / minHz, std::clamp ((x - plot.getX()) / plot.getWidth(), 0.0f, 1.0f));
}
}
