// Popup of the QUALITY button.
#include "QualityPopup.h"

using namespace ClarityColours;
using namespace ui;

QualityPopup::QualityPopup (ClarityAudioProcessor& p) : apvts (p.apvts)
{
    struct Row { ChoiceBox& box; const char* id; const char* name; const char* tip; };
    const Row rows[] {
        { resolution, ParamID::resolution, "RESOLUTION", "Standard: one 2048-pt STFT. Multi: 4096 below 2 kHz (finer bass) + 1024 above (less pre-echo)." },
        { osLive, ParamID::osLive, "OS LIVE", "Oversampling while playing (Resynth, Motion, Shaper). Follows the project sample rate: "
          "Mid = 2x at 44.1/48 kHz, off from 88.2 kHz. HQ = 4x at 44.1/48 kHz, 2x at 88.2/96 kHz, off at 176.4/192 kHz. Latency is the same for every setting." },
        { osRender, ParamID::osRender, "OS RENDER", "Oversampling used automatically when the host renders / bounces offline (Off / Mid / HQ, follows the sample rate)." },
        { filter, ParamID::xMode, "BAND FILTER", "Band filters (global, Motion + Shaper). Min Phase: LR 24 dB IIR, no pre-ringing. Analog: LR 12 dB, soft overlap. "
          "Mixed: min phase below the split, linear phase above. Linear Phase: no phase shift, short symmetric ringing. "
          "Low Pre-Ring: Linear Phase magnitudes with a min-phase-like phase in the bass - no pre-ringing in the low bands." },
        { slope, ParamID::xSlope, "LIN. SLOPE", "Characteristic of the linear-phase crossovers" } };
    for (size_t i = 0; i < names.size(); ++i)
    {
        attach (*this, apvts, rows[i].box, rows[i].id, rows[i].tip);
        names[i].setText (rows[i].name, juce::dontSendNotification);
        addAndMakeVisible (names[i]);
    }
    attach (*this, apvts, mixedSplit, ParamID::xMixHz, "MIXED SPLIT", Style::row, 58, "Mixed: crossovers below this frequency are minimum phase, above linear phase");
}

void QualityPopup::setBox (juce::Point<int> topLeft) { box.setPosition (topLeft); resized(); }
void QualityPopup::mouseDown (const juce::MouseEvent& e) { if (! box.contains (e.getPosition())) setVisible (false); }

void QualityPopup::visibilityChanged()
{
    if (! isVisible()) { stopTimer(); return; }
    toFront (false);
    timerCallback();
    startTimerHz (6);
}

void QualityPopup::timerCallback()
{
    const bool free = ! isOn (apvts, ParamID::liveMode);                       // LIVE fixes all of it
    const int filterMode = juce::roundToInt (value (apvts, ParamID::xMode));   // 2 = Mixed; from 2 on a linear-phase part exists
    const bool active[5] { free, free, free, free, free && filterMode >= 2 };
    juce::Component* boxes[5] { &resolution, &osLive, &osRender, &filter, &slope };
    for (size_t i = 0; i < names.size(); ++i) { setActive (*boxes[i], active[i]); setActive (names[i], active[i]); }
    mixedSplit.setActive (free && filterMode == 2);
}

void QualityPopup::resized()
{
    auto r = box.reduced (10, 12);
    juce::Component* boxes[5] { &resolution, &osLive, &osRender, &filter, &slope };
    for (size_t i = 0; i < names.size(); ++i)
    {
        auto row = r.removeFromTop (32).withHeight (26);
        names[i].setBounds (row.removeFromLeft (94));
        boxes[i]->setBounds (row);
    }
    mixedSplit.placeRow (r.removeFromTop (26).translated (4, 0).withTrimmedRight (4), 90);
}

void QualityPopup::paint (juce::Graphics& g)
{
    const auto b = box.toFloat();
    g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (b.translated (0.0f, 3.0f).expanded (2.0f), 9.0f);
    g.setColour (panel.brighter (0.05f)); g.fillRoundedRectangle (b, 8.0f);
    g.setColour (accent.withAlpha (0.6f)); g.drawRoundedRectangle (b.reduced (0.5f), 8.0f, 1.0f);
}
