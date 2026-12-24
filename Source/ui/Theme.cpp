// Draws knobs, sliders, buttons and menus.
#include "Theme.h"

using namespace ClarityColours;

ClarityLookAndFeel::ClarityLookAndFeel()
{
    setColour (juce::Slider::textBoxTextColourId, text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Label::textColourId, textDim);
    setColour (juce::TextButton::textColourOffId, text);
    setColour (juce::TextButton::textColourOnId, bg);
    setColour (juce::PopupMenu::backgroundColourId, panel);
    setColour (juce::PopupMenu::textColourId, text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, accent.withAlpha (0.25f));
    setColour (juce::PopupMenu::highlightedTextColourId, text);
}

juce::Font ClarityLookAndFeel::getLabelFont (juce::Label&) { return juce::Font (juce::FontOptions (12.5f)); }

void ClarityLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& b)
{
    const auto r = juce::Rectangle<int> (w, h).toFloat().reduced (0.5f);
    g.setColour (b.findColour (juce::ComboBox::backgroundColourId)); g.fillRoundedRectangle (r, 5.0f);
    g.setColour (b.findColour (juce::ComboBox::outlineColourId)); g.drawRoundedRectangle (r, 5.0f, 1.0f);
    const float x = (float) w - 11.0f, y = (float) h * 0.5f;
    juce::Path p; p.startNewSubPath (x - 3.5f, y - 1.5f); p.lineTo (x, y + 2.0f); p.lineTo (x + 3.5f, y - 1.5f);
    g.setColour (textDim); g.strokePath (p, juce::PathStrokeType (1.5f));
}

void ClarityLookAndFeel::positionComboBoxText (juce::ComboBox& b, juce::Label& l)
{
    l.setBounds (2, 1, b.getWidth() - 19, b.getHeight() - 2);
    l.setBorderSize (juce::BorderSize<int> (0, 4, 0, 0));
    l.setFont (juce::Font (juce::FontOptions (11.5f)));
}

void ClarityLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                           float start, float end, juce::Slider&)
{
    auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4.0f);
    const float size = std::min (b.getWidth(), b.getHeight());
    b = b.withSizeKeepingCentre (size, size);
    const float r = size * 0.5f, cx = b.getCentreX(), cy = b.getCentreY();
    const float thick = std::max (3.0f, size * 0.06f);
    const float angle = start + pos * (end - start);

    juce::Path track; track.addCentredArc (cx, cy, r - thick, r - thick, 0.0f, start, end, true);
    g.setColour (panelLine); g.strokePath (track, juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    juce::Path val; val.addCentredArc (cx, cy, r - thick, r - thick, 0.0f, start, angle, true);
    g.setGradientFill (juce::ColourGradient (accent2, cx - r, cy + r, accent, cx + r, cy - r, false));
    g.strokePath (val, juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const float inner = r - thick * 2.4f;
    g.setColour (bg.brighter (0.06f)); g.fillEllipse (cx - inner, cy - inner, inner * 2, inner * 2);
    g.setColour (panelLine.brighter (0.2f)); g.drawEllipse (cx - inner, cy - inner, inner * 2, inner * 2, 1.0f);
    juce::Path tick; tick.addRoundedRectangle (-1.5f, -inner + 4.0f, 3.0f, inner * 0.45f, 1.5f);
    g.setColour (text); g.fillPath (tick, juce::AffineTransform::rotation (angle).translated (cx, cy));
}

void ClarityLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float,
                                           juce::Slider::SliderStyle, juce::Slider& s)
{
    if (s.isBar())   // small value field: drag it, the level fills it from the left
    {
        auto r = s.getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (panel.brighter (0.05f)); g.fillRoundedRectangle (r, 4.0f);
        {
            juce::Graphics::ScopedSaveState keep (g);
            g.reduceClipRegion (r.withRight (std::max (r.getX() + 1.0f, pos)).toNearestInt());
            g.setColour (accent.withAlpha (0.28f)); g.fillRoundedRectangle (r, 4.0f);
        }
        g.setColour (panelLine); g.drawRoundedRectangle (r, 4.0f, 1.0f);
        return;
    }
    const float cy = (float) y + (float) h * 0.5f;
    auto track = juce::Rectangle<float> ((float) x, cy - 2.0f, (float) w, 4.0f);
    g.setColour (panelLine); g.fillRoundedRectangle (track, 2.0f);
    // bipolar sliders fill from the centre
    const bool bipolar = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
    const float zeroX = bipolar ? (float) x + (float) w * (float) ((0.0 - s.getMinimum()) / (s.getMaximum() - s.getMinimum())) : (float) x;
    g.setColour (accent.withAlpha (0.85f));
    g.fillRoundedRectangle (juce::Rectangle<float> (std::min (zeroX, pos), cy - 2.0f, std::abs (pos - zeroX), 4.0f), 2.0f);
    g.setColour (text); g.fillEllipse (pos - 6.0f, cy - 6.0f, 12.0f, 12.0f);
    g.setColour (bg); g.fillEllipse (pos - 2.5f, cy - 2.5f, 5.0f, 5.0f);
}

void ClarityLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const bool on = b.getToggleState();
    const juce::String look = b.getProperties()["look"].toString();   // "switch", "fold", "power"
    if (look == "power")   // on/off dot in front of a name; the hit area is the whole button
    {
        const bool lit = (bool) b.getProperties()["onAccent"];         // sits on a selected (accent) tab
        const auto col = lit ? bg : accent;
        auto d = r.withSizeKeepingCentre (11.0f, 11.0f);
        if (over) { g.setColour (col.withAlpha (0.25f)); g.fillEllipse (d.expanded (4.0f)); }
        g.setColour (on ? col : (lit ? bg.withAlpha (0.55f) : textDim));
        if (on) g.fillEllipse (d); else g.drawEllipse (d.reduced (1.0f), 2.0f);
        return;
    }
    if (look == "text")    // clickable text, right aligned
    {
        g.setFont (juce::Font (juce::FontOptions (10.5f))); g.setColour (over ? accent : textDim);
        g.drawText (b.getButtonText(), r, juce::Justification::centredRight);
        return;
    }
    if (look == "switch" || look == "fold")
    {
        const auto info = b.getProperties()["info"].toString();
        auto t = r;
        if (look == "switch")
        {
            auto sw = t.removeFromLeft (26.0f).withSizeKeepingCentre (26.0f, 14.0f);
            g.setColour (on ? accent : panelLine.brighter (over ? 0.25f : 0.1f)); g.fillRoundedRectangle (sw, 7.0f);
            g.setColour (on ? bg : textDim);
            g.fillEllipse (on ? sw.getRight() - 12.0f : sw.getX() + 2.0f, sw.getY() + 2.0f, 10.0f, 10.0f);
        }
        else
        {
            auto a = t.removeFromLeft (10.0f).withSizeKeepingCentre (8.0f, 8.0f);
            juce::Path p;
            if (on) p.addTriangle (a.getX(), a.getY() + 1.5f, a.getRight(), a.getY() + 1.5f, a.getCentreX(), a.getBottom() - 1.0f);
            else    p.addTriangle (a.getX() + 1.5f, a.getY(), a.getRight() - 1.0f, a.getCentreY(), a.getX() + 1.5f, a.getBottom());
            g.setColour (over ? text : textDim); g.fillPath (p);
        }
        t.removeFromLeft (6.0f);
        const juce::Font f (juce::FontOptions (11.0f, juce::Font::bold));
        g.setFont (f); g.setColour (on || over || look == "fold" ? text : textDim);
        g.drawText (b.getButtonText(), t, juce::Justification::centredLeft);
        g.setFont (juce::Font (juce::FontOptions (10.5f))); g.setColour (textDim);
        g.drawText (info, t.withTrimmedLeft (juce::GlyphArrangement::getStringWidth (f, b.getButtonText()) + 6.0f), juce::Justification::centredRight);
        return;
    }
    juce::Colour fill = on ? (b.getComponentID() == "bypass" ? warn : b.getComponentID() == "block" ? accent.withAlpha (0.85f) : accent)
                           : panel.brighter (over ? 0.08f : 0.03f);
    g.setColour (fill); g.fillRoundedRectangle (r, 5.0f);
    g.setColour (on ? fill.brighter (0.2f) : panelLine); g.drawRoundedRectangle (r, 5.0f, 1.0f);
}

void ClarityLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    if (b.getProperties().contains ("look")) return;   // drawn with the background
    const bool small = b.getComponentID() == "block" || b.getProperties().contains ("tab");
    g.setFont (juce::Font (juce::FontOptions (small ? (b.getWidth() < 42 ? 9.5f : 11.0f) : 13.0f, juce::Font::bold)));
    g.setColour (b.getToggleState() ? bg : (b.getComponentID() == "block" ? textDim : text));
    // a tab with a power dot keeps its left end free
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().withTrimmedLeft ((int) b.getProperties()["inset"]), juce::Justification::centred, 1);
}
