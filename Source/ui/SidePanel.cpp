// LISTEN, CLEAN, ADVANCED and VOLUME on the right.
#include "SidePanel.h"

using namespace ClarityColours;
using namespace ui;

namespace
{
constexpr int margin = 14, labelWidth = 84;
constexpr int listenY = 10, cleanY = 76, volumeY = 551;  // top of each section

struct Entry { const char* id; const char* name; const char* tip; };

const Entry basicEntries[3] {
    { ParamID::detail, "Detail", "Sensitivity to fast fluctuations: higher also cleans short, small artifacts." },
    { ParamID::attack, "Attack", "How fast the cleaning reacts." },
    { ParamID::release, "Release", "How fast the cleaning lets go again." } };

const Entry advancedEntries[12] {
    { ParamID::mix, "Clean Mix", "Parallel cleaning: blends the uncleaned sound back in, only for CLEAN. For the whole plugin use Wet." },
    { ParamID::harmonic, "HPSS Harmonic", "How strictly steady tones are protected." },
    { ParamID::percussive, "HPSS Percussive", "How strictly hits are protected." },
    { ParamID::knee, "Mask Knee", "How softly the reduction sets in. Higher keeps more of the music." },
    { ParamID::transient, "Keep Punch", "Punch protection: lets the first moment of kicks, snares and other hits through uncleaned. 0 % = off." },
    { ParamID::resDepth, "Res Depth", "How far ringing resonances are lowered." },
    { ParamID::resSel, "Selectivity", "How narrow a resonance must be." },
    { ParamID::resThr, "Res Threshold", "How far a resonance must stand out." },
    { ParamID::range, "Range", "The most that CLEAN may lower anything." },
    { ParamID::bright, "Bright", "Gives back brightness that strong cleaning takes away: a high shelf above 6 kHz inside CLEAN." },
    { ParamID::masking, "Masking", "Psychoacoustic masking: only remove artifacts that are audible next to the music. "
      "0 % = clean everything (classic), 100 % = leave masked artifacts alone (more natural, less removal)." },
    { ParamID::holeFill, "Hole Fill", "Puts a little soft noise with the music's own tone back where CLEAN cuts deep, "
      "so strong cleaning leaves no holes or watery 'musical noise'. It never adds more than a fraction "
      "of what was removed. 0 % = off. Start around 20-40 % with strong settings." } };
}

