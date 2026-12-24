// EQ row of the ANALYZER page.
#include "EqStrip.h"

using namespace ui;

EqStrip::EqStrip (ClarityAudioProcessor& p) : apvts (p.apvts)
{
    setInterceptsMouseClicks (false, true);
    setupSegment (*this, channels, {
        "The points on the spectrum edit the EQ of the mid (centre) signal: high pass - bell - low pass. Click a point = band on/off, drag = move (switches it on), mouse wheel on the bell = Q, double-click = reset.",
        "The points on the spectrum edit the EQ of the side (stereo) signal: high pass - bell - low pass. Click a point = band on/off, drag = move (switches it on), mouse wheel on the bell = Q, double-click = reset." },
        [this] (int c) { edit (c); });
    attach (*this, apvts, phase, ParamID::eqPhase, "Phase of the EQ, mid and side. Linear Phase: no phase shift, rings a little before a hit. Min Phase: never rings before a hit. "
            "Analog: Min Phase with gentle 12 dB/oct cuts. Mixed: Min Phase below the split, Linear Phase above. The latency is the same for all. LIVE always uses Min Phase.");
    attach (*this, apvts, split, ParamID::eqSplitHz, "SPLIT", Style::field, 0, "Mixed: bands below this frequency are Min Phase, bands above are Linear Phase");
    attach (*this, apvts, dynamic, ParamID::eq (0, "BellDyn"), "block", "Off = classic: the bell always works. On = the bell works only while its own frequency range is louder than THRESH; its gain is the most it can do.");
    attach (*this, apvts, autoTimes, ParamID::eq (0, "BellAuto"), "block", "Attack and release of the dynamic bell follow the music: short on hits, long on sustained sounds. Off = set them by hand.");
    attach (*this, apvts, threshold, ParamID::eq (0, "BellThr"), "THRESH", Style::field, 0, "Level in the range of the bell above which the dynamic bell works (0.75 dB per dB, up to the gain of the bell)");
    attach (*this, apvts, attack, ParamID::eq (0, "BellAtt"), "ATTACK", Style::field, 0, "How fast the dynamic bell comes in (AUTO off)");
    attach (*this, apvts, release, ParamID::eq (0, "BellRel"), "RELEASE", Style::field, 0, "How fast the dynamic bell goes back (AUTO off)");
    for (auto* c : { &split, &threshold, &attack, &release }) addAndMakeVisible (c->label);   // name above the value box
    edit (0);
}

void EqStrip::edit (int newChannel)
{
    showSegment (channels, newChannel);
    if (newChannel == channel) return;
    channel = newChannel;
    auto connect = [this] (auto& attachment, auto& component, const char* what)
    {
        const auto id = ParamID::eq (channel, what);
        attachment.reset();                              // detach first: attaching must not write one channel's value into the other
        component.setName (id);
        attachment = std::make_unique<std::decay_t<decltype (*attachment)>> (apvts, id, component);
    };
    connect (dynamic.attachment, dynamic, "BellDyn");
    connect (autoTimes.attachment, autoTimes, "BellAuto");
    connect (threshold.attachment, threshold.slider, "BellThr");
    connect (attack.attachment, attack.slider, "BellAtt");
    connect (release.attachment, release.slider, "BellRel");
    if (onTargetChanged) onTargetChanged();
}

void EqStrip::refresh (bool stereoActive)
{
    const bool live = isOn (apvts, ParamID::liveMode), bell = stereoActive && isOn (apvts, ParamID::eq (channel, "BellOn"));
    const bool moving = bell && dynamic.getToggleState();
    for (auto& b : channels) ui::setActive (b, stereoActive);
    ui::setActive (phase, stereoActive && ! live);
    split.setActive (stereoActive && ! live && phase.getSelectedItemIndex() == (int) clarity::EqPhase::Mixed);
    ui::setActive (dynamic, bell);
    ui::setActive (autoTimes, moving);
    threshold.setActive (moving);
    for (auto* c : { &attack, &release }) c->setActive (moving && ! autoTimes.getToggleState());
}

void EqStrip::resized()
{
    auto r = getLocalBounds();
    auto place = [] (Control& c, juce::Rectangle<int> cell) { c.label.setBounds (cell.removeFromTop (14)); c.slider.setBounds (cell.withTrimmedTop (1).withHeight (24)); c.label.setBounds (c.label.getBounds().translated (-4, 0)); };
    auto button = [&r] (juce::Component& c, int width) { c.setBounds (r.removeFromLeft (width).withTrimmedTop (15).withHeight (24).withTrimmedRight (6)); };
    button (channels[0], 68); button (channels[1], 72); button (phase, 104);
    const int cell = (r.getWidth() - 78 - 56) / 4;
    place (split, r.removeFromLeft (cell).withTrimmedRight (6));
    button (dynamic, 78);
    place (threshold, r.removeFromLeft (cell).withTrimmedRight (6));
    button (autoTimes, 56);
    place (attack, r.removeFromLeft (cell).withTrimmedRight (6));
    place (release, r.withTrimmedRight (6));
}
