// DE-CLICK block in the side panel.
#include "DeClickPanel.h"

using namespace ui;

DeClickPanel::DeClickPanel (ClarityAudioProcessor& p) : proc (p)
{
    attach (*this, proc.apvts, power, ParamID::declickOn, "switch",
            "De-Click on/off: removes short clicks and snaps. Its look-ahead (7.9 ms at 48 kHz) is always part of the latency.");
    attach (*this, proc.apvts, amount, ParamID::declickAmt, "Amount", Style::row, 48,
            "How far a click is pulled down towards the level around it. 100 % = down to the threshold. "
            "Only the part above 2.5 kHz of the click itself is lowered.");
    attach (*this, proc.apvts, sensitivity, ParamID::declickSens, "Sensitivity", Style::row, 48,
            "Higher finds smaller clicks. A click must be at least about 4x (100 %) to 12x (0 %) louder than the high "
            "frequencies just before it, and last 3 ms or less. Hi-hats and longer consonants are left alone.");
    for (auto* c : { &amount, &sensitivity }) c->setVisible (false);
    timerCallback();
    startTimerHz (10);
}

void DeClickPanel::timerCallback()
{
    const bool on = isOn (proc.apvts, ParamID::declickOn);
    const juce::String info = on ? juce::String (std::max (0, proc.declickCount())) + " fixed" : juce::String ("OFF");
    if (power.getProperties().set ("info", info)) power.repaint();   // set() returns true if the text is new
    if (on == isUnfolded) return;
    isUnfolded = on;
    for (auto* c : { &amount, &sensitivity }) c->setVisible (on);
    if (onFold) onFold();
}

void DeClickPanel::resized()
{
    auto r = getLocalBounds();
    power.setBounds (r.removeFromTop (26));
    for (auto* c : { &amount, &sensitivity }) c->placeRow (r.removeFromTop (23), 84);
}