SidePanel::SidePanel (ClarityAudioProcessor& p) : proc (p), declick (p)
{
    auto& apvts = proc.apvts;

    attach (*this, apvts, bypass, ParamID::bypass, "", "Plugin bypass (latency stays compensated). Switches Delta off.");
    attach (*this, apvts, delta, ParamID::delta, "", "Delta: hear only what CLEAN removes. Switches Bypass off.");
    attach (*this, apvts, match, ParamID::abMatch, "", "A/B Match: Bypass plays the original at the same loudness as the processed sound (BS.1770 short-term, "
            "+-12 dB), so you compare the sound and not the volume. The offset is measured while you listen to "
            "the processed sound and held while Bypass is on. Off = plain bypass.");
    bypass.setComponentID ("bypass");                    // drawn in red while on
    // Only one of the two: with both on, Delta would be lit without effect
    auto exclusive = [&apvts] (ParamButton& button, const char* otherId)
    {
        button.onClick = [&apvts, &button, otherId] { if (button.getToggleState() && isOn (apvts, otherId)) setValue (apvts, otherId, 0.0f); };
    };
    exclusive (bypass, ParamID::delta);
    exclusive (delta, ParamID::bypass);

    attach (*this, apvts, strength, ParamID::strength, "Strength", Style::knob, 70, "How much CLEAN removes.");
    auto row = [&] (Control& c, const Entry& e) { attach (*this, apvts, c, e.id, e.name, Style::row, 48, e.tip); };
    for (size_t i = 0; i < basic.size(); ++i) row (basic[i], basicEntries[i]);
    for (size_t i = 0; i < advanced.size(); ++i) row (advanced[i], advancedEntries[i]);
    advancedFold.getProperties().set ("look", "fold");
    advancedFold.setComponentID ("advanced");
    advancedFold.setClickingTogglesState (true);
    advancedFold.setTooltip ("Fine settings of CLEAN. Opening or closing never changes the sound.");
    advancedFold.setToggleState ((bool) apvts.state.getProperty ("uiAdvanced", false), juce::dontSendNotification);
    advancedFold.onClick = [this] { proc.apvts.state.setProperty ("uiAdvanced", advancedFold.getToggleState(), nullptr); layoutClean(); };
    addAndMakeVisible (advancedFold);
    addAndMakeVisible (declick);
    declick.onFold = [this] { layoutClean(); };

    attach (*this, apvts, autoGain, ParamID::autoGain, "block", "Auto gain: takes out the level change made by the processing (slow RMS match, +-12 dB). "
            "In and Out still work as set.");
    attach (*this, apvts, link, ParamID::ioLink, "block", "Volume link: turning In moves Out the opposite way (and vice versa), "
            "so you drive the plugin harder without getting louder.");
    row (input, { ParamID::input, "In", "Level going into the plugin." });
    row (output, { ParamID::output, "Out", "Level leaving the plugin." });
    row (wet, { ParamID::wet, "Wet", "How much of the processed sound you hear. 0 % = the original, 100 % = only the processed sound, between = parallel processing. "
                "The original has the level of In and is in time. BAND FILTER \"Linear Phase\" (QUALITY) mixes cleanest." });
    row (ceiling, { ParamID::clipCeil, "", "Highest level that leaves the plugin." });
    attach (*this, apvts, ceilingOn, ParamID::clipOn, "switch", "Peak protection at the very end: no peak leaves the plugin above this level (true peak).");
    linkVolumes (input, ParamID::input, ParamID::output);
    linkVolumes (output, ParamID::output, ParamID::input);

    timerCallback();
    startTimerHz (8);
}

// Works only while the user moves a slider. Automation and presets set both values themselves.
void SidePanel::linkVolumes (Control& moved, const char* movedId, const char* otherId)
{
    struct Drag { bool linked = false; float movedStart = 0.0f, otherStart = 0.0f; };
    auto drag = std::make_shared<Drag>();
    auto& apvts = proc.apvts;
    moved.slider.onDragStart = [&apvts, drag, movedId, otherId]
    {
        *drag = { isOn (apvts, ParamID::ioLink), value (apvts, movedId), value (apvts, otherId) };
        if (drag->linked) beginDrag (apvts, { otherId });
    };
    moved.slider.onValueChange = [&apvts, drag, &moved, otherId]
    {
        if (drag->linked) dragTo (apvts, otherId, drag->otherStart - ((float) moved.slider.getValue() - drag->movedStart));
    };
    moved.slider.onDragEnd = [&apvts, drag, otherId]
    {
        if (drag->linked) endDrag (apvts, { otherId });
        drag->linked = false;
    };
}

juce::String SidePanel::matchText() const
{
    if (! isOn (proc.apvts, ParamID::bypass) || ! isOn (proc.apvts, ParamID::abMatch)) return {};
    const float db = proc.abAppliedDb();
    return "A/B " + juce::String (db >= 0.0f ? "+" : "") + juce::String (db, 1) + " dB";
}

void SidePanel::timerCallback()
{
    const bool cleanOn = isOn (proc.apvts, ParamID::cleanOn);
    strength.setActive (cleanOn);
    for (auto& c : basic) c.setActive (cleanOn);
    for (auto& c : advanced) c.setActive (cleanOn);
    setActive (delta, cleanOn);
    ceiling.setActive (isOn (proc.apvts, ParamID::clipOn));

    int changed = 0;
    for (auto& e : advancedEntries) if (! isDefault (proc.apvts, e.id)) ++changed;
    if (advancedFold.getProperties().set ("info", changed == 0 ? juce::String ("all default") : juce::String (changed) + " changed")) advancedFold.repaint();

    const auto text = matchText();
    if (text != shownMatch) { shownMatch = text; repaint (0, listenY, getWidth(), 14); }
}

