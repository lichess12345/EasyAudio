// RESYNTH knobs and the frequency fields below them.
#include "ResynthStrip.h"

using namespace ui;

ResynthStrip::ResynthStrip (ClarityAudioProcessor& p) : apvts (p.apvts)
{
    attach (*this, apvts, power, ParamID::enhanceOn, "power", "Resynthesis (sub, harmonics, air) on/off");

    auto knob  = [this] (Control& c, const char* id, const char* name, const char* tip) { attach (*this, apvts, c, id, name, Style::knob, 70, tip); };
    auto field = [this] (Control& c, const char* id, const char* tip) { attach (*this, apvts, c, id, {}, Style::field, 0, juce::String (tip) + " Drag sideways or double-click to type."); };

    knob (sub, ParamID::sub, "Sub", "Sub: adds a new bass note one octave below your bass, up to the note set underneath. "
          "Fills thin bass on big speakers. Start around 20-40 %.");
    knob (low, ParamID::lowHarm, "Low", "Low: more weight and warmth, made of harmonics that land below the frequency set underneath. "
          "The bass stays audible on small speakers. Start around 20-40 %.");
    knob (mid, ParamID::midHarm, "Mid", "Mid: more body and presence, made of harmonics around the frequency set underneath. Start around 20-40 %.");
    knob (high, ParamID::highHarm, "High", "High: more sparkle and definition, made of harmonics above the frequency set underneath. Start around 20-40 %.");
    knob (color, ParamID::eqHarmColor, "Color", "Which harmonics LOW, MID and HIGH add. Left = 2nd (octave: warm, full), "
          "right = more 3rd and 4th (brighter, more bite).");
    knob (airBand, ParamID::airBand, "Air Band", "Air Band turns up the top end that is there: a broad, boost-only high shelf "
          "(0..+15 dB, linear phase) from the frequency set underneath.");
    knob (airRegen, ParamID::air, "Air Regen", "Air Regen creates the top end that is missing, for example cut off by MP3 or AI codecs: "
          "new overtones above the frequency set underneath. 100 % = a natural continuation of the spectrum.");

    field (subNote, ParamID::subNote, "Highest note of the added sub (E1 - C3): the key or root note of the song.");
    field (lowHz, ParamID::eqHarmLowHz, "LOW works below about this frequency.");
    field (midHz, ParamID::eqHarmMidHz, "MID works around this frequency.");
    field (highHz, ParamID::eqHarmHighHz, "HIGH works above about this frequency.");
    field (airHz, ParamID::airBandHz, "Start of AIR BAND and AIR REGEN. Clearly audible: 10-20 kHz; 40 kHz is very subtle.");

    updateSound.setComponentID ("block");
    updateSound.setName ("updateSound");
    updateSound.setTooltip ("This project was saved with version 1.0 and still sounds the same: LOW, MID and HIGH are the old exciter "
                            "(their frequencies and COLOR have no effect) and CLEAN uses the old hearing model. "
                            "Click to use the sound of this version.");
    updateSound.onClick = [this] { useCurrentSound(); };
    addChildComponent (updateSound);

    timerCallback();
    startTimerHz (8);
}

void ResynthStrip::useCurrentSound()
{
    for (auto* id : { ParamID::enhMode, ParamID::earModel }) setValue (apvts, id, 1.0f);
}

void ResynthStrip::timerCallback()
{
    const bool on = isOn (apvts, ParamID::enhanceOn), current = isOn (apvts, ParamID::enhMode);
    for (auto* c : { &sub, &low, &mid, &high, &airBand, &airRegen, &subNote, &airHz }) c->setActive (on);
    for (auto* c : { &color, &lowHz, &midHz, &highHz }) c->setActive (on && current);
    updateSound.setVisible (! current || ! isOn (apvts, ParamID::earModel));
}

void ResynthStrip::paint (juce::Graphics& g)
{
    drawPanel (g, getLocalBounds());
    g.setFont (boldFont (11.0f)); g.setColour (ClarityColours::text);
    g.drawText ("RESYNTH", 32, 6, 120, 20, juce::Justification::centredLeft);
}

void ResynthStrip::resized()
{
    power.setBounds (4, 2, 28, 28);
    updateSound.setBounds (getWidth() - 218, 5, 210, 22);

    struct Cell { Control& knob; Control* field; };
    const Cell cells[] { { sub, &subNote }, { low, &lowHz }, { mid, &midHz }, { high, &highHz }, { color, nullptr }, { airBand, nullptr }, { airRegen, nullptr } };
    auto area = getLocalBounds().reduced (8, 6).withTrimmedTop (22);
    const int width = area.getWidth() / (int) std::size (cells), fieldWidth = 64;
    for (const auto& cell : cells)
    {
        auto r = area.removeFromLeft (width);
        cell.knob.label.setBounds (r.removeFromTop (16));
        const auto f = r.removeFromBottom (19);
        if (cell.field != nullptr) cell.field->slider.setBounds (f.withSizeKeepingCentre (fieldWidth, 18));
        cell.knob.slider.setBounds (r);
    }
    // one frequency for both AIR knobs: the field spans the two
    const auto a = airBand.slider.getBounds(), b = airRegen.slider.getBounds();
    airHz.slider.setBounds (a.getCentreX() - fieldWidth / 2, a.getBottom() + 1, b.getCentreX() - a.getCentreX() + fieldWidth, 18);
}
