#pragma once
// Shared building blocks of the window. Every panel uses these, so a control looks and behaves the same everywhere.
#include "../PluginProcessor.h"
#include "Theme.h"

namespace ui
{
using Apvts = juce::AudioProcessorValueTreeState;

// ---- controls that are connected to a parameter

// Slider or knob with its name.
struct Control
{
    juce::Slider slider;
    juce::Label label;
    std::unique_ptr<Apvts::SliderAttachment> attachment;

    void setVisible (bool shouldShow);
    void setActive (bool active);                        // see ui::setActive
    void placeRow (juce::Rectangle<int> row, int labelWidth);
};

struct ParamButton : public juce::TextButton
{
    using juce::TextButton::TextButton;
    std::unique_ptr<Apvts::ButtonAttachment> attachment;
};

struct ChoiceBox : public juce::ComboBox
{
    std::unique_ptr<Apvts::ComboBoxAttachment> attachment;
};

enum class Style { knob, row, field };                   // field = small value box that is dragged sideways

void attach (juce::Component& owner, Apvts&, Control&, const juce::String& id, const juce::String& name, Style, int valueWidth, const juce::String& tip = {});
// look: "" (large button), "block" (small button), "switch", "fold" or "power" - drawn in Theme.cpp
void attach (juce::Component& owner, Apvts&, ParamButton&, const juce::String& id, const juce::String& look, const juce::String& tip);
void attach (juce::Component& owner, Apvts&, ChoiceBox&, const juce::String& id, const juce::String& tip);

// ---- parameter access (real values, not 0..1)

float value (const Apvts&, const juce::String& id);
bool  isOn (const Apvts&, const juce::String& id);
bool  isDefault (const Apvts&, const juce::String& id);
// One complete change, seen by the host as one automation step.
void  setValue (Apvts&, const juce::String& id, float realValue);
void  setToDefault (Apvts&, const juce::String& id);
// A mouse drag: beginDrag, any number of dragTo, endDrag.
void  beginDrag (Apvts&, const juce::StringArray& ids);
void  dragTo (Apvts&, const juce::String& id, float realValue);
void  endDrag (Apvts&, const juce::StringArray& ids);

// Controls that 1.1 no longer needs stay in the plugin for old projects. They are only shown while such a
// project really uses them (and not taken away while the mouse is on them).
bool  neededByOldProject (const Apvts&, const juce::String& id, const Control&);

// ---- look

void setActive (juce::Component&, bool active);          // inactive = greyed out but still readable
void styleBox (juce::ComboBox&);
void drawPanel (juce::Graphics&, juce::Rectangle<int> area);
juce::Font plainFont (float size);
juce::Font boldFont (float size);

// Row of buttons of which exactly one is chosen.
template <size_t N>
void setupSegment (juce::Component& owner, std::array<juce::TextButton, N>& buttons, const char* const (&tips)[N], std::function<void (int)> onPick)
{
    for (size_t i = 0; i < N; ++i)
    {
        buttons[i].setComponentID ("block");
        buttons[i].setTooltip (tips[i]);
        buttons[i].onClick = [onPick, i] { onPick ((int) i); };
        owner.addAndMakeVisible (buttons[i]);
    }
}
template <size_t N>
void showSegment (std::array<juce::TextButton, N>& buttons, int chosen)   // chosen -1 = none
{
    for (size_t i = 0; i < N; ++i) buttons[i].setToggleState ((int) i == chosen, juce::dontSendNotification);
}

// ---- logarithmic frequency axis of the graphs

inline constexpr float minHz = 20.0f, maxHz = 20000.0f;
float xForHz (juce::Rectangle<float> plot, float hz);
float hzForX (juce::Rectangle<float> plot, float x);

// ---- the four bands of CLEAN and MOTION (SHAPER uses the first, second and last colour)

inline const juce::Colour bandColours[4] { juce::Colour (0xffff6b81), juce::Colour (0xff36d6c8), juce::Colour (0xff5aa7ff), juce::Colour (0xffc77dff) };
}