void SidePanel::paint (juce::Graphics& g)
{
    drawPanel (g, getLocalBounds());
    g.setFont (boldFont (11.0f));
    const float right = (float) getWidth() - margin;
    auto heading = [&] (const juce::String& title, int y, const juce::String& info)
    {
        const float titleEnd = margin + juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), title) + 8.0f;
        const float infoWidth = info.isEmpty() ? 0.0f : juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), info) + 8.0f;
        g.setColour (textDim); g.drawText (title, margin, y, 200, 14, juce::Justification::left);
        g.setColour (panelLine); g.drawHorizontalLine (y + 7, titleEnd, right - infoWidth);
        g.setColour (accent); g.drawText (info, 0, y, (int) right, 14, juce::Justification::right);
    };
    heading ("LISTEN", listenY, shownMatch);
    heading ("CLEAN", cleanY, {});
    g.setColour (textDim); g.drawText ("VOLUME", margin, volumeY, 70, 24, juce::Justification::centredLeft);
}

void SidePanel::resized()
{
    const auto r = getLocalBounds().reduced (margin, 0);
    auto listen = r.withTop (listenY + 20).withHeight (30);
    const int width = (listen.getWidth() - 12) / 3;
    bypass.setBounds (listen.removeFromLeft (width)); listen.removeFromLeft (6);
    delta.setBounds (listen.removeFromLeft (width)); listen.removeFromLeft (6);
    match.setBounds (listen);

    auto volume = r.withTop (volumeY);
    auto buttons = volume.removeFromTop (26).withHeight (24).withTrimmedLeft (60);
    link.setBounds (buttons.removeFromRight (82));
    autoGain.setBounds (buttons.withTrimmedRight (6));
    input.placeRow (volume.removeFromTop (23), labelWidth);
    output.placeRow (volume.removeFromTop (23), labelWidth);
    wet.placeRow (volume.removeFromTop (23), labelWidth);
    auto last = volume.removeFromTop (24);
    ceilingOn.setBounds (last.removeFromLeft (labelWidth)); ceiling.slider.setBounds (last);
    layoutClean();
}

// With ADVANCED open Strength becomes a slider row, so everything fits.
void SidePanel::layoutClean()
{
    auto r = getLocalBounds().reduced (margin, 0).withTrimmedTop (cleanY + 20);
    const bool open = advancedFold.getToggleState();
    const auto style = open ? juce::Slider::LinearHorizontal : juce::Slider::RotaryHorizontalVerticalDrag;
    if (strength.slider.getSliderStyle() != style)
    {
        strength.slider.setSliderStyle (style);
        strength.slider.setTextBoxStyle (open ? juce::Slider::TextBoxRight : juce::Slider::TextBoxBelow, false, open ? 48 : 70, 16);
    }
    strength.label.setJustificationType (open ? juce::Justification::centredLeft : juce::Justification::centred);
    if (open) strength.placeRow (r.removeFromTop (24), labelWidth);
    else
    {
        auto big = r.removeFromTop (208);
        strength.label.setBounds (big.removeFromTop (16));
        strength.slider.setBounds (big.withSizeKeepingCentre (180, 190));
    }
    for (auto& c : basic) c.placeRow (r.removeFromTop (open ? 22 : 32), labelWidth);
    r.removeFromTop (open ? 2 : 12);
    advancedFold.setBounds (r.removeFromTop (open ? 24 : 26));
    for (auto& c : advanced)
    {
        c.setVisible (open);
        if (open) c.placeRow (r.removeFromTop (21), labelWidth);
    }
    declick.setBounds (r.removeFromTop (declick.wantedHeight()));
}
