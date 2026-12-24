// MOTION page: four columns, one per band.
#include "MotionPanel.h"

using namespace ClarityColours;
using namespace ui;

static const char* const bandNames[4] = { "LOW", "LOW-MID", "HIGH-MID", "HIGH" };

MotionPanel::MotionPanel (ClarityAudioProcessor& p) : proc (p)
{
    auto& apvts = proc.apvts;
    for (int i = 0; i < 4; ++i)
    {
        auto& band = bands[(size_t) i];
        attach (*this, apvts, band.power, ParamID::bOn (i), "power", "This band's motion on/off (off = the band passes untouched)");
        auto knob = [&] (Control& c, const juce::String& id, const char* name, const char* tip) { attach (*this, apvts, c, id, name, Style::knob, 64, tip); };
        knob (band.motion, ParamID::bMotion (i), "Motion", "How much phase and level of this band drift, slowly and at random like analog gear.");
        knob (band.spread, ParamID::bSpread (i), "Spread", "How differently left and right drift: more = wider and more alive.");
        knob (band.lean, ParamID::bLean (i), "Lean", "Moves this band to the left or to the right.");
        knob (band.level, ParamID::bLevel (i), "Level", "Level of this band, used by this project. For new work use OUTPUT in SHAPER.");
        band.level.setVisible (false);
    }
    for (int i = 0; i < 3; ++i)
        attach (*this, apvts, splits[(size_t) i], ParamID::xover (i), juce::String (bandNames[i]) + " | " + bandNames[i + 1], Style::row, 62,
                "Frequency at which these two bands are split.");
    attach (*this, apvts, rate, ParamID::motionRate, "Rate", Style::row, 62, "Speed of the drift in all bands.");
}

void MotionPanel::visibilityChanged()
{
    if (! isVisible()) { stopTimer(); return; }
    refresh();
    startTimerHz (20);
}

void MotionPanel::timerCallback()
{
    for (int i = 0; i < 4; ++i)
        for (int ch = 0; ch < 2; ++ch) bands[(size_t) i].drift[(size_t) ch] = proc.getChain().getDrift (i, ch);
    for (auto& band : bands) repaint (band.meter);
    refresh();
}

void MotionPanel::refresh()
{
    const bool sectionOn = isOn (proc.apvts, ParamID::motionOn);
    bool levelUsed = false, changed = false;
    for (int i = 0; i < 4; ++i)
    {
        auto& band = bands[(size_t) i];
        const bool active = sectionOn && isOn (proc.apvts, ParamID::bOn (i));
        changed |= active != band.active;
        band.active = active;
        setActive (band.power, sectionOn);
        for (auto* c : { &band.motion, &band.spread, &band.lean, &band.level }) c->setActive (active);
        levelUsed |= neededByOldProject (proc.apvts, ParamID::bLevel (i), band.level);
    }
    for (auto* c : { &splits[0], &splits[1], &splits[2], &rate }) c->setActive (sectionOn);
    if (levelUsed != showLevel)
    {
        showLevel = levelUsed;
        for (auto& band : bands) band.level.setVisible (showLevel);
        resized();
    }
    if (changed) repaint();
}

void MotionPanel::paint (juce::Graphics& g)
{
    drawPanel (g, getLocalBounds());
    for (size_t i = 0; i < bands.size(); ++i)
    {
        const auto& band = bands[i];
        const auto colour = bandColours[i].withAlpha (band.active ? 1.0f : 0.3f);
        const auto area = band.area.toFloat();
        g.setColour (bg.withAlpha (band.active ? 0.35f : 0.15f)); g.fillRoundedRectangle (area, 6.0f);
        g.setColour (colour); g.fillRoundedRectangle (area.withHeight (3.0f), 1.5f);
        g.setFont (boldFont (12.0f));
        g.drawText (bandNames[i], area.withHeight (28).translated (30, 3), juce::Justification::centredLeft);

        // drift of the left (top) and right (bottom) channel around the centre
        const auto m = band.meter.toFloat();
        g.setColour (panelLine);
        g.drawHorizontalLine ((int) m.getCentreY(), m.getX(), m.getRight());
        g.drawVerticalLine ((int) m.getCentreX(), m.getY(), m.getBottom());
        g.setFont (plainFont (10.0f));
        for (int ch = 0; ch < 2; ++ch)
        {
            const float x = m.getCentreX() + std::clamp (band.drift[(size_t) ch], -1.0f, 1.0f) * m.getWidth() * 0.45f;
            const float y = m.getY() + m.getHeight() * (ch == 0 ? 0.25f : 0.75f);
            g.setColour (colour.withMultipliedAlpha (ch == 0 ? 1.0f : 0.6f)); g.fillEllipse (x - 4, y - 4, 8, 8);
            g.setColour (textDim); g.drawText (ch == 0 ? "L" : "R", juce::Rectangle<float> (m.getX(), y - 7, 12, 14), juce::Justification::centredLeft);
        }
    }
}

void MotionPanel::resized()
{
    auto r = getLocalBounds().reduced (12);
    auto top = r.removeFromTop (44);
    const int width = r.getWidth() / 4;
    for (auto* c : { &splits[0], &splits[1], &splits[2], &rate })
    {
        auto cell = top.removeFromLeft (width).reduced (4, 0);
        c->label.setBounds (cell.removeFromTop (16));
        c->slider.setBounds (cell.removeFromTop (26));
    }
    r.removeFromTop (8);
    for (auto& band : bands)
    {
        band.area = r.removeFromLeft (width).reduced (4, 0);
        auto col = band.area;
        band.power.setBounds (col.getX() + 2, col.getY() + 3, 28, 28);
        col.removeFromTop (36);
        band.meter = col.removeFromTop (30).reduced (14, 0);
        col.removeFromTop (8);
        const int height = col.getHeight() / (showLevel ? 4 : 3);
        for (auto* c : { &band.motion, &band.spread, &band.lean, &band.level })
        {
            if (c == &band.level && ! showLevel) break;
            auto cell = col.removeFromTop (height).withTrimmedBottom (8);
            c->label.setBounds (cell.removeFromTop (15));
            c->slider.setBounds (cell);
        }
    }
}
