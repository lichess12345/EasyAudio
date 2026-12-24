#include "PluginEditor.h"
#include <cmath>

using namespace ClarityColours;

static constexpr float kMinHz = 20.0f, kMaxHz = 20000.0f;

//==============================================================================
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

//==============================================================================
ReductionGraph::ReductionGraph (ClarityAudioProcessor& p) : proc (p)
{
    red.fill (0.0f); peak.fill (0.0f);
    setMouseCursor (juce::MouseCursor::CrosshairCursor);
    startTimerHz (30);
}

void ReductionGraph::resized() { plot = getLocalBounds().toFloat().reduced (36.0f, 18.0f).withTrimmedBottom (6.0f); }

float ReductionGraph::xForHz (float hz) const
{
    const float t = std::log (std::clamp (hz, kMinHz, kMaxHz) / kMinHz) / std::log (kMaxHz / kMinHz);
    return plot.getX() + t * plot.getWidth();
}
float ReductionGraph::hzForX (float x) const
{
    const float t = std::clamp ((x - plot.getX()) / plot.getWidth(), 0.0f, 1.0f);
    return kMinHz * std::pow (kMaxHz / kMinHz, t);
}
// upper 28% = band-weight zone, below = reduction (0 .. -range)
float ReductionGraph::yForRed (float db) const
{
    const float range = proc.apvts.getRawParameterValue (ParamID::range)->load();
    const float y0 = plot.getY() + plot.getHeight() * 0.28f;
    return y0 + std::clamp (db / range, -0.05f, 1.0f) * (plot.getBottom() - y0);
}
float ReductionGraph::yForWeight (float factor) const
{
    const float y0 = plot.getY() + plot.getHeight() * 0.28f;
    return y0 - std::clamp (factor, 0.0f, 2.0f) * 0.5f * (y0 - plot.getY() - 6.0f);
}
float ReductionGraph::weightForY (float y) const
{
    const float y0 = plot.getY() + plot.getHeight() * 0.28f;
    return std::clamp ((y0 - y) / (0.5f * (y0 - plot.getY() - 6.0f)), 0.0f, 2.0f);
}

juce::Point<float> ReductionGraph::nodePos (int i) const
{
    const float hz  = proc.apvts.getRawParameterValue (ParamID::nodeFreq (i))->load();
    const float amt = proc.apvts.getRawParameterValue (ParamID::nodeAmt (i))->load();
    return { xForHz (hz), yForWeight (1.0f + amt) };
}

int ReductionGraph::hitNode (juce::Point<float> pt) const
{
    for (int i = 0; i < 4; ++i)
        if (nodePos (i).getDistanceFrom (pt) < 10.0f) return i;
    return -1;
}

void ReductionGraph::timerCallback()
{
    const int version = proc.displayVersion();
    const bool fresh = version != lastVersion;
    lastVersion = version;

    for (int i = 0; i < numPts; ++i)
    {
        // sample the (interpolated) reduction across the display cell, keep the deepest cut
        float r = 0.0f;
        for (int k = 0; k <= 4; ++k)
        {
            const float f = kMinHz * std::pow (kMaxHz / kMinHz, ((float) i + (float) k * 0.25f) / numPts);
            r = std::max (r, proc.reductionAt (f));
        }
        if (! fresh) r = red[(size_t) i] * 0.9f;            // fade when audio stops
        red[(size_t) i]  = r > red[(size_t) i] ? r : red[(size_t) i] * 0.6f + r * 0.4f;
        peak[(size_t) i] = std::max (red[(size_t) i], peak[(size_t) i] - 0.25f);
    }
    specSettings.fftOrder = 13; specSettings.smoothOct = -1.0f; specSettings.slopeDb = 4.5f; specSettings.avgMs = 250.0f;
    spectrum.update (proc.getCapture(), 0, specSettings, 1.0f / 30.0f);

    const float m = proc.maxReductionDb();
    shownMax = m > shownMax ? m : shownMax * 0.95f + m * 0.05f;
    repaint();
}

void ReductionGraph::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    g.setColour (panel); g.fillRoundedRectangle (area, 8.0f);
    g.setColour (panelLine); g.drawRoundedRectangle (area.reduced (0.5f), 8.0f, 1.0f);

    const float range = proc.apvts.getRawParameterValue (ParamID::range)->load();
    const float y0 = yForRed (0.0f);
    g.setFont (juce::Font (juce::FontOptions (11.0f)));

    // weight zone tint
    g.setColour (bg.withAlpha (0.35f));
    g.fillRect (juce::Rectangle<float> (plot.getX(), plot.getY(), plot.getWidth(), y0 - plot.getY()));

    // frequency grid
    for (float f : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f, 20000.0f })
    {
        const float x = xForHz (f);
        g.setColour (grid); g.drawVerticalLine ((int) x, plot.getY(), plot.getBottom());
        g.setColour (textDim);
        const juce::String lbl = f >= 1000.0f ? juce::String ((int) (f / 1000.0f)) + "k" : juce::String ((int) f);
        g.drawText (lbl, juce::Rectangle<float> (x - 20, plot.getBottom() + 2, 40, 14), juce::Justification::centred);
    }
    // dB grid
    for (int i = 0; i <= 4; ++i)
    {
        const float db = range * (float) i / 4.0f;
        const float y = yForRed (db);
        g.setColour (i == 0 ? panelLine.brighter (0.5f) : grid);
        g.drawHorizontalLine ((int) y, plot.getX(), plot.getRight());
        g.setColour (textDim);
        g.drawText (i == 0 ? "0" : "-" + juce::String (db, db < 10 ? 1 : 0), juce::Rectangle<float> (2, y - 7, 30, 14), juce::Justification::centredRight);
    }
    g.setColour (textDim);
    g.drawText ("WEIGHT", juce::Rectangle<float> (plot.getX() + 6, plot.getY() + 2, 80, 14), juce::Justification::left);

    // input spectrum (subtle): 8192-pt Blackman-Harris, 1/6 oct, 4.5 dB/oct slope
    {
        juce::Path sp;
        const auto& c = spectrum.curveDb();
        sp.startNewSubPath (plot.getX(), plot.getBottom());
        for (int i = 0; i < spectrum.size(); ++i)
        {
            const float t = std::clamp ((c[(size_t) i] + 84.0f) / 90.0f, 0.0f, 1.0f);
            sp.lineTo (xForHz (spectrum.hzAt (i)), plot.getBottom() - t * (plot.getBottom() - y0));
        }
        sp.lineTo (plot.getRight(), plot.getBottom()); sp.closeSubPath();
        g.setColour (text.withAlpha (0.07f)); g.fillPath (sp);
    }

    // band-weight curve
    {
        clarity::EngineParams p = proc.currentParams();
        juce::Path wp;
        for (int i = 0; i <= 200; ++i)
        {
            const float hz = kMinHz * std::pow (kMaxHz / kMinHz, (float) i / 200.0f);
            const float y = yForWeight (clarity::SpectralEngine::bandWeight (hz, p));
            if (i == 0) wp.startNewSubPath (xForHz (hz), y); else wp.lineTo (xForHz (hz), y);
        }
        g.setColour (accent2.withAlpha (0.7f)); g.strokePath (wp, juce::PathStrokeType (1.5f));
    }

    // peak hold + live reduction
    auto curve = [&] (const std::array<float, numPts>& v, bool close)
    {
        juce::Path pth;
        for (int i = 0; i < numPts; ++i)
        {
            const float x = plot.getX() + plot.getWidth() * ((float) i + 0.5f) / numPts;
            const float y = yForRed (v[(size_t) i]);
            if (i == 0) pth.startNewSubPath (x, close ? y0 : y), pth.lineTo (x, y); else pth.lineTo (x, y);
        }
        if (close) { pth.lineTo (plot.getRight(), y0); pth.closeSubPath(); }
        return pth;
    };
    g.setColour (accent.withAlpha (0.25f)); g.strokePath (curve (peak, false), juce::PathStrokeType (1.0f));
    auto fillPath = curve (red, true);
    g.setGradientFill (juce::ColourGradient (accent.withAlpha (0.05f), 0, y0, accent.withAlpha (0.35f), 0, plot.getBottom(), false));
    g.fillPath (fillPath);
    g.setColour (accent); g.strokePath (curve (red, false), juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // nodes
    for (int i = 0; i < 4; ++i)
    {
        const auto pt = nodePos (i);
        const float rad = (i == dragNode || i == hoverNode) ? 8.0f : 6.0f;
        g.setColour (nodeColours[(size_t) i].withAlpha (0.25f)); g.fillEllipse (pt.x - rad - 4, pt.y - rad - 4, (rad + 4) * 2, (rad + 4) * 2);
        g.setColour (nodeColours[(size_t) i]); g.fillEllipse (pt.x - rad, pt.y - rad, rad * 2, rad * 2);
        g.setColour (bg); g.drawEllipse (pt.x - rad, pt.y - rad, rad * 2, rad * 2, 1.5f);
    }
    if (const int n = dragNode >= 0 ? dragNode : hoverNode; n >= 0)
    {
        const float hz = proc.apvts.getRawParameterValue (ParamID::nodeFreq (n))->load();
        const float amt = proc.apvts.getRawParameterValue (ParamID::nodeAmt (n))->load();
        const auto pt = nodePos (n);
        const juce::String s = (hz >= 1000 ? juce::String (hz / 1000.0f, 2) + " kHz" : juce::String ((int) hz) + " Hz")
                               + "   " + (amt >= 0 ? "+" : "") + juce::String (juce::roundToInt (amt * 100)) + " %";
        auto box = juce::Rectangle<float> (pt.x + 12, pt.y - 22, 120, 18);
        if (box.getRight() > plot.getRight()) box.setX (pt.x - 132);
        g.setColour (bg.withAlpha (0.9f)); g.fillRoundedRectangle (box, 4.0f);
        g.setColour (text); g.drawText (s, box, juce::Justification::centred);
    }

    // header readout
    g.setFont (juce::Font (juce::FontOptions (12.0f, juce::Font::bold)));
    g.setColour (accent);
    g.drawText ("REDUCTION  MAX -" + juce::String (shownMax, 1) + " dB",
                juce::Rectangle<float> (plot.getRight() - 220, plot.getY() + 2, 216, 14), juce::Justification::right);
}

void ReductionGraph::mouseMove (const juce::MouseEvent& e)
{
    const int h = hitNode (e.position);
    if (h != hoverNode) { hoverNode = h; repaint(); }
    setMouseCursor (h >= 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::CrosshairCursor);
}
void ReductionGraph::mouseExit (const juce::MouseEvent&) { hoverNode = -1; repaint(); }

void ReductionGraph::mouseDown (const juce::MouseEvent& e)
{
    dragNode = hitNode (e.position);
    if (dragNode >= 0)
    {
        proc.apvts.getParameter (ParamID::nodeFreq (dragNode))->beginChangeGesture();
        proc.apvts.getParameter (ParamID::nodeAmt (dragNode))->beginChangeGesture();
    }
}

void ReductionGraph::mouseDrag (const juce::MouseEvent& e)
{
    if (dragNode < 0) return;
    auto* f = proc.apvts.getParameter (ParamID::nodeFreq (dragNode));
    auto* a = proc.apvts.getParameter (ParamID::nodeAmt (dragNode));
    f->setValueNotifyingHost (f->convertTo0to1 (hzForX (e.position.x)));
    a->setValueNotifyingHost (a->convertTo0to1 (weightForY (e.position.y) - 1.0f));
    repaint();
}

void ReductionGraph::mouseUp (const juce::MouseEvent&)
{
    if (dragNode >= 0)
    {
        proc.apvts.getParameter (ParamID::nodeFreq (dragNode))->endChangeGesture();
        proc.apvts.getParameter (ParamID::nodeAmt (dragNode))->endChangeGesture();
    }
    dragNode = -1;
}

void ReductionGraph::mouseDoubleClick (const juce::MouseEvent& e)
{
    const int n = hitNode (e.position);
    if (n < 0) return;
    auto* a = proc.apvts.getParameter (ParamID::nodeAmt (n));
    a->beginChangeGesture(); a->setValueNotifyingHost (a->convertTo0to1 (0.0f)); a->endChangeGesture();
}

void ReductionGraph::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const int n = hitNode (e.position);
    if (n < 0) return;
    auto* a = proc.apvts.getParameter (ParamID::nodeAmt (n));
    const float cur = a->convertFrom0to1 (a->getValue());
    a->beginChangeGesture();
    a->setValueNotifyingHost (a->convertTo0to1 (std::clamp (cur + w.deltaY * 0.25f, -1.0f, 1.0f)));
    a->endChangeGesture();
}

//==============================================================================
ClarityMainView::ClarityMainView (ClarityAudioProcessor& p) : proc (p), graph (p), motionPanel (p), shaperPanel (p), declick (p), analyzer (p), meters (p), bandFilter (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (graph);
    addChildComponent (motionPanel);
    addChildComponent (shaperPanel);
    addAndMakeVisible (declick);
    addChildComponent (analyzer);
    addAndMakeVisible (meters);
    for (auto* t : { &tabClean, &tabMotion, &tabShaper, &tabAnalyzer })
    {
        t->setClickingTogglesState (true); t->setRadioGroupId (77); addAndMakeVisible (*t);
        t->getProperties().set ("tab", true);
    }
    tabClean.setToggleState (true, juce::dontSendNotification);
    tabMotion.setComponentID ("tabMotion");
    tabAnalyzer.setComponentID ("tabAnalyzer");
    tabClean.onClick    = [this] { if (tabClean.getToggleState()) showTab (0); };
    tabMotion.onClick   = [this] { if (tabMotion.getToggleState()) showTab (1); };
    tabShaper.onClick   = [this] { if (tabShaper.getToggleState()) showTab (2); };
    tabAnalyzer.onClick = [this] { if (tabAnalyzer.getToggleState()) showTab (3); };
    tabShaper.setComponentID ("tabShaper");

    auto setupBox = [this] (juce::ComboBox& b, juce::Label& l, const juce::String& name, const char* id,
                            std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>& att, const juce::String& tip)
    {
        if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id)))
            b.addItemList (c->choices, 1);
        b.setColour (juce::ComboBox::backgroundColourId, ClarityColours::panel.brighter (0.05f));
        b.setColour (juce::ComboBox::outlineColourId, ClarityColours::panelLine);
        b.setColour (juce::ComboBox::textColourId, ClarityColours::text);
        b.setTooltip (tip);
        l.setText (name, juce::dontSendNotification);
        l.setFont (juce::Font (juce::FontOptions (10.0f)));
        l.setJustificationType (juce::Justification::centredLeft);
        quality.addAndMakeVisible (b); quality.addAndMakeVisible (l);
        att = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, id, b);
    };
    setupBox (resBox, resL, "RESOLUTION", ParamID::resolution, resAtt,
              "Standard: one 2048-pt STFT. Multi: 4096 below 2 kHz (finer bass) + 1024 above (less pre-echo).");
    setupBox (osLiveBox, osLiveL, "OS LIVE", ParamID::osLive, osLiveAtt, "Oversampling while playing (Resynth, Motion, Shaper). Follows the project sample rate: "
              "Mid = 2x at 44.1/48 kHz, off from 88.2 kHz. HQ = 4x at 44.1/48 kHz, 2x at 88.2/96 kHz, off at 176.4/192 kHz. Latency is the same for every setting.");
    setupBox (osRenderBox, osRenderL, "OS RENDER", ParamID::osRender, osRenderAtt, "Oversampling used automatically when the host renders / bounces offline (Off / Mid / HQ, follows the sample rate).");
    qualityBtn.getProperties().set ("tab", true);
    qualityBtn.setComponentID ("quality");
    qualityBtn.setTooltip ("Resolution of CLEAN, oversampling and the band filter of MOTION and SHAPER. LIVE fixes these settings.");
    qualityBtn.onClick = [this] { quality.setVisible (! quality.isVisible()); if (quality.isVisible()) quality.toFront (false); };
    quality.onClose = [this] { quality.setVisible (false); };
    quality.addAndMakeVisible (bandFilter);
    addAndMakeVisible (qualityBtn);
    addChildComponent (quality);

    for (auto* b : { &prevBtn, &nextBtn, &presetBtn, &saveBtn }) addAndMakeVisible (*b);
    prevBtn.onClick = [this] { const int n = proc.getNumPrograms(); proc.setCurrentProgram ((proc.getCurrentProgram() + n - 1) % n); };
    nextBtn.onClick = [this] { const int n = proc.getNumPrograms(); proc.setCurrentProgram ((proc.getCurrentProgram() + 1) % n); };
    presetBtn.onClick = [this] { showPresetMenu(); };
    saveBtn.onClick = [this] { askSavePreset(); };
    saveBtn.setTooltip ("Save the current settings as your own preset (Documents/EasyAudio Lite Presets)");

    liveBtn.setComponentID ("block");
    liveBtn.setClickingTogglesState (true);
    liveBtn.setTooltip ("LIVE: low latency for tracking and live playing (about 16 ms instead of about 157 ms). "
                        "CLEAN uses a short analysis window, oversampling is off and every filter is minimum phase. "
                        "Resolution and oversampling are fixed while LIVE is on. Switch it off again for mixing and mastering.");
    addAndMakeVisible (liveBtn);
    liveAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, ParamID::liveMode, liveBtn);

    bypassBtn.setComponentID ("bypass");
    for (auto* b : { &bypassBtn, &deltaBtn }) { b->setClickingTogglesState (true); addAndMakeVisible (*b); }
    bypassAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, ParamID::bypass, bypassBtn);
    deltaAtt  = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, ParamID::delta, deltaBtn);
    // 1.5.3: Bypass and Delta exclude each other (both on = bypass wins and Delta would be lit without effect)
    auto releaseOther = [this] (const char* id) { if (auto* p = proc.apvts.getParameter (id)) if (p->getValue() > 0.5f) p->setValueNotifyingHost (0.0f); };
    bypassBtn.onClick = [this, releaseOther] { if (bypassBtn.getToggleState()) releaseOther (ParamID::delta); };
    deltaBtn.onClick  = [this, releaseOther] { if (deltaBtn.getToggleState())  releaseOther (ParamID::bypass); };
    bypassBtn.setTooltip ("Plugin bypass (latency stays compensated). Switches Delta off.");
    {
        juce::TextButton* tg[4] = { &cleanTgl, &enhanceTgl, &motionTgl, &satTgl };
        const char* ids[4] = { ParamID::cleanOn, ParamID::enhanceOn, ParamID::motionOn, ParamID::satOn };
        const char* tips[4] = { "Spectral cleaning (HPSS + resonance) on/off", "Resynthesis (sub, harmonics, air) on/off",
                                "Motion (band drift, spread, lean, level) on/off", "Shaper (3-band dynamics / saturation / clipper) on/off" };
        for (int i = 0; i < 4; ++i)
        {
            tg[i]->setClickingTogglesState (true);
            tg[i]->getProperties().set ("look", "power");
            tg[i]->setTooltip (tips[i]);
            addAndMakeVisible (*tg[i]);
            blockAtt[(size_t) i] = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, ids[i], *tg[i]);
        }
    }
    deltaBtn.setTooltip ("Delta: hear only what CLEAN removes. Switches Bypass off.");
    // 1.0.2: level-matched A/B
    matchBtn.setComponentID ("match");
    matchBtn.setClickingTogglesState (true);
    addAndMakeVisible (matchBtn);
    matchAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, ParamID::abMatch, matchBtn);
    matchBtn.setTooltip ("A/B Match: Bypass plays the original at the same loudness as the processed sound (BS.1770 short-term, "
                         "+-12 dB), so you compare the sound and not the volume. The offset is measured while you listen to "
                         "the processed sound and held while Bypass is on. Off = plain bypass.");

    setupKnob (strength, ParamID::strength, "Strength");
    setupBar (detail, ParamID::detail, "Detail");
    setupBar (attack, ParamID::attack, "Attack");
    setupBar (release, ParamID::release, "Release");
    setupBar (bright, ParamID::bright, "Bright");

    setupKnob (eSub, ParamID::sub, "Sub");
    setupKnob (eSubFreq, ParamID::subNote, "Sub Note");
    eSubFreq.slider.setTooltip ("Upper limit of the synthesized sub as a note (E1 - C3): set it to the key / root note of the song");
    setupKnob (eLow, ParamID::lowHarm, "Low Harm");
    setupKnob (eMid, ParamID::midHarm, "Mid Harm");
    setupKnob (eHigh, ParamID::highHarm, "High Harm");
    setupKnob (eAir, ParamID::air, "Air Regen");
    setupKnob (eAirBand, ParamID::airBand, "Air Band");
    setupKnob (eAirBandHz, ParamID::airBandHz, "Air Freq");
    eAirBand.slider.setTooltip ("Air band: broad, boost-only high shelf (0..+15 dB), linear phase. "
                                "Even the 40 kHz setting lifts the audible top end through its wide transition.");
    eAirBandHz.slider.setTooltip ("Air corner: 2.5 / 5 / 10 / 15 / 20 / 40 kHz. Clearly audible: 10-20 kHz. "
                                  "40 kHz is very subtle (most of the boost is above hearing). Air Regen starts here too.");
    eSub.slider.setTooltip ("Sub: adds a new bass note one octave below your bass (up to SUB NOTE). "
                            "Fills thin bass on big speakers. Start around 20-40 %.");
    setupKnob (eColor, ParamID::eqHarmColor, "Color");
    eColor.slider.setTooltip ("Harmonic EQ only: which harmonics do the boosting. Left = 2nd (octave: warm, full), "
                              "right = more 3rd and 4th (brighter, more bite).");
    const char* eqIds[3] = { ParamID::eqHarmLowHz, ParamID::eqHarmMidHz, ParamID::eqHarmHighHz };
    const char* eqTips[3] = { "LOW: harmonics below about this frequency. Drag sideways or double-click to type.", "MID: harmonics around this frequency.", "HIGH: harmonics above about this frequency." };
    for (size_t i = 0; i < 3; ++i)
    {
        setupBar (eqHz[i], eqIds[i], {});
        eqHz[i].slider.setSliderStyle (juce::Slider::LinearBar);
        eqHz[i].slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        eqHz[i].slider.setTooltip (eqTips[i]);
    }
    for (int i = 0; i < 2; ++i)
    {
        auto& b = i == 0 ? modeClassic : modeHarmEq;
        b.setComponentID ("block");
        b.onClick = [this, i]
        {
            auto* prm = proc.apvts.getParameter (ParamID::enhMode);
            prm->beginChangeGesture(); prm->setValueNotifyingHost ((float) i); prm->endChangeGesture();
            updateSectionStates();
        };
        addAndMakeVisible (b);
    }
    modeClassic.setTooltip ("LOW / MID / HIGH as in 1.0: a three-band exciter.");
    modeHarmEq.setTooltip ("LOW / MID / HIGH as an equalizer that boosts by adding harmonics instead of turning the level up. "
                           "Every tone gets its own harmonics, so chords stay clean, and quiet parts get as much as loud ones.");
    eAir.slider.setTooltip ("Air Regen: rebuilds the top end that MP3/AI codecs cut off. It creates the overtones of the "
                            "content around half of AIR FREQ and adds only what lies above AIR FREQ. "
                            "100 % = a natural continuation of the spectrum. Pairs well with AIR BAND.");


    setupBar (harmonic, ParamID::harmonic, "HPSS Harmonic");
    setupBar (percussive, ParamID::percussive, "HPSS Percussive");
    setupBar (knee, ParamID::knee, "Mask Knee");
    setupBar (transient, ParamID::transient, "Transient");
    setupBar (resDepth, ParamID::resDepth, "Res Depth");
    setupBar (resSel, ParamID::resSel, "Selectivity");
    setupBar (resThr, ParamID::resThr, "Res Threshold");
    setupBar (range, ParamID::range, "Range");
    setupBar (mix, ParamID::mix, "Mix");
    setupBar (masking, ParamID::masking, "Masking");
    masking.slider.setTooltip ("Psychoacoustic masking: only remove artifacts that are audible next to the music. "
                               "0 % = clean everything (classic), 100 % = leave masked artifacts alone (more natural, less removal).");
    setupBar (holeFill, ParamID::holeFill, "Hole Fill");   // 1.0.3
    holeFill.slider.setTooltip ("Hole Fill: puts a little soft noise with the music's own tone back where CLEAN cuts deep, "
                                "so strong cleaning leaves no holes or watery 'musical noise'. It never adds more than a fraction "
                                "of what was removed. 0 % = off (identical to 1.0.2). Start around 20-40 % with strong settings.");
    setupBar (output, ParamID::output, "Out");
    setupBar (input, ParamID::input, "In");
    linkBtn.setClickingTogglesState (true);
    linkBtn.setComponentID ("block");
    linkBtn.setTooltip ("Volume link: turning Volume In moves Volume Out the opposite way (and vice versa). Click to unlink.");
    addAndMakeVisible (linkBtn);
    linkAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, ParamID::ioLink, linkBtn);
    autoGainBtn.setClickingTogglesState (true);
    autoGainBtn.setComponentID ("block");
    autoGainBtn.setTooltip ("Auto gain: output level follows the input level (slow RMS match, +-12 dB). Click to switch off.");
    addAndMakeVisible (autoGainBtn);
    autoGainAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, ParamID::autoGain, autoGainBtn);
    lastIn  = proc.apvts.getRawParameterValue (ParamID::input)->load();
    lastOut = proc.apvts.getRawParameterValue (ParamID::output)->load();
    input.slider.onValueChange  = [this] { gang (true); };
    output.slider.onValueChange = [this] { gang (false); };

    advancedBtn.getProperties().set ("look", "fold");
    advancedBtn.setComponentID ("advanced");
    advancedBtn.setClickingTogglesState (true);
    advancedBtn.setTooltip ("Fine settings of CLEAN. Opening or closing never changes the sound.");
    advancedBtn.setToggleState ((bool) proc.apvts.state.getProperty ("uiAdvanced", false), juce::dontSendNotification);
    advancedBtn.onClick = [this] { proc.apvts.state.setProperty ("uiAdvanced", advancedBtn.getToggleState(), nullptr); layoutRightPanel(); repaint(); };
    addAndMakeVisible (advancedBtn);
    declick.onFold = [this] { layoutRightPanel(); };
    cleanTgl.toFront (false); motionTgl.toFront (false); satTgl.toFront (false);

    setSize (baseW, baseH);
    refreshPresetLabel();
    startTimerHz (8);
}

ClarityMainView::~ClarityMainView() { setLookAndFeel (nullptr); }

void ClarityMainView::setupKnob (Knob& k, const char* id, const juce::String& name)
{
    k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 16);
    k.slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    k.slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    k.label.setText (name, juce::dontSendNotification);
    k.label.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (k.slider); addAndMakeVisible (k.label);
    k.att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, k.slider);
}

void ClarityMainView::setupBar (Bar& b, const char* id, const juce::String& name)
{
    b.slider.setSliderStyle (juce::Slider::LinearHorizontal);
    b.slider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 48, 16);
    b.slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    b.label.setText (name, juce::dontSendNotification);
    addAndMakeVisible (b.slider); addAndMakeVisible (b.label);
    b.att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, b.slider);
}

void ClarityMainView::refreshPresetLabel()
{
    shownPreset = proc.getCurrentProgram();
    shownPresetName = proc.currentPresetName();
    presetBtn.setButtonText (shownPresetName);
}

void ClarityMainView::showPresetMenu()
{
    juce::PopupMenu m, user, del;
    m.addSectionHeader ("Factory");
    for (int i = 0; i < proc.getNumPrograms(); ++i)
        m.addItem (i + 1, proc.getProgramName (i), true, shownPresetName == proc.getProgramName (i));
    const auto names = proc.userPresetNames();
    m.addSeparator();
    m.addSectionHeader ("My presets");
    if (names.isEmpty()) m.addItem (-1, "(none yet - use SAVE)", false);
    for (int i = 0; i < names.size(); ++i)
    {
        m.addItem (1000 + i, names[i], true, names[i] == shownPresetName);
        del.addItem (2000 + i, names[i]);
    }
    m.addSeparator();
    m.addItem (900, "Save current as ...");
    if (! names.isEmpty()) m.addSubMenu ("Delete preset", del);
    m.addItem (901, "Open preset folder");
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (presetBtn), [this, names] (int r)
    {
        if (r <= 0) return;
        if (r <= proc.getNumPrograms()) proc.setCurrentProgram (r - 1);
        else if (r >= 1000 && r < 1000 + names.size()) proc.loadUserPreset (names[r - 1000]);
        else if (r >= 2000 && r < 2000 + names.size()) proc.deleteUserPreset (names[r - 2000]);
        else if (r == 900) askSavePreset();
        else if (r == 901)
        {
            auto dir = ClarityAudioProcessor::userPresetDir();
            dir.createDirectory();
            dir.startAsProcess();
        }
        refreshPresetLabel();
    });
}

void ClarityMainView::askSavePreset()
{
    auto* w = new juce::AlertWindow ("Save preset", "Name for your preset:", juce::MessageBoxIconType::NoIcon, this);
    w->addTextEditor ("name", proc.currentPresetName() + " (my)");
    w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<ClarityMainView> safe (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w] (int r)
    {
        if (safe == nullptr || r != 1) return;
        const auto name = w->getTextEditorContents ("name");
        if (! safe->proc.saveUserPreset (name))
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Save preset",
                                                    "Could not save the preset. Please use a different name.");
        safe->refreshPresetLabel();
    }), true);
}

void ClarityMainView::showTab (int t)
{
    graph.setVisible (t == 0);
    motionPanel.setVisible (t == 1);
    shaperPanel.setVisible (t == 2);
    analyzer.setVisible (t == 3);
    juce::TextButton* dots[3] = { &cleanTgl, &motionTgl, &satTgl };
    for (int i = 0; i < 3; ++i) { dots[i]->getProperties().set ("onAccent", t == i); dots[i]->repaint(); }
}

void ClarityMainView::gang (bool fromInput)
{
    const float in = proc.apvts.getRawParameterValue (ParamID::input)->load();
    const float out = proc.apvts.getRawParameterValue (ParamID::output)->load();
    const bool link = proc.apvts.getRawParameterValue (ParamID::ioLink)->load() > 0.5f;
    if (! ganging && link)
    {
        const float delta = fromInput ? in - lastIn : out - lastOut;
        if (std::abs (delta) > 1.0e-4f)
        {
            ganging = true;
            auto* other = proc.apvts.getParameter (fromInput ? ParamID::output : ParamID::input);
            const float cur = fromInput ? out : in;
            other->beginChangeGesture();
            other->setValueNotifyingHost (other->convertTo0to1 (juce::jlimit (-24.0f, 24.0f, cur - delta)));
            other->endChangeGesture();
            ganging = false;
        }
    }
    lastIn  = proc.apvts.getRawParameterValue (ParamID::input)->load();
    lastOut = proc.apvts.getRawParameterValue (ParamID::output)->load();
}

void ClarityMainView::timerCallback()
{
    if (proc.getCurrentProgram() != shownPreset) refreshPresetLabel();
    updateSectionStates();
    refreshAdvancedInfo();
    // 1.0.2: applied A/B match offset (only while Bypass + MATCH are on)
    juce::String ab;
    if (proc.apvts.getRawParameterValue (ParamID::bypass)->load() > 0.5f && proc.apvts.getRawParameterValue (ParamID::abMatch)->load() > 0.5f)
    {
        const float d = proc.abAppliedDb();
        ab = "A/B " + juce::String (d >= 0.0f ? "+" : "") + juce::String (d, 1) + " dB";
    }
    if (ab != abText) { abText = ab; repaint (abTextArea); }
}

static void setGroupEnabled (std::initializer_list<juce::Component*> comps, bool on)
{
    for (auto* c : comps) { c->setEnabled (on); c->setAlpha (on ? 1.0f : 0.28f); }
}

void ClarityMainView::updateSectionStates()
{
    auto on = [this] (const char* id) { return proc.apvts.getRawParameterValue (id)->load() > 0.5f ? 1 : 0; };
    const std::array<int, 6> st { on (ParamID::cleanOn), on (ParamID::enhanceOn), on (ParamID::motionOn), on (ParamID::satOn),
                                  on (ParamID::liveMode), on (ParamID::enhMode) };
    if (st == lastStates) return;
    const bool modeChanged = st[5] != lastStates[5];
    lastStates = st;
    if (modeChanged)
    {
        const bool eq = harmonicEq();
        modeClassic.setToggleState (! eq, juce::dontSendNotification); modeHarmEq.setToggleState (eq, juce::dontSendNotification);
        const char* names[2][3] = { { "Low Harm", "Mid Harm", "High Harm" }, { "Low", "Mid", "High" } };
        const char* tips[2][3] = {
            { "Low Harm (bass, below 200 Hz): adds overtones of the bass, so it stays audible on "
              "small speakers and phones. Only the overtones are added, the bass itself is untouched.",
              "Mid Harm (voices and instruments, 200 Hz - 4 kHz): adds soft overtones like light tape or "
              "tube saturation - more body and presence, vocals come forward. Only the overtones are added, "
              "the original stays as it is. Start around 10-30 %.",
              "High Harm (above 4 kHz): adds overtones to hi-hats, cymbals and sibilants - more sparkle. "
              "Go easy on harsh material." },
            { "Low: more weight and warmth, made of harmonics that land below the frequency set underneath. Start around 20-40 %.",
              "Mid: more body and presence, made of harmonics around the frequency set underneath. Start around 20-40 %.",
              "High: more sparkle and definition, made of harmonics above the frequency set underneath. Start around 20-40 %." } };
        Knob* k[3] = { &eLow, &eMid, &eHigh };
        for (int i = 0; i < 3; ++i)
        {
            k[i]->label.setText (names[eq ? 1 : 0][i], juce::dontSendNotification);
            k[i]->slider.setTooltip (tips[eq ? 1 : 0][i]);
        }
        layoutResynth();
    }

    setGroupEnabled ({ &strength.slider, &strength.label, &detail.slider, &detail.label, &attack.slider, &attack.label,
                       &release.slider, &release.label, &bright.slider, &bright.label,
                       &harmonic.slider, &harmonic.label, &percussive.slider, &percussive.label, &knee.slider, &knee.label,
                       &transient.slider, &transient.label, &resDepth.slider, &resDepth.label, &resSel.slider, &resSel.label,
                       &resThr.slider, &resThr.label, &range.slider, &range.label, &mix.slider, &mix.label, &masking.slider, &masking.label,
                       &holeFill.slider, &holeFill.label, &deltaBtn }, st[0] == 1);
    graph.setAlpha (st[0] == 1 ? 1.0f : 0.35f);
    setGroupEnabled ({ &eSub.slider, &eSub.label, &eSubFreq.slider, &eSubFreq.label, &eLow.slider, &eLow.label,
                       &eMid.slider, &eMid.label, &eHigh.slider, &eHigh.label, &eAir.slider, &eAir.label,
                       &eAirBand.slider, &eAirBand.label, &eAirBandHz.slider, &eAirBandHz.label,
                       &eColor.slider, &eColor.label, &eqHz[0].slider, &eqHz[1].slider, &eqHz[2].slider, &modeClassic, &modeHarmEq }, st[1] == 1);
    motionPanel.setSectionEnabled (st[2] == 1);
    shaperPanel.setSectionEnabled (st[3] == 1);
    // LIVE fixes the CLEAN resolution and the oversampling
    setGroupEnabled ({ &resBox, &resL, &osLiveBox, &osLiveL, &osRenderBox, &osRenderL, &bandFilter }, st[4] == 0);
    repaint (enhanceArea);
}

void ClarityMainView::paint (juce::Graphics& g)
{
    g.fillAll (bg);
    // title
    const juce::Font titleFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.setFont (titleFont);
    const int easyW = juce::roundToInt (juce::GlyphArrangement::getStringWidth (titleFont, "EASY")) + 1;
    const int audioW = juce::roundToInt (juce::GlyphArrangement::getStringWidth (titleFont, "AUDIO")) + 1;
    g.setColour (text); g.drawText ("EASY", 18, 10, easyW, 28, juce::Justification::left);
    g.setColour (accent); g.drawText ("AUDIO", 18 + easyW, 10, audioW, 28, juce::Justification::left);
    g.setFont (juce::Font (juce::FontOptions (11.0f)));
    g.setColour (textDim); g.drawFittedText ("LITE " JucePlugin_VersionString, 18 + easyW + audioW + 5, 17, 48, 16, juce::Justification::left, 1, 0.7f);

    // RESYNTH strip under the graph (one title, no boxes)
    g.setColour (panel); g.fillRoundedRectangle (enhanceArea.toFloat(), 8.0f);
    g.setColour (panelLine); g.drawRoundedRectangle (enhanceArea.toFloat().reduced (0.5f), 8.0f, 1.0f);
    g.setFont (juce::Font (juce::FontOptions (11.0f, juce::Font::bold)));
    g.setColour (lastStates[1] == 1 ? text : textDim);
    g.drawText ("RESYNTH", enhanceArea.getX() + 32, enhanceArea.getY() + 6, 120, 20, juce::Justification::centredLeft);

    // right panel
    auto rp = getLocalBounds().removeFromRight (300).reduced (10, 0).withTrimmedTop (50).withTrimmedBottom (12).toFloat();
    g.setColour (panel); g.fillRoundedRectangle (rp, 8.0f);
    g.setColour (panelLine); g.drawRoundedRectangle (rp.reduced (0.5f), 8.0f, 1.0f);

    auto section = [&] (const juce::String& t, int y)
    {
        g.setFont (juce::Font (juce::FontOptions (11.0f, juce::Font::bold)));
        g.setColour (textDim);
        g.drawText (t, (int) rp.getX() + 14, y, 260, 14, juce::Justification::left);
        g.setColour (panelLine);
        g.drawHorizontalLine (y + 7, rp.getX() + 14 + juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), t) + 8, rp.getRight() - 14);
    };
    section ("LISTEN", 60);
    if (abText.isNotEmpty())   // 1.0.2: applied A/B match offset, right end of the MONITOR header
    {
        g.setFont (juce::Font (juce::FontOptions (11.0f, juce::Font::bold)));
        const int tw = juce::roundToInt (juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), abText)) + 12;
        auto r = abTextArea.withLeft (abTextArea.getRight() - tw);
        g.setColour (panel); g.fillRect (r);
        g.setColour (accent); g.drawText (abText, r, juce::Justification::right);
    }
    section ("CLEAN", 126);
    g.setFont (juce::Font (juce::FontOptions (11.0f, juce::Font::bold)));
    g.setColour (textDim); g.drawText ("VOLUME", (int) rp.getX() + 14, 652, 70, 24, juce::Justification::centredLeft);
}

void ClarityMainView::layoutResynth()
{
    enhanceTgl.setBounds (enhanceArea.getX() + 4, enhanceArea.getY() + 2, 28, 28);
    auto mode = juce::Rectangle<int> (enhanceArea.getX() + 104, enhanceArea.getY() + 5, 182, 22);
    modeClassic.setBounds (mode.removeFromLeft (78)); mode.removeFromLeft (2); modeHarmEq.setBounds (mode);
    const bool eq = harmonicEq();
    eColor.slider.setVisible (eq); eColor.label.setVisible (eq);
    for (auto& f : eqHz) { f.slider.setVisible (eq); f.label.setVisible (false); }
    auto kr = enhanceArea.reduced (8, 6).withTrimmedTop (24);
    std::vector<Knob*> ek { &eSub, &eSubFreq, &eLow, &eMid, &eHigh };
    if (eq) ek.push_back (&eColor);
    for (auto* k : { &eAirBand, &eAirBandHz, &eAir }) ek.push_back (k);
    const int kw = kr.getWidth() / (int) ek.size();
    for (auto* k : ek)
    {
        auto cell = kr.removeFromLeft (kw);
        k->label.setBounds (cell.removeFromTop (16));
        const int band = k == &eLow ? 0 : k == &eMid ? 1 : k == &eHigh ? 2 : -1;
        if (eq)   // all knobs keep one size
        {
            auto f = cell.removeFromBottom (18);
            if (band >= 0) eqHz[(size_t) band].slider.setBounds (f.withSizeKeepingCentre (62, 17));
        }
        k->slider.setBounds (cell);
    }
}

void ClarityMainView::resized()
{
    auto all = getLocalBounds();
    auto header = all.removeFromTop (46);
    auto right = all.removeFromRight (300).reduced (10, 0).withTrimmedBottom (12);
    auto left = all.reduced (12, 4).withTrimmedBottom (8);
    meters.setBounds (left.removeFromRight (58));
    left.removeFromRight (8);
    enhanceArea = left.removeFromBottom (140);   // 1.5.2: RESYNTHESIS cards
    left.removeFromBottom (10);
    graph.setBounds (left);
    motionPanel.setBounds (left);
    shaperPanel.setBounds (left);
    analyzer.setBounds (left);
    {
        // the first three tabs carry the on/off dot of their section: name = open the page, dot = switch the section
        juce::TextButton* tabs[4] = { &tabClean, &tabMotion, &tabShaper, &tabAnalyzer };
        juce::TextButton* dots[3] = { &cleanTgl, &motionTgl, &satTgl };
        const int tw[4] = { 86, 90, 90, 80 };
        int x = 476;
        for (int i = 0; i < 4; ++i)
        {
            tabs[i]->setBounds (x, 13, tw[i], 28);
            if (i < 3)
            {
                tabs[i]->getProperties().set ("inset", 22);
                dots[i]->getProperties().set ("onAccent", tabs[i]->getToggleState());
                dots[i]->setBounds (x, 13, 28, 28);
            }
            x += tw[i] + 4;
        }
        qualityBtn.setBounds (966, 13, 84, 28);
        quality.setBounds (getLocalBounds());
        quality.box = { 810, 46, 240, 214 };
        int y = quality.box.getY() + 12;
        juce::ComboBox* boxes[3] = { &resBox, &osLiveBox, &osRenderBox };
        juce::Label* names[3] = { &resL, &osLiveL, &osRenderL };
        for (int i = 0; i < 3; ++i, y += 32)
        {
            names[i]->setBounds (quality.box.getX() + 10, y, 90, 26);
            boxes[i]->setBounds (quality.box.getX() + 104, y, 126, 26);
        }
        bandFilter.setBounds (quality.box.getX() + 10, y, 220, 96);
    }
    layoutResynth();

    // header preset bar (centred above graph)
    liveBtn.setBounds (414, 13, 48, 28);
    auto pb = juce::Rectangle<int> (196, 13, 214, 28);
    prevBtn.setBounds (pb.removeFromLeft (26));
    saveBtn.setBounds (pb.removeFromRight (46));
    pb.removeFromRight (4);
    nextBtn.setBounds (pb.removeFromRight (26));
    presetBtn.setBounds (pb.reduced (4, 0));

    const int x0 = right.getX() + 14, w = right.getWidth() - 28;
    {   // 1.0.2: Bypass | Delta | MATCH
        const int bw = (w - 2 * 6) * 36 / 100, mw = w - 2 * (bw + 6);
        bypassBtn.setBounds (x0, 80, bw, 30);
        deltaBtn.setBounds  (x0 + bw + 6, 80, bw, 30);
        matchBtn.setBounds  (x0 + 2 * (bw + 6), 80, mw, 30);
        abTextArea = { x0 + w / 2, 60, w - w / 2, 14 };
    }
    layoutRightPanel();
}

// CLEAN, ADVANCED, DE-CLICK and VOLUME. With ADVANCED open Strength becomes a slider row, so everything fits.
void ClarityMainView::layoutRightPanel()
{
    auto right = getLocalBounds().removeFromRight (300).reduced (10, 0);
    const int x0 = right.getX() + 14, w = right.getWidth() - 28;
    const bool open = advancedBtn.getToggleState();
    auto barRow = [x0, w] (juce::Slider& sl, juce::Label& l, int y, int rh)
    {
        l.setJustificationType (juce::Justification::centredLeft);
        l.setBounds (x0 - 4, y, 90, rh);
        sl.setBounds (x0 + 84, y, w - 84, rh);
    };
    int y = 146;
    const auto style = open ? juce::Slider::LinearHorizontal : juce::Slider::RotaryHorizontalVerticalDrag;
    if (strength.slider.getSliderStyle() != style)
    {
        strength.slider.setSliderStyle (style);
        strength.slider.setTextBoxStyle (open ? juce::Slider::TextBoxRight : juce::Slider::TextBoxBelow, false, open ? 54 : 70, 16);
    }
    if (open) { barRow (strength.slider, strength.label, y, 26); y += 26; }
    else
    {
        strength.label.setJustificationType (juce::Justification::centred);
        strength.label.setBounds (x0, y, w, 16);
        strength.slider.setBounds (x0 + (w - 180) / 2, y + 18, 180, 188);
        y += 214;
    }
    const int rh = open ? 24 : 32;
    for (auto* b : { &detail, &attack, &release, &bright }) { barRow (b->slider, b->label, y, rh); y += rh; }
    y += open ? 4 : 10;
    advancedBtn.setBounds (x0, y, w, 26); y += 26;
    for (auto* b : { &harmonic, &percussive, &knee, &transient, &resDepth, &resSel, &resThr, &range, &mix, &masking, &holeFill })
    {
        b->slider.setVisible (open); b->label.setVisible (open);
        if (open) { barRow (b->slider, b->label, y, 23); y += 23; }
    }
    declick.setBounds (x0, y, w, declick.wantedHeight());
    // VOLUME stays at the bottom
    autoGainBtn.setBounds (x0 + 60, 652, 104, 24);
    linkBtn.setBounds (x0 + w - 82, 652, 82, 24);
    barRow (input.slider, input.label, 678, 23);
    barRow (output.slider, output.label, 701, 23);
}

void ClarityMainView::refreshAdvancedInfo()
{
    int changed = 0;
    for (auto* id : { ParamID::harmonic, ParamID::percussive, ParamID::knee, ParamID::transient, ParamID::resDepth, ParamID::resSel,
                      ParamID::resThr, ParamID::range, ParamID::mix, ParamID::masking, ParamID::holeFill })
        if (auto* p = proc.apvts.getParameter (id)) if (std::abs (p->getValue() - p->getDefaultValue()) > 1.0e-4f) ++changed;
    const juce::String info = changed == 0 ? "all default" : juce::String (changed) + " changed";
    if (advancedBtn.getProperties()["info"].toString() != info) { advancedBtn.getProperties().set ("info", info); advancedBtn.repaint(); }
}

void ClarityMainView::QualityPopup::paint (juce::Graphics& g)
{
    auto b = box.toFloat();
    g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (b.translated (0.0f, 3.0f).expanded (2.0f), 9.0f);
    g.setColour (panel.brighter (0.05f)); g.fillRoundedRectangle (b, 8.0f);
    g.setColour (accent.withAlpha (0.6f)); g.drawRoundedRectangle (b.reduced (0.5f), 8.0f, 1.0f);
}


//==============================================================================
static void styleBox (juce::ComboBox& b)
{
    b.setColour (juce::ComboBox::backgroundColourId, ClarityColours::panel.brighter (0.05f));
    b.setColour (juce::ComboBox::outlineColourId, ClarityColours::panelLine);
    b.setColour (juce::ComboBox::textColourId, ClarityColours::text);
}
static void dim (juce::Component& c, bool on) { c.setEnabled (on); c.setAlpha (on ? 1.0f : 0.5f); }   // 0.5: still readable

// Harmonics selector ODD / EVEN / BOTH (1.5: the single harmonics control, on the SAT page and in the MATRIX)
static void setupHarmButtons (juce::Component& owner, juce::AudioProcessorValueTreeState& apvts, std::array<juce::TextButton, 3>& btn, int band)
{
    const char* tips[3] = { "Odd harmonics (3rd, 5th ...): symmetric curve - edgy, like tape / transistor clipping.",
                            "Only even harmonics (2nd, 4th ...): warm, like tubes (the odd part of the asymmetric curve is removed).",
                            "Odd and even harmonics together: asymmetric curve (bias + softer negative side). DC is removed automatically." };
    for (int k = 0; k < 3; ++k)
    {
        auto& h = btn[(size_t) k];
        h.setClickingTogglesState (false); h.setComponentID ("block"); h.setTooltip (tips[k]);
        h.onClick = [&apvts, band, k]
        {
            if (auto* prm = dynamic_cast<juce::AudioParameterChoice*> (apvts.getParameter (ParamID::sp (band, "Harm"))))
            {
                prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->convertTo0to1 ((float) k)); prm->endChangeGesture();
            }
        };
        owner.addAndMakeVisible (h);
    }
}
static void showHarm (std::array<juce::TextButton, 3>& btn, int harm)
{
    for (int k = 0; k < 3; ++k) btn[(size_t) k].setToggleState (harm == k, juce::dontSendNotification);
}

// One setup for every panel's knobs and sliders (1.5: replaces four copies).
struct KnobStyle { bool rotary = true; int textW = 64; float labelSize = 11.5f; bool bold = false; bool dimLabel = false; };
static void setupParamKnob (juce::Component& owner, juce::AudioProcessorValueTreeState& apvts, juce::Slider& s, juce::Label& l,
                            std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>& att,
                            const juce::String& id, const juce::String& name, KnobStyle st, const juce::String& tip = {})
{
    s.setSliderStyle (st.rotary ? juce::Slider::RotaryHorizontalVerticalDrag : juce::Slider::LinearHorizontal);
    s.setTextBoxStyle (st.rotary ? juce::Slider::TextBoxBelow : juce::Slider::TextBoxRight, false, st.textW, 15);
    s.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    if (st.rotary) s.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    if (tip.isNotEmpty()) s.setTooltip (tip);
    l.setText (name, juce::dontSendNotification);
    l.setFont (juce::Font (juce::FontOptions (st.labelSize, st.bold ? juce::Font::bold : juce::Font::plain)));
    if (st.dimLabel) l.setColour (juce::Label::textColourId, ClarityColours::textDim);
    l.setJustificationType (st.rotary ? juce::Justification::centred : juce::Justification::centredLeft);
    owner.addAndMakeVisible (s); owner.addAndMakeVisible (l);
    att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, id, s);
}

FilterControls::FilterControls (ClarityAudioProcessor& p) : proc (p)
{
    auto fill = [this] (juce::ComboBox& b, const char* id)
    {
        if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id))) b.addItemList (c->choices, 1);
        styleBox (b); addAndMakeVisible (b);
    };
    fill (mode, ParamID::xMode); fill (slope, ParamID::xSlope);
    modeAtt  = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, ParamID::xMode, mode);
    slopeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, ParamID::xSlope, slope);
    mode.setTooltip ("Band filters (global, Motion + Shaper). Min Phase: LR 24 dB IIR, no pre-ringing. Analog: LR 12 dB, soft overlap. "
                     "Mixed: min phase below the split, linear phase above. Linear Phase: no phase shift, short symmetric ringing. "
                     "Low Pre-Ring: Linear Phase magnitudes with a min-phase-like phase in the bass - no pre-ringing in the low bands.");
    slope.setTooltip ("Characteristic of the linear-phase crossovers");
    mixHz.setSliderStyle (juce::Slider::LinearHorizontal);
    mixHz.setTextBoxStyle (juce::Slider::TextBoxRight, false, 58, 15);
    mixHz.setTooltip ("Mixed: crossovers below this frequency are minimum phase, above linear phase");
    addAndMakeVisible (mixHz);
    mixAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, ParamID::xMixHz, mixHz);
    for (auto* l : { &modeL, &slopeL, &mixL }) { l->setFont (juce::Font (juce::FontOptions (10.0f))); addAndMakeVisible (*l); }
    modeL.setText ("BAND FILTER", juce::dontSendNotification);
    slopeL.setText ("LIN. SLOPE", juce::dontSendNotification);
    mixL.setText ("MIXED SPLIT", juce::dontSendNotification);
    startTimerHz (6);
}
void FilterControls::paint (juce::Graphics&) {}
void FilterControls::resized()
{
    juce::Component* c[3] = { &mode, &slope, &mixHz };
    juce::Label* l[3] = { &modeL, &slopeL, &mixL };
    for (int i = 0; i < 3; ++i) { l[i]->setBounds (0, i * 32, 90, 26); c[i]->setBounds (94, i * 32, getWidth() - 94, 26); }
}
void FilterControls::timerCallback()
{
    const int m = (int) proc.apvts.getRawParameterValue (ParamID::xMode)->load();
    dim (mixHz, m == 2); dim (mixL, m == 2);
    dim (slope, m >= 2); dim (slopeL, m >= 2);
}

//==============================================================================
static const juce::Colour bandCols[4] = { juce::Colour (0xffff6b81), juce::Colour (0xff36d6c8), juce::Colour (0xff5aa7ff), juce::Colour (0xffc77dff) };

MotionPanel::MotionPanel (ClarityAudioProcessor& p) : proc (p)
{
    const char* names[4] = { "Motion", "Spread", "Lean", "Level" };
    for (int b = 0; b < 4; ++b)
    {
        const juce::String ids[4] = { ParamID::bMotion (b), ParamID::bSpread (b), ParamID::bLean (b), ParamID::bLevel (b) };
        for (int k = 0; k < 4; ++k) setupK (band[(size_t) b][(size_t) k], ids[k], names[k], true);
        auto& t = bandOn[(size_t) b];
        t.setButtonText ("ON"); t.setClickingTogglesState (true); t.setComponentID ("block");
        t.setTooltip ("Switch this band's motion on/off (off = band passes untouched)");
        addAndMakeVisible (t);
        bandOnAtt[(size_t) b] = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, ParamID::bOn (b), t);
    }
    for (int i = 0; i < 3; ++i) setupK (xover[(size_t) i], ParamID::xover (i), "X" + juce::String (i + 1), false);
    setupK (rate, ParamID::motionRate, "Rate", false);
}

void MotionPanel::setupK (K& k, const juce::String& id, const juce::String& name, bool rotary)
{
    setupParamKnob (*this, proc.apvts, k.s, k.l, k.a, id, name, { rotary, rotary ? 64 : 62, 15.0f });
}

void MotionPanel::timerCallback()
{
    for (int b = 0; b < 4; ++b)
        for (int c = 0; c < 2; ++c)
            shownDrift[(size_t) b][(size_t) c] = proc.getChain().getDrift (b, c);
    for (auto& m : meterArea) repaint (m);
    refreshStates();
}

void MotionPanel::refreshStates()
{
    std::array<int, 4> st {};
    for (int b = 0; b < 4; ++b) st[(size_t) b] = (proc.apvts.getRawParameterValue (ParamID::bOn (b))->load() > 0.5f ? 1 : 0) + (sectionOn ? 2 : 0);
    if (st == lastOn) return;
    lastOn = st;
    for (int b = 0; b < 4; ++b)
    {
        const bool on = sectionOn && (st[(size_t) b] & 1);
        for (auto& k : band[(size_t) b]) { dim (k.s, on); dim (k.l, on); }
        dim (bandOn[(size_t) b], sectionOn);
    }
    for (auto& x : xover) { dim (x.s, sectionOn); dim (x.l, sectionOn); }
    dim (rate.s, sectionOn); dim (rate.l, sectionOn);
    repaint();
}

void MotionPanel::setSectionEnabled (bool motionOn) { if (sectionOn != motionOn) { sectionOn = motionOn; lastOn = { -1, -1, -1, -1 }; refreshStates(); } }

void MotionPanel::paint (juce::Graphics& g)
{
    using namespace ClarityColours;
    auto area = getLocalBounds().toFloat();
    g.setColour (panel); g.fillRoundedRectangle (area, 8.0f);
    g.setColour (panelLine); g.drawRoundedRectangle (area.reduced (0.5f), 8.0f, 1.0f);
    g.setFont (juce::Font (juce::FontOptions (11.0f, juce::Font::bold)));
    g.setColour (textDim);
    g.drawText ("MOTION  -  BAND DRIFT, WIDTH & LEAN", 16, 10, 400, 14, juce::Justification::left);

    const char* bandNames[4] = { "LOW", "LOW-MID", "HIGH-MID", "HIGH" };
    for (int b = 0; b < 4; ++b)
    {
        const bool on = sectionOn && proc.apvts.getRawParameterValue (ParamID::bOn (b))->load() > 0.5f;
        auto c = colArea[(size_t) b].toFloat();
        g.setColour (bg.withAlpha (on ? 0.35f : 0.15f)); g.fillRoundedRectangle (c, 6.0f);
        g.setColour (bandCols[b].withAlpha (on ? 1.0f : 0.3f)); g.fillRoundedRectangle (c.withHeight (3.0f), 1.5f);
        g.setFont (juce::Font (juce::FontOptions (12.0f, juce::Font::bold)));
        g.drawText (bandNames[b], c.withHeight (24).translated (8, 4), juce::Justification::centredLeft);

        auto m = meterArea[(size_t) b].toFloat();
        g.setColour (panelLine); g.drawHorizontalLine ((int) m.getCentreY(), m.getX(), m.getRight());
        g.drawVerticalLine ((int) m.getCentreX(), m.getY(), m.getBottom());
        for (int ch = 0; ch < 2; ++ch)
        {
            const float v = std::clamp (shownDrift[(size_t) b][(size_t) ch], -1.0f, 1.0f);
            const float x = m.getCentreX() + v * m.getWidth() * 0.45f;
            const float y = m.getY() + m.getHeight() * (ch == 0 ? 0.3f : 0.7f);
            g.setColour (bandCols[b].withAlpha ((ch == 0 ? 1.0f : 0.6f) * (on ? 1.0f : 0.3f)));
            g.fillEllipse (x - 4, y - 4, 8, 8);
        }
        g.setColour (textDim); g.setFont (juce::Font (juce::FontOptions (10.0f)));
        g.drawText ("L", m.withWidth (12).withHeight (m.getHeight() * 0.6f), juce::Justification::centredLeft);
        g.drawText ("R", m.withWidth (12).withTrimmedTop (m.getHeight() * 0.4f), juce::Justification::centredLeft);
    }
}

void MotionPanel::resized()
{
    auto r = getLocalBounds().reduced (14, 0).withTrimmedTop (32).withTrimmedBottom (12);
    auto top = r.removeFromTop (44);
    const int xw = top.getWidth() / 4;
    K* tops[4] = { &xover[0], &xover[1], &xover[2], &rate };
    for (int i = 0; i < 4; ++i)
    {
        auto c = juce::Rectangle<int> (top.getX() + i * xw, top.getY(), xw - 10, top.getHeight());
        tops[i]->l.setBounds (c.removeFromTop (16));
        tops[i]->s.setBounds (c.removeFromTop (26));
    }
    r.removeFromTop (10);
    const int cw = r.getWidth() / 4;
    for (int b = 0; b < 4; ++b)
    {
        auto col = juce::Rectangle<int> (r.getX() + b * cw + 4, r.getY(), cw - 8, r.getHeight());
        colArea[(size_t) b] = col;
        bandOn[(size_t) b].setBounds (col.getRight() - 44, col.getY() + 7, 38, 20);
        auto inner = col.reduced (6, 0).withTrimmedTop (32);
        meterArea[(size_t) b] = inner.removeFromTop (30).reduced (10, 2);
        inner.removeFromTop (6);
        const int kh = std::min (140, inner.getHeight() / 2), hw = inner.getWidth() / 2;
        for (int k = 0; k < 4; ++k)
        {
            auto cell = juce::Rectangle<int> (inner.getX() + (k % 2) * hw, inner.getY() + (k / 2) * kh, hw, kh - 8);
            band[(size_t) b][(size_t) k].l.setBounds (cell.removeFromTop (14));
            band[(size_t) b][(size_t) k].s.setBounds (cell);
        }
    }
}

//==============================================================================
//==============================================================================
TransientPanel::TransientPanel (ClarityAudioProcessor& p) : proc (p)
{
    dcOn.setClickingTogglesState (true); dcOn.setComponentID ("declick"); dcOn.getProperties().set ("look", "switch"); addAndMakeVisible (dcOn);
    dcOn.setTooltip ("De-Click on/off: removes short clicks and snaps. Its look-ahead (7.9 ms at 48 kHz) is always part of the latency.");
    dcOnAtt = std::make_unique<BA> (proc.apvts, ParamID::declickOn, dcOn);
    setupK (dcAmount, ParamID::declickAmt, "Amount",
            "How far a click is pulled down towards the level around it. 100 % = down to the threshold. "
            "Only the part above 2.5 kHz of the click itself is lowered.");
    setupK (dcSens, ParamID::declickSens, "Sensitivity",
            "Higher finds smaller clicks. A click must be at least about 4x (100 %) to 12x (0 %) louder than the high "
            "frequencies just before it, and last 3 ms or less. Hi-hats and longer consonants are left alone.");
}

void TransientPanel::setupK (K& k, const char* id, const juce::String& name, const juce::String& tip)
{
    setupParamKnob (*this, proc.apvts, k.s, k.l, k.a, id, name, { false, 48, 11.5f }, tip);
    k.s.setTextBoxStyle (juce::Slider::TextBoxRight, false, 48, 16);
}

void TransientPanel::timerCallback()
{
    const int c = proc.declickCount();
    const int on = proc.apvts.getRawParameterValue (ParamID::declickOn)->load() > 0.5f ? 1 : 0;
    if (on == lastOn && c == shownClicks) return;
    const bool fold = on != lastOn;
    lastOn = on; shownClicks = c;
    dcOn.getProperties().set ("info", on == 1 ? juce::String (std::max (0, c)) + " fixed" : juce::String ("OFF"));
    dcOn.repaint();
    if (fold)
    {
        for (auto* k : { &dcAmount, &dcSens }) { k->s.setVisible (on == 1); k->l.setVisible (on == 1); }
        if (onFold) onFold();
    }
}

void TransientPanel::paint (juce::Graphics&) {}

void TransientPanel::resized()
{
    auto r = getLocalBounds();
    dcOn.setBounds (r.removeFromTop (26));
    for (auto* k : { &dcAmount, &dcSens })
    {
        auto row = r.removeFromTop (23);
        k->l.setBounds (row.removeFromLeft (84).translated (-4, 0));
        k->s.setBounds (row);
    }
}


//==============================================================================
ClarityEditor::ClarityEditor (ClarityAudioProcessor& p) : AudioProcessorEditor (&p), proc (p), view (p)
{
    const int w = juce::jlimit (ClarityMainView::baseW * 6 / 10, ClarityMainView::baseW * 2,
                                (int) proc.apvts.state.getProperty ("uiWidth", ClarityMainView::baseW));   // read before any resize
    addAndMakeVisible (view);
    setResizable (true, true);
    setResizeLimits (ClarityMainView::baseW * 6 / 10, ClarityMainView::baseH * 6 / 10,
                     ClarityMainView::baseW * 2, ClarityMainView::baseH * 2);
    getConstrainer()->setFixedAspectRatio ((double) ClarityMainView::baseW / (double) ClarityMainView::baseH);
    setSize (w, juce::roundToInt ((float) w * ClarityMainView::baseH / (float) ClarityMainView::baseW));
    ready = true;
}

void ClarityEditor::resized()
{
    const float scale = (float) getWidth() / (float) ClarityMainView::baseW;
    view.setBounds (0, 0, ClarityMainView::baseW, ClarityMainView::baseH);
    view.setTransform (juce::AffineTransform::scale (scale));
    if (ready) proc.apvts.state.setProperty ("uiWidth", getWidth(), nullptr);
}


//==============================================================================
AnalyzerView::AnalyzerView (ClarityAudioProcessor& p) : proc (p)
{
    auto box = [this] (juce::ComboBox& b, juce::Label& l, const juce::String& name, juce::StringArray items, int sel)
    {
        b.addItemList (items, 1); b.setSelectedItemIndex (sel, juce::dontSendNotification);
        b.setColour (juce::ComboBox::backgroundColourId, ClarityColours::panel.brighter (0.05f));
        b.setColour (juce::ComboBox::outlineColourId, ClarityColours::panelLine);
        b.setColour (juce::ComboBox::textColourId, ClarityColours::text);
        l.setText (name, juce::dontSendNotification); l.setFont (juce::Font (juce::FontOptions (10.0f)));
        addAndMakeVisible (b); addAndMakeVisible (l);
    };
    box (blockBox, blockL, "BLOCK", { "4096", "8192", "16384", "32768" }, 1);
    box (smoothBox, smoothL, "SMOOTH", { "Off", "1/12 oct", "1/6 oct", "1/3 oct", "Ear (ERB)" }, 4);
    box (slopeBox, slopeL, "SLOPE", { "0 dB/oct", "3 dB/oct", "4.5 dB/oct", "6 dB/oct" }, 2);
    box (avgBox, avgL, "AVERAGE", { "Fast", "300 ms", "1 s", "3 s" }, 1);
    box (chanBox, chanL, "CHANNEL", { "Mid + Side", "Mid", "Side", "Left", "Right" }, 0);
    box (rangeBox, rangeL, "RANGE", { "-60 dB", "-90 dB", "-120 dB" }, 1);
    for (auto* t : { &showIn, &showOut, &showHold })
    {
        t->setToggleState (true, juce::dontSendNotification);
        t->setColour (juce::ToggleButton::textColourId, ClarityColours::text);
        t->setColour (juce::ToggleButton::tickColourId, ClarityColours::accent);
        addAndMakeVisible (*t);
    }
    // Utility-style stereo section
    auto knob = [this] (K& k, const char* id, const juce::String& name, const juce::String& tip)
    {
        k.s.setSliderStyle (juce::Slider::LinearHorizontal);
        k.s.setTextBoxStyle (juce::Slider::TextBoxRight, false, 50, 15);
        k.s.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        k.s.setTooltip (tip);
        k.l.setText (name, juce::dontSendNotification); k.l.setFont (juce::Font (juce::FontOptions (10.0f)));
        addAndMakeVisible (k.s); addAndMakeVisible (k.l);
        k.a = std::make_unique<SA> (proc.apvts, id, k.s);
    };
    knob (width, ParamID::width, "WIDTH", "Stereo width above the bass-mono frequency (100 % = unchanged, up to 400 %). Changes only the room (reverb, "
          "diffuse layers): panned sources keep their place. For mono use the MONO button. LIVE changes the whole side signal.");
    knob (monoAmt, ParamID::monoAmt, "BASS MONO", "How much of the side signal below the frequency is removed (100 % = bass fully mono)");
    knob (monoHz, ParamID::monoHz, "BASS MONO FREQ", "Bass-mono split frequency (20-300 Hz). Linear phase in normal mode; LIVE keeps its own value (default 60 Hz)");
    knob (balance, ParamID::balance, "BALANCE", "Left / right balance");
    knob (midVol, ParamID::midVol, "MID VOLUME", "Level of the mid (centre) signal");
    knob (sideVol, ParamID::sideVol, "SIDE VOLUME", "Level of the side (stereo) signal");
    for (auto* b : { &eqMidBtn, &eqSideBtn })
    {
        b->setClickingTogglesState (true); b->setRadioGroupId (91); b->setComponentID ("block"); addAndMakeVisible (*b);
        b->setTooltip ("Choose which EQ the points on the spectrum edit (linear phase): high pass - bell - low pass. Click a point = band on/off, drag = move (switches it on), mouse wheel on the bell = Q, double-click = reset.");
    }
    eqMidBtn.setToggleState (true, juce::dontSendNotification);
    eqMidBtn.onClick  = [this] { if (eqMidBtn.getToggleState())  { eqTarget = 0; repaint(); } };
    eqSideBtn.onClick = [this] { if (eqSideBtn.getToggleState()) { eqTarget = 1; repaint(); } };
    if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (ParamID::monoSlope))) monoSlope.addItemList (c->choices, 1);
    monoSlope.setColour (juce::ComboBox::backgroundColourId, ClarityColours::panel.brighter (0.05f));
    monoSlope.setColour (juce::ComboBox::outlineColourId, ClarityColours::panelLine);
    monoSlope.setColour (juce::ComboBox::textColourId, ClarityColours::text);
    monoSlope.setTooltip ("Slope of the bass-mono filter. LIVE keeps its own value (default 12 dB/oct): its zero-latency filter turns the phase of panned sources, and a gentle slope keeps that small");
    addAndMakeVisible (monoSlope);
    attachBassMono (proc.apvts.getRawParameterValue (ParamID::liveMode)->load() > 0.5f);
    for (auto* b : { &monoBtn, &auditionBtn }) { b->setClickingTogglesState (true); b->setComponentID ("block"); addAndMakeVisible (*b); }
    monoBtn.setTooltip ("Whole signal mono");
    auditionBtn.setTooltip ("Listen to the bass band only (below the bass-mono frequency)");
    monoAtt = std::make_unique<BA> (proc.apvts, ParamID::monoAll, monoBtn);
    stereoOnBtn.setClickingTogglesState (true); stereoOnBtn.setComponentID ("block"); addAndMakeVisible (stereoOnBtn);
    stereoOnBtn.setTooltip ("Switch the whole stereo / Mid-Side EQ section on or off (off = no effect on the sound, latency stays)");
    stereoOnAtt = std::make_unique<BA> (proc.apvts, ParamID::stereoOn, stereoOnBtn);
    audAtt  = std::make_unique<BA> (proc.apvts, ParamID::audition, auditionBtn);
    aiReset.setComponentID ("block");
    aiReset.setTooltip ("AI CHECK measures everything since the last reset (play the whole song, then read). "
                        "Shimmer = share of 6-14 kHz energy (pro masters 1-3 %, AI 5-7 %). "
                        "Fog = spectral flatness 400 Hz-2 kHz (music 0.15-0.35, AI 0.45-0.65). "
                        "Bass S/M = side/mid energy below 200 Hz (pro 0.01-0.03, AI 0.05-0.15; fix with Bass Mono). "
                        "S/M = side/mid overall (typical -2..-7 dB, Suno mixes -11..-14 dB). "
                        "I / S / TP = integrated and short-term loudness (LUFS, BS.1770) and true peak. Click to start again.");
    aiReset.onClick = [this] { aiIn.reset(); aiOut.reset(); proc.resetLoudness(); repaint(); };
    addAndMakeVisible (aiReset);
    setMouseCursor (juce::MouseCursor::CrosshairCursor);
}

void AnalyzerView::attachBassMono (bool live)
{
    if (bassMonoLive == (int) live) return;
    bassMonoLive = (int) live;
    monoHz.a.reset(); monoSlopeAtt.reset();   // detach first: attaching must not write one mode's value into the other
    monoHz.a = std::make_unique<SA> (proc.apvts, live ? ParamID::monoHzLive : ParamID::monoHz, monoHz.s);
    monoSlopeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, live ? ParamID::monoSlopeLive : ParamID::monoSlope, monoSlope);
    monoHz.l.setText (live ? "BASS MONO FREQ (LIVE)" : "BASS MONO FREQ", juce::dontSendNotification);
}

void AnalyzerView::resized()
{
    auto r = getLocalBounds().reduced (12, 8);
    auto top = r.removeFromTop (44);
    juce::ComboBox* boxes[6] = { &blockBox, &smoothBox, &slopeBox, &avgBox, &chanBox, &rangeBox };
    juce::Label* labels[6] = { &blockL, &smoothL, &slopeL, &avgL, &chanL, &rangeL };
    const int bw = 74;
    for (int i = 0; i < 6; ++i)
    {
        labels[i]->setBounds (top.getX() + i * (bw + 6), top.getY(), bw, 14);
        boxes[i]->setBounds (top.getX() + i * (bw + 6), top.getY() + 16, bw, 24);
    }
    int tx = top.getX() + 6 * (bw + 6) + 4;
    for (auto* t : { &showIn, &showOut, &showHold }) { t->setBounds (tx, top.getY() + 16, 56, 24); tx += 56; }
    stereoArea = r.removeFromBottom (96);
    {
        auto a = stereoArea.reduced (10, 6);
        auto row1 = a.removeFromTop (42), row2 = a.withTrimmedTop (2);
        stereoOnBtn.setBounds (row1.getX(), row1.getY() + 15, 40, 24);
        monoBtn.setBounds (row1.getX() + 44, row1.getY() + 15, 46, 24);
        auditionBtn.setBounds (row1.getX() + 94, row1.getY() + 15, 62, 24);
        int x = row1.getX() + 160;
        const int sw = (row1.getRight() - x - 110) / 2;
        monoAmt.l.setBounds (x, row1.getY(), sw, 14); monoAmt.s.setBounds (x - 4, row1.getY() + 15, sw - 6, 24); x += sw;
        monoHz.l.setBounds (x, row1.getY(), sw, 14);  monoHz.s.setBounds (x - 4, row1.getY() + 15, sw - 6, 24); x += sw;
        monoSlope.setBounds (x + 4, row1.getY() + 15, 102, 24);
        eqMidBtn.setBounds (row2.getX(), row2.getY() + 15, 74, 24);
        eqSideBtn.setBounds (row2.getX() + 80, row2.getY() + 15, 76, 24);
        const int hw = (row2.getWidth() - 160) / 4;
        K* r2[4] = { &midVol, &sideVol, &width, &balance };
        for (int i = 0; i < 4; ++i)
        {
            r2[i]->l.setBounds (row2.getX() + 160 + i * hw, row2.getY(), hw, 14);
            r2[i]->s.setBounds (row2.getX() + 156 + i * hw, row2.getY() + 15, hw - 6, 24);
        }
    }
    r.removeFromBottom (2);
    aiArea = r.removeFromBottom (40);
    aiReset.setBounds (aiArea.getRight() - 58, aiArea.getY() + 9, 54, 22);
    r.removeFromBottom (2);
    plot = r.toFloat().reduced (30.0f, 4.0f).withTrimmedBottom (14.0f).withTrimmedLeft (4.0f);
}

float AnalyzerView::xForHz (float hz) const
{
    const float t = std::log (std::clamp (hz, kMinHz, kMaxHz) / kMinHz) / std::log (kMaxHz / kMinHz);
    return plot.getX() + t * plot.getWidth();
}
float AnalyzerView::hzForX (float x) const
{
    return kMinHz * std::pow (kMaxHz / kMinHz, std::clamp ((x - plot.getX()) / plot.getWidth(), 0.0f, 1.0f));
}
float AnalyzerView::yForDb (float db) const
{
    return plot.getY() + (topDb - db) / (topDb - bottomDb) * plot.getHeight();
}

void AnalyzerView::timerCallback()
{
    const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
    const float dt = lastTime > 0 ? (float) std::clamp (now - lastTime, 0.005, 0.2) : 1.0f / 30.0f;
    lastTime = now;

    settings.fftOrder = 12 + blockBox.getSelectedItemIndex();
    const float sm[5] = { 0.0f, 1.0f / 12.0f, 1.0f / 6.0f, 1.0f / 3.0f, -1.0f };   // -1: one ERB
    settings.smoothOct = sm[std::clamp (smoothBox.getSelectedItemIndex(), 0, 4)];
    const float sl[4] = { 0.0f, 3.0f, 4.5f, 6.0f };
    settings.slopeDb = sl[std::clamp (slopeBox.getSelectedItemIndex(), 0, 3)];
    const float av[4] = { 60.0f, 300.0f, 1000.0f, 3000.0f };
    settings.avgMs = av[std::clamp (avgBox.getSelectedItemIndex(), 0, 3)];
    const int ci = std::max (0, chanBox.getSelectedItemIndex());
    const bool ms = ci == 0;
    settings.channelMode = ms ? 0 : ci - 1;
    const float rg[3] = { -60.0f, -90.0f, -120.0f };
    bottomDb = rg[std::clamp (rangeBox.getSelectedItemIndex(), 0, 2)];

    refreshStereoState();
    if (showIn.getToggleState())  inSpec.update (proc.getCapture(), 0, settings, dt);
    if (showOut.getToggleState()) outSpec.update (proc.getCapture(), 1, settings, dt);
    if (ms)
    {
        auto side = settings; side.channelMode = 1;
        if (showIn.getToggleState())  inSide.update (proc.getCapture(), 0, side, dt);
        if (showOut.getToggleState()) outSide.update (proc.getCapture(), 1, side, dt);
    }
    aiIn.update (proc.getCapture(), 0);
    aiOut.update (proc.getCapture(), 1);
    repaint();
}

void AnalyzerView::paintAiCheck (juce::Graphics& g)
{
    using namespace ClarityColours;
    using R = clarity::AiCheck::Rating;
    auto a = aiArea.toFloat();
    g.setColour (bg.withAlpha (0.35f)); g.fillRoundedRectangle (a, 6.0f);
    auto ratingCol = [] (R r) { return r == R::good ? juce::Colour (0xff4cd486) : r == R::warn ? juce::Colour (0xffffc24d)
                                       : r == R::bad ? warn : textDim.withAlpha (0.5f); };
    auto fmtL = [] (float v) { return v < -150.0f ? juce::String ("--") : juce::String (v, 1); };
    g.setFont (juce::Font (juce::FontOptions (11.0f, juce::Font::bold)));
    g.setColour (textDim);
    g.drawText ("AI CHECK", a.getX() + 8, a.getY() + 2, 70, 18, juce::Justification::left);
    g.setFont (juce::Font (juce::FontOptions (10.0f)));
    g.drawText ("LUFS / dBTP", a.getX() + 8, a.getY() + 20, 70, 14, juce::Justification::left);

    const float x0 = a.getX() + 80;
    for (int row = 0; row < 2; ++row)
    {
        const auto& res = (row == 0 ? aiIn : aiOut).result();
        auto& ld = row == 0 ? proc.inLoud : proc.outLoud;
        const float y = a.getY() + 3 + row * 17.0f;
        float x = x0;
        g.setFont (juce::Font (juce::FontOptions (11.0f, juce::Font::bold)));
        g.setColour (row == 0 ? textDim : accent);
        g.drawText (row == 0 ? "IN" : "OUT", (int) x, (int) y, 30, 15, juce::Justification::left); x += 30;
        g.setFont (juce::Font (juce::FontOptions (11.0f)));
        g.setColour (text);
        const juce::String loud = "I " + fmtL (ld.integrated()) + "   S " + fmtL (ld.shortTerm()) + "   TP " + fmtL (ld.truePeakDb());
        g.drawText (loud, (int) x, (int) y, 150, 15, juce::Justification::left); x += 152;
        auto item = [&] (const juce::String& label, const juce::String& value, R r, float w)
        {
            g.setColour (ratingCol (r)); g.fillEllipse (x, y + 4.0f, 7.0f, 7.0f);
            g.setColour (textDim); g.drawText (label, (int) x + 10, (int) y, 70, 15, juce::Justification::left);
            const float lw = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), label) + 13.0f;
            g.setColour (text); g.drawText (value, (int) (x + lw), (int) y, (int) (w - lw), 15, juce::Justification::left);
            x += w;
        };
        const bool has = res.seconds > 0.0;
        item ("Shimmer", has ? juce::String (res.shimmerPct, 1) + "%" : "--", has ? res.shimmer : R::none, 88);
        item ("Fog", has && res.fogR != R::none ? juce::String (res.fog, 2) : "--", has ? res.fogR : R::none, 62);
        item ("Bass S/M", has && res.bass != R::none ? juce::String (res.bassSM, 3) : "--", has ? res.bass : R::none, 98);
        item ("S/M", ! has ? "--" : res.mono ? "mono" : juce::String (res.sideMidDb, 1) + "dB", has ? res.sideMid : R::none, 78);
    }
}

static juce::String noteName (float hz)
{
    if (hz <= 0) return {};
    const float midi = 69.0f + 12.0f * std::log2 (hz / 440.0f);
    const int n = juce::roundToInt (midi);
    const int cents = juce::roundToInt ((midi - (float) n) * 100.0f);
    static const char* names[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return juce::String (names[((n % 12) + 12) % 12]) + juce::String (n / 12 - 1)
           + (cents >= 0 ? " +" : " ") + juce::String (cents) + "c";
}

void AnalyzerView::paint (juce::Graphics& g)
{
    using namespace ClarityColours;
    auto area = getLocalBounds().toFloat();
    g.setColour (panel); g.fillRoundedRectangle (area, 8.0f);
    g.setColour (panelLine); g.drawRoundedRectangle (area.reduced (0.5f), 8.0f, 1.0f);
    g.setColour (bg.withAlpha (0.4f)); g.fillRect (plot);
    paintAiCheck (g);

    g.setFont (juce::Font (juce::FontOptions (10.5f)));
    // grid
    for (float f : { 30.0f, 50.0f, 100.0f, 200.0f, 300.0f, 500.0f, 1000.0f, 2000.0f, 3000.0f, 5000.0f, 10000.0f, 20000.0f })
    {
        const float x = xForHz (f);
        g.setColour (grid); g.drawVerticalLine ((int) x, plot.getY(), plot.getBottom());
        g.setColour (textDim);
        g.drawText (f >= 1000 ? juce::String ((int) (f / 1000)) + "k" : juce::String ((int) f),
                    juce::Rectangle<float> (x - 20, plot.getBottom() + 1, 40, 13), juce::Justification::centred);
    }
    for (float db = 0.0f; db >= bottomDb; db -= 6.0f)
    {
        const float y = yForDb (db);
        const bool major = std::fmod (-db, 12.0f) < 0.1f;
        g.setColour (db == 0.0f ? panelLine.brighter (0.4f) : (major ? grid.brighter (0.15f) : grid));
        g.drawHorizontalLine ((int) y, plot.getX(), plot.getRight());
        if (major)
        {
            g.setColour (textDim);
            g.drawText (juce::String ((int) db), juce::Rectangle<float> (plot.getX() - 34, y - 7, 30, 14), juce::Justification::centredRight);
        }
    }

    auto curve = [&] (const clarity::SpectrumComputer& sc, const std::vector<float>& v, bool closed)
    {
        juce::Path pth;
        for (int i = 0; i < sc.size(); ++i)
        {
            const float x = xForHz (sc.hzAt (i));
            const float y = juce::jlimit (plot.getY(), plot.getBottom(), yForDb (v[(size_t) i]));
            if (i == 0) { if (closed) { pth.startNewSubPath (x, plot.getBottom()); pth.lineTo (x, y); } else pth.startNewSubPath (x, y); }
            else pth.lineTo (x, y);
        }
        if (closed) { pth.lineTo (plot.getRight(), plot.getBottom()); pth.closeSubPath(); }
        return pth;
    };

    const bool ms = chanBox.getSelectedItemIndex() <= 0;
    const juce::Colour sideCol (0xffffa94d);
    g.saveState();
    g.reduceClipRegion (plot.toNearestInt());
    if (ms && showIn.getToggleState())
        { g.setColour (sideCol.withAlpha (0.30f)); g.strokePath (curve (inSide, inSide.curveDb(), false), juce::PathStrokeType (1.0f)); }
    if (showIn.getToggleState())
    {
        g.setColour (text.withAlpha (0.10f)); g.fillPath (curve (inSpec, inSpec.curveDb(), true));
        g.setColour (text.withAlpha (0.45f)); g.strokePath (curve (inSpec, inSpec.curveDb(), false), juce::PathStrokeType (1.2f));
    }
    if (showOut.getToggleState())
    {
        if (showHold.getToggleState())   // max hold under the live curves (click the plot to reset)
        {
            g.setColour (accent2.withAlpha (0.10f)); g.fillPath (curve (outSpec, outSpec.holdDb(), true));
            g.setColour (accent2.withAlpha (0.9f));  g.strokePath (curve (outSpec, outSpec.holdDb(), false), juce::PathStrokeType (1.2f));
            if (ms)
            {
                g.setColour (sideCol.withAlpha (0.55f));
                juce::Path hp = curve (outSide, outSide.holdDb(), false);
                juce::Path dashed; const float dl[2] = { 4.0f, 3.0f };
                juce::PathStrokeType (1.0f).createDashedStroke (dashed, hp, dl, 2);
                g.fillPath (dashed);
            }
        }
        g.setGradientFill (juce::ColourGradient (accent.withAlpha (0.25f), 0, plot.getY(), accent.withAlpha (0.02f), 0, plot.getBottom(), false));
        g.fillPath (curve (outSpec, outSpec.curveDb(), true));
        g.setColour (accent); g.strokePath (curve (outSpec, outSpec.curveDb(), false), juce::PathStrokeType (1.6f));
        if (ms)
        {
            g.setColour (sideCol.withAlpha (0.12f)); g.fillPath (curve (outSide, outSide.curveDb(), true));
            g.setColour (sideCol); g.strokePath (curve (outSide, outSide.curveDb(), false), juce::PathStrokeType (1.6f));
        }
    }
    // Mid/Side EQ curves (own scale: +-18 dB around the plot centre)
    if (stereoShownOn)
    {
        const auto sp = proc.currentStereo();
        g.setColour (text.withAlpha (0.12f));
        g.drawHorizontalLine ((int) yForGain (0.0f), plot.getX(), plot.getRight());
        for (int c = 0; c < 2; ++c)
        {
            const auto& e = c == 0 ? sp.mid : sp.side;
            juce::Path pth;
            for (int i = 0; i <= 300; ++i)
            {
                const float hz = kMinHz * std::pow (kMaxHz / kMinHz, (float) i / 300.0f);
                const float db = juce::jlimit (-24.0f, 24.0f, 20.0f * (float) std::log10 (std::max (1e-6, e.magnitude (hz))));
                const float x = xForHz (hz), y = yForGain (db);
                if (i == 0) pth.startNewSubPath (x, y); else pth.lineTo (x, y);
            }
            const juce::Colour col = c == 0 ? accent : sideCol;
            g.setColour (col.withAlpha (c == eqTarget ? 0.95f : 0.35f));
            g.strokePath (pth, juce::PathStrokeType (c == eqTarget ? 2.2f : 1.2f));
        }
        const juce::Colour col = eqTarget == 0 ? accent : sideCol;
        for (int nd = 0; nd < 3; ++nd)
        {
            const auto pt = nodePos (nd);
            const bool off = ! nodeOn (nd);
            const float rad = (nd == dragNode || nd == hoverNode) ? 7.5f : 5.5f;
            g.setColour (col.withAlpha (0.25f)); g.fillEllipse (pt.x - rad - 3, pt.y - rad - 3, (rad + 3) * 2, (rad + 3) * 2);
            g.setColour (off ? bg : col); g.fillEllipse (pt.x - rad, pt.y - rad, rad * 2, rad * 2);
            g.setColour (off ? col : bg); g.drawEllipse (pt.x - rad, pt.y - rad, rad * 2, rad * 2, 1.5f);
        }
        if (const int nd = dragNode >= 0 ? dragNode : hoverNode; nd >= 0)
        {
            const char* names[3] = { "High Pass", "Bell", "Low Pass" };
            auto* fp = proc.apvts.getParameter (ParamID::eq (eqTarget, nodeFreqId (nd)));
            juce::String t = juce::String (eqTarget == 0 ? "MID " : "SIDE ") + names[nd] + (nodeOn (nd) ? "  " : " (OFF)  ") + (fp ? fp->getCurrentValueAsText() : juce::String());
            if (nodeGainId (nd) != nullptr)
                t << "  " << proc.apvts.getParameter (ParamID::eq (eqTarget, nodeGainId (nd)))->getCurrentValueAsText();
            if (nd == 1) t << "  Q " << proc.apvts.getParameter (ParamID::eq (eqTarget, "BellQ"))->getCurrentValueAsText();
            const auto pt = nodePos (nd);
            auto box = juce::Rectangle<float> (pt.x + 12, pt.y - 24, 230, 18);
            if (box.getRight() > plot.getRight()) box.setX (pt.x - 242);
            g.setColour (bg.withAlpha (0.92f)); g.fillRoundedRectangle (box, 4.0f);
            g.setColour (text); g.setFont (juce::Font (juce::FontOptions (11.0f)));
            g.drawText (t, box, juce::Justification::centred);
        }
    }
    g.restoreState();
    if (ms)
    {
        g.setFont (juce::Font (juce::FontOptions (11.0f, juce::Font::bold)));
        g.setColour (accent);  g.drawText ("MID", juce::Rectangle<float> (plot.getX() + 8, plot.getY() + 4, 40, 14), juce::Justification::left);
        g.setColour (sideCol); g.drawText ("SIDE", juce::Rectangle<float> (plot.getX() + 44, plot.getY() + 4, 40, 14), juce::Justification::left);
    }
    {
        auto sa = stereoArea.toFloat();
        g.setColour (bg.withAlpha (0.35f)); g.fillRoundedRectangle (sa, 6.0f);
        // bass-mono frequency marker on the spectrum
        const float mh = proc.currentStereo().monoHz;
        g.setColour (sideCol.withAlpha (0.5f));
        const float xm = xForHz (mh);
        for (float y = plot.getY(); y < plot.getBottom(); y += 6.0f) g.drawVerticalLine ((int) xm, y, y + 3.0f);
    }

    // legend
    g.setFont (juce::Font (juce::FontOptions (11.0f, juce::Font::bold)));
    g.setColour (text.withAlpha (0.6f)); g.drawText ("IN", juce::Rectangle<float> (plot.getRight() - 140, plot.getY() + 4, 40, 14), juce::Justification::right);
    g.setColour (accent);                g.drawText ("OUT", juce::Rectangle<float> (plot.getRight() - 96, plot.getY() + 4, 40, 14), juce::Justification::right);
    g.setColour (accent2);               g.drawText ("HOLD", juce::Rectangle<float> (plot.getRight() - 50, plot.getY() + 4, 46, 14), juce::Justification::right);

    // hover readout
    if (plot.contains (mouse) && hoverNode < 0 && dragNode < 0)
    {
        g.setColour (text.withAlpha (0.25f));
        g.drawVerticalLine ((int) mouse.x, plot.getY(), plot.getBottom());
        g.drawHorizontalLine ((int) mouse.y, plot.getX(), plot.getRight());
        const float hz = hzForX (mouse.x);
        const float db = topDb - (mouse.y - plot.getY()) / plot.getHeight() * (topDb - bottomDb);
        auto valueAt = [&] (const clarity::SpectrumComputer& sc) {
            int best = 0; float bd = 1e9f;
            for (int i = 0; i < sc.size(); ++i) { const float d = std::abs (std::log (sc.hzAt (i) / hz)); if (d < bd) { bd = d; best = i; } }
            return sc.curveDb()[(size_t) best]; };
        juce::String line1 = (hz >= 1000 ? juce::String (hz / 1000.0f, 2) + " kHz" : juce::String (hz, 1) + " Hz") + "   " + noteName (hz);
        juce::String line2 = "Cursor " + juce::String (db, 1) + " dB";
        if (showIn.getToggleState())  line2 << "   In " << juce::String (valueAt (inSpec), 1);
        if (showOut.getToggleState()) line2 << (ms ? "   Mid " : "   Out ") << juce::String (valueAt (outSpec), 1);
        if (ms && showOut.getToggleState()) line2 << "   Side " << juce::String (valueAt (outSide), 1);
        auto box = juce::Rectangle<float> (mouse.x + 14, mouse.y + 10, 300, 36);
        if (box.getRight() > plot.getRight()) box.setX (mouse.x - 314);
        if (box.getBottom() > plot.getBottom()) box.setY (mouse.y - 46);
        g.setColour (bg.withAlpha (0.92f)); g.fillRoundedRectangle (box, 5.0f);
        g.setColour (panelLine); g.drawRoundedRectangle (box, 5.0f, 1.0f);
        g.setFont (juce::Font (juce::FontOptions (11.5f)));
        g.setColour (text); g.drawText (line1, box.reduced (8, 3).removeFromTop (15), juce::Justification::left);
        g.setColour (textDim); g.drawText (line2, box.reduced (8, 3).removeFromBottom (15), juce::Justification::left);
    }
}


void AnalyzerView::refreshStereoState()
{
    attachBassMono (proc.apvts.getRawParameterValue (ParamID::liveMode)->load() > 0.5f);
    const bool on = proc.apvts.getRawParameterValue (ParamID::stereoOn)->load() > 0.5f;
    if (on == stereoShownOn) return;
    stereoShownOn = on;
    for (juce::Component* c : { (juce::Component*) &monoBtn, (juce::Component*) &auditionBtn, (juce::Component*) &monoSlope,
                                (juce::Component*) &eqMidBtn, (juce::Component*) &eqSideBtn })
        { c->setEnabled (on); c->setAlpha (on ? 1.0f : 0.3f); }
    for (auto* k : { &width, &monoAmt, &monoHz, &balance, &midVol, &sideVol })
        { k->s.setEnabled (on); k->s.setAlpha (on ? 1.0f : 0.3f); k->l.setAlpha (on ? 1.0f : 0.3f); }
}

float AnalyzerView::yForGain (float db) const { return plot.getCentreY() - db / 18.0f * plot.getHeight() * 0.42f; }
float AnalyzerView::gainForY (float y) const { return juce::jlimit (-18.0f, 18.0f, (plot.getCentreY() - y) / (plot.getHeight() * 0.42f) * 18.0f); }
const char* AnalyzerView::nodeFreqId (int nd)
{
    static const char* ids[3] = { "LowCut", "BellFreq", "HighCut" };
    return ids[juce::jlimit (0, 2, nd)];
}
const char* AnalyzerView::nodeOnId (int nd)
{
    static const char* ids[3] = { "HpOn", "BellOn", "LpOn" };
    return ids[juce::jlimit (0, 2, nd)];
}
bool AnalyzerView::nodeOn (int nd) const { return proc.apvts.getRawParameterValue (ParamID::eq (eqTarget, nodeOnId (nd)))->load() > 0.5f; }
void AnalyzerView::setNodeOn (int nd, bool on)
{
    auto* prm = proc.apvts.getParameter (ParamID::eq (eqTarget, nodeOnId (nd)));
    prm->beginChangeGesture(); prm->setValueNotifyingHost (on ? 1.0f : 0.0f); prm->endChangeGesture();
}
const char* AnalyzerView::nodeGainId (int nd)
{
    static const char* ids[3] = { nullptr, "BellGain", nullptr };
    return ids[juce::jlimit (0, 2, nd)];
}
juce::Point<float> AnalyzerView::nodePos (int nd) const
{
    const float hz = proc.apvts.getRawParameterValue (ParamID::eq (eqTarget, nodeFreqId (nd)))->load();
    const float db = nodeGainId (nd) ? proc.apvts.getRawParameterValue (ParamID::eq (eqTarget, nodeGainId (nd)))->load() : 0.0f;
    return { xForHz (hz), yForGain (db) };
}
int AnalyzerView::hitNode (juce::Point<float> p) const
{
    for (int nd = 2; nd >= 0; --nd) if (nodePos (nd).getDistanceFrom (p) < 10.0f) return nd;
    return -1;
}
void AnalyzerView::mouseMove (const juce::MouseEvent& e)
{
    mouse = e.position;
    hoverNode = stereoShownOn ? hitNode (e.position) : -1;
    setMouseCursor (hoverNode >= 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::CrosshairCursor);
    repaint();
}
void AnalyzerView::mouseDown (const juce::MouseEvent& e)
{
    dragNode = stereoShownOn ? hitNode (e.position) : -1;
    downPos = e.position; dragged = false;
    if (dragNode >= 0)
    {
        proc.apvts.getParameter (ParamID::eq (eqTarget, nodeFreqId (dragNode)))->beginChangeGesture();
        if (nodeGainId (dragNode)) proc.apvts.getParameter (ParamID::eq (eqTarget, nodeGainId (dragNode)))->beginChangeGesture();
    }
    else if (plot.contains (e.position)) { inSpec.resetHold(); outSpec.resetHold(); inSide.resetHold(); outSide.resetHold(); }
}
void AnalyzerView::mouseDrag (const juce::MouseEvent& e)
{
    if (dragNode < 0) return;
    if (! dragged && e.position.getDistanceFrom (downPos) < 3.0f) return;   // a click, not a drag (yet)
    if (! dragged) { dragged = true; if (! nodeOn (dragNode)) setNodeOn (dragNode, true); }   // moving a band switches it on
    auto* f = proc.apvts.getParameter (ParamID::eq (eqTarget, nodeFreqId (dragNode)));
    f->setValueNotifyingHost (f->convertTo0to1 (hzForX (e.position.x)));
    if (nodeGainId (dragNode))
    {
        auto* gp = proc.apvts.getParameter (ParamID::eq (eqTarget, nodeGainId (dragNode)));
        gp->setValueNotifyingHost (gp->convertTo0to1 (gainForY (e.position.y)));
    }
    mouse = e.position; repaint();
}
void AnalyzerView::mouseUp (const juce::MouseEvent&)
{
    if (dragNode >= 0 && ! dragged) setNodeOn (dragNode, ! nodeOn (dragNode));   // click = band on / off
    if (dragNode >= 0)
    {
        proc.apvts.getParameter (ParamID::eq (eqTarget, nodeFreqId (dragNode)))->endChangeGesture();
        if (nodeGainId (dragNode)) proc.apvts.getParameter (ParamID::eq (eqTarget, nodeGainId (dragNode)))->endChangeGesture();
    }
    dragNode = -1;
}
void AnalyzerView::mouseDoubleClick (const juce::MouseEvent& e)
{
    const int nd = hitNode (e.position);
    if (nd < 0) return;
    auto reset = [this] (const char* what)
    {
        auto* prm = proc.apvts.getParameter (ParamID::eq (eqTarget, what));
        prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->getDefaultValue()); prm->endChangeGesture();
    };
    reset (nodeFreqId (nd));
    if (nodeGainId (nd)) reset (nodeGainId (nd));
    if (nd == 1) reset ("BellQ");
}
void AnalyzerView::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (hitNode (e.position) != 1) return;
    auto* q = proc.apvts.getParameter (ParamID::eq (eqTarget, "BellQ"));
    const float cur = q->convertFrom0to1 (q->getValue());
    q->beginChangeGesture();
    q->setValueNotifyingHost (q->convertTo0to1 (juce::jlimit (0.2f, 6.0f, cur * std::pow (1.25f, w.deltaY * 4.0f))));
    q->endChangeGesture();
}

//==============================================================================
static float toDb (float g) { return g > 1e-6f ? 20.0f * std::log10 (g) : -120.0f; }

void MeterStrip::timerCallback()
{
    const std::array<float, 2> pk[2] = { proc.inMeter.takePeak(), proc.outMeter.takePeak() };
    const std::array<float, 2> rm[2] = { proc.inMeter.takeRms(),  proc.outMeter.takeRms() };
    for (int g = 0; g < 2; ++g)
        for (int c = 0; c < 2; ++c)
        {
            auto& ch = m[(size_t) g][(size_t) c];
            const float p = toDb (pk[g][(size_t) c]), r = toDb (rm[g][(size_t) c]);
            ch.peakDb = p > ch.peakDb ? p : ch.peakDb - 1.2f;        // ~36 dB/s fall
            ch.rmsDb  = r > ch.rmsDb  ? ch.rmsDb + 0.5f * (r - ch.rmsDb) : ch.rmsDb - 0.8f;
            if (p >= ch.holdDb) { ch.holdDb = p; ch.holdAge = 0; }
            else if (++ch.holdAge > 45) ch.holdDb -= 0.6f;           // hold ~1.5 s, then fall
            holdDb[(size_t) g] = std::max (holdDb[(size_t) g], p);
            if (p > -0.01f) clip[(size_t) g] = true;
        }
    repaint();
}

void MeterStrip::paint (juce::Graphics& g)
{
    using namespace ClarityColours;
    auto area = getLocalBounds().toFloat();
    g.setColour (panel); g.fillRoundedRectangle (area, 8.0f);
    g.setColour (panelLine); g.drawRoundedRectangle (area.reduced (0.5f), 8.0f, 1.0f);

    const float top = area.getY() + 44.0f, bottom = area.getBottom() - 22.0f;
    const float minDb = -60.0f, maxDb = 6.0f;
    auto yFor = [&] (float db) { return bottom - (std::clamp (db, minDb, maxDb) - minDb) / (maxDb - minDb) * (bottom - top); };

    // scale
    g.setFont (juce::Font (juce::FontOptions (8.5f)));
    for (float db : { 6.0f, 0.0f, -6.0f, -12.0f, -18.0f, -24.0f, -36.0f, -48.0f, -60.0f })
    {
        const float y = yFor (db);
        g.setColour (db == 0.0f ? panelLine.brighter (0.6f) : grid);
        g.drawHorizontalLine ((int) y, area.getX() + 4, area.getRight() - 4);
    }

    const char* names[2] = { "IN", "OUT" };
    const float groupW = (area.getWidth() - 12.0f) / 2.0f;
    for (int gi = 0; gi < 2; ++gi)
    {
        const float gx = area.getX() + 6.0f + gi * groupW;
        // label + numeric peak hold + clip LED
        g.setFont (juce::Font (juce::FontOptions (9.5f, juce::Font::bold)));
        g.setColour (textDim); g.drawText (names[gi], juce::Rectangle<float> (gx, area.getY() + 4, groupW, 12), juce::Justification::centred);
        const float h = holdDb[(size_t) gi];
        g.setColour (clip[(size_t) gi] ? warn : (h > -6.0f ? juce::Colour (0xffffc857) : text));
        g.setFont (juce::Font (juce::FontOptions (9.0f)));
        g.drawText (h < -99 ? juce::String ("-inf") : juce::String (h, 1), juce::Rectangle<float> (gx, area.getY() + 16, groupW, 12), juce::Justification::centred);
        g.setColour (clip[(size_t) gi] ? warn : panelLine);
        g.fillRoundedRectangle (gx + 4, area.getY() + 31, groupW - 8, 5, 2.0f);

        const float barW = (groupW - 6.0f) / 2.0f;
        for (int c = 0; c < 2; ++c)
        {
            const auto& ch = m[(size_t) gi][(size_t) c];
            const float bx = gx + 2.0f + c * (barW + 2.0f);
            g.setColour (bg); g.fillRect (bx, top, barW, bottom - top);
            // RMS bar with colour zones
            const float yr = yFor (ch.rmsDb);
            juce::ColourGradient grad (accent, 0, bottom, warn, 0, yFor (maxDb), false);
            grad.addColour ((yFor (-12.0f) - yFor (maxDb)) > 0 ? 1.0 - (double) ((yFor (-12.0f) - yFor (maxDb)) / (bottom - yFor (maxDb))) : 0.6, accent);
            grad.addColour (1.0 - (double) ((yFor (-3.0f) - yFor (maxDb)) / (bottom - yFor (maxDb))), juce::Colour (0xffffc857));
            g.setGradientFill (grad);
            g.fillRect (bx, yr, barW, bottom - yr);
            // peak line + hold marker
            g.setColour (text.withAlpha (0.9f));
            g.fillRect (bx, yFor (ch.peakDb) - 1.0f, barW, 2.0f);
            g.setColour (ch.holdDb > -0.01f ? warn : text.withAlpha (0.6f));
            g.fillRect (bx, yFor (ch.holdDb) - 0.5f, barW, 1.0f);
        }
        g.setColour (textDim); g.setFont (juce::Font (juce::FontOptions (8.5f)));
        g.drawText ("L  R", juce::Rectangle<float> (gx, bottom + 3, groupW, 12), juce::Justification::centred);
    }
}

// ======================================================================= 1.5: SHAPER hub

//==============================================================================
static const juce::Colour shaperCols[3] = { bandCols[0], bandCols[1], bandCols[3] };
static const char* const shaperNames[3] = { "LOW", "MID", "HIGH" };

ShaperPanel::ShaperPanel (ClarityAudioProcessor& p) : proc (p), popup (p)
{
    auto toggle = [this] (juce::TextButton& t, const juce::String& id, std::unique_ptr<BA>& att, const char* look, const juce::String& tip)
    {
        t.setClickingTogglesState (true); t.setComponentID (id); t.setTooltip (tip);
        if (look != nullptr) t.getProperties().set ("look", look); else t.setComponentID ("block");
        addAndMakeVisible (t);
        att = std::make_unique<BA> (proc.apvts, id, t);
    };
    auto smallLabel = [this] (juce::Label& l, const juce::String& text, bool dimmed)
    {
        l.setText (text, juce::dontSendNotification);
        l.setFont (juce::Font (juce::FontOptions (dimmed ? 10.5f : 12.0f, dimmed ? juce::Font::bold : juce::Font::plain)));
        l.setColour (juce::Label::textColourId, dimmed ? ClarityColours::textDim : ClarityColours::text);
        l.setJustificationType (dimmed ? juce::Justification::centredLeft : juce::Justification::centredRight);
        addAndMakeVisible (l);
    };
    for (int b = 0; b < 3; ++b)
    {
        auto& C = cols[(size_t) b];
        C.range.getProperties().set ("look", "text");
        C.range.setComponentID ("range" + juce::String (b));
        C.range.setTooltip ("Click to change where the three bands are split.");
        C.range.onClick = [this, b] { popup.open (Popup::split, b, cols[(size_t) b].range.getBounds().getBottomLeft()); };
        addAndMakeVisible (C.range);

        setupK (C.ms, ParamID::sp (b, "MS"), "STEREO",
                "Where in the stereo image this band's dynamics / saturation / punch act. "
                "Mid+Side = everywhere. Right = more on the centre (vocals, kick, bass), \"Mid only\" = side untouched. "
                "Left = more on the sides (width, room), \"Side only\" = centre untouched. The unprocessed band itself is never changed.");
        setupK (C.ts, ParamID::sp (b, "TS"), "HITS/TAILS",
                "When in time this band's processing acts. Hits+Tails = always. "
                "Right = only on the hits (drum and syllable onsets), left = only on the tails between them (sustain, reverb, breaths).");
        setupK (C.trAtk, ParamID::sp (b, "TrAtk"), "PUNCH", "Hits of this band louder (+) or softer (-) - a transient shaper. "
                "Brings back drum and piano hits that AI generation smeared. Follows STEREO.");
        setupK (C.trSus, ParamID::sp (b, "TrSus"), "TAIL", "What rings on after each hit: louder / more room (+) or shorter and drier (-) - a transient shaper. Follows STEREO.");
        C.punchMore.setComponentID ("block");
        C.punchMore.setName ("punch" + juce::String (b));
        C.punchMore.setTooltip ("Shape of PUNCH: FOCUS, LENGTH and SOFT. Lit = something differs from the default.");
        C.punchMore.onClick = [this, b] { popup.open (Popup::punch, b, cols[(size_t) b].trAtk.s.getBounds().getBottomLeft()); };
        addAndMakeVisible (C.punchMore);

        toggle (C.dynOn, ParamID::sp (b, "DynOn"), C.dynOnAtt, "switch", "Band compressor on/off. Runs in front of the saturation. Its settings are kept while it is off.");
        const char* dirTips[4] = { "Classic compression: what is above the threshold gets quieter.",
                                   "Upward compression: quiet parts below the threshold are lifted (max +18 dB, nothing below UP FLOOR).",
                                   "Both at once: RATIO works downward, UP RATIO upward.",
                                   "Upward expansion: what is above the threshold gets louder (max +12 dB) - more life and punch for flat, squashed material." };
        const char* speedTips[3] = { "Slow and gentle, like an opto or tube compressor: vocals, bass, pads, whole mixes. The attack and release times follow the material.",
                                     "All-round, like a VCA compressor. The attack and release times follow the material.",
                                     "Fast and firm, like a FET or PWM compressor: drums and peaks. The attack and release times follow the material." };
        for (int k = 0; k < 4; ++k)
        {
            auto& d = C.dir[(size_t) k];
            d.setComponentID ("block"); addAndMakeVisible (d);
            d.setTooltip (dirTips[k]);
            d.onClick = [this, b, k] { setChoice (ParamID::sp (b, "DynDir"), k); refreshStates(); };
        }
        for (int k = 0; k < 3; ++k)
        {
            auto& sp = C.speed[(size_t) k];
            sp.setComponentID ("block"); addAndMakeVisible (sp);
            sp.setTooltip (speedTips[k]);
            sp.onClick = [this, b, k]
            {   // choosing a speed always means: the material sets the times
                setChoice (ParamID::sp (b, "DynSpeed"), k);
                for (auto* w : { "DynAutoAtt", "DynAutoRel" })
                {
                    auto* prm = proc.apvts.getParameter (ParamID::sp (b, w));
                    if (prm->getValue() < 0.5f) { prm->beginChangeGesture(); prm->setValueNotifyingHost (1.0f); prm->endChangeGesture(); }
                }
                refreshStates();
            };
        }
        setupK (C.thr, ParamID::sp (b, "DynThr"), "THRESH", "Threshold of the band compressor.");
        setupK (C.ratio, ParamID::sp (b, "DynRatio"), "RATIO", "How strong the dynamics work. In DUAL: the downward ratio. In EXPAND: 2:1 = 1 dB above the threshold becomes 2 dB.");
        setupK (C.dynRange, ParamID::sp (b, "DynRange"), "RANGE", "The most the level may change, up or down. Full = no limit (EXPAND: 12 dB).");
        setupK (C.upRatio, ParamID::sp (b, "DynUpRatio"), "UP RATIO", "Ratio of the upward part (quiet parts lifted), set separately from the downward RATIO.");
        setupK (C.floor, ParamID::sp (b, "DynFloor"), "UP FLOOR", "Below this level quiet parts are no longer lifted "
                "(the lift fades out over 12 dB). Keeps silence, noise and reverb tails down. Lower = lifts quieter parts too.");
        C.expert.setClickingTogglesState (true);
        C.expert.setComponentID ("expert" + juce::String (b));
        C.expert.getProperties().set ("look", "fold");
        C.expert.setTooltip ("Attack and release by hand. AUTO shows the times in use right now (attack / release).");
        const juce::Identifier openId ("uiExpert" + juce::String (b));
        C.expert.setToggleState ((bool) proc.apvts.state.getProperty (openId, false), juce::dontSendNotification);
        C.expert.onClick = [this, b, openId] { proc.apvts.state.setProperty (openId, cols[(size_t) b].expert.getToggleState(), nullptr); refreshStates(); };
        addAndMakeVisible (C.expert);
        setupK (C.att, ParamID::sp (b, "DynAtt"), "ATTACK", "Attack time, set by hand.");
        setupK (C.rel, ParamID::sp (b, "DynRel"), "RELEASE", "Release time, set by hand.");
        toggle (C.autoAtt, ParamID::sp (b, "DynAutoAtt"), C.autoAttAtt, nullptr, "Attack follows the material: short on spiky sounds, longer on dense ones. SLOW / MEDIUM / FAST sets the range.");
        toggle (C.autoRel, ParamID::sp (b, "DynAutoRel"), C.autoRelAtt, nullptr, "Release follows the material: fast after short peaks, slow after long loud parts. SLOW / MEDIUM / FAST sets the range.");
        smallLabel (C.attNow, {}, false); smallLabel (C.relNow, {}, false);

        toggle (C.satOn, ParamID::sp (b, "On"), C.satOnAtt, "switch", "Band saturation / clipper on/off. Its settings are kept while it is off.");
        if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (ParamID::sp (b, "Curve")))) C.curve.addItemList (c->choices, 1);
        styleBox (C.curve); addAndMakeVisible (C.curve);
        C.curve.setTooltip ("Curve of the saturation. Soft Clip / Hard Clip = this band's clipper (ceiling under \"...\").");
        C.curveAtt = std::make_unique<CA> (proc.apvts, ParamID::sp (b, "Curve"), C.curve);
        C.details.setComponentID ("block");
        C.details.setName ("details" + juce::String (b));
        C.details.setTooltip ("Curve display, ceiling, mix, added 2nd / 3rd harmonic and the amount of even harmonics. Lit = something differs from the default.");
        C.details.onClick = [this, b] { popup.open (Popup::saturation, b, cols[(size_t) b].satOn.getBounds().getTopLeft()); };
        addAndMakeVisible (C.details);
        smallLabel (C.harmL, "HARM", true);
        setupHarmButtons (*this, proc.apvts, C.harm, b);
        setupK (C.drive, ParamID::sp (b, "Drive"), "DRIVE", "Saturation drive.");
        setupK (C.out, ParamID::sp (b, "Out"), "OUTPUT", "Band output level.");
    }
    toggle (clipOn, ParamID::clipOn, clipOnAtt, "switch", "Output clipper on the sum of all bands: catches the peaks the three bands create together, "
            "so the output never exceeds the ceiling.");
    if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (ParamID::clipMode))) clipMode.addItemList (c->choices, 1);
    styleBox (clipMode); addAndMakeVisible (clipMode);
    clipModeAtt = std::make_unique<CA> (proc.apvts, ParamID::clipMode, clipMode);
    setupK (clipCeil, ParamID::clipCeil, "CEILING", "Highest level that leaves the SHAPER.");
    setupK (clipLook, ParamID::clipLook, "LOOKAHEAD", "0 = pure clipper. 0.5-1.5 ms transparent (master / drums), 2-5 ms smoother. Latency stays constant.");
    suggestBtn.setComponentID ("block");
    suggestBtn.setTooltip ("Use the look-ahead measured from the rise time of the peaks that hit the ceiling.");
    suggestBtn.onClick = [this]
    {
        auto* prm = proc.apvts.getParameter (ParamID::clipLook);
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->convertTo0to1 (std::round (proc.suggestedLookMs() * 20.0f) / 20.0f));
        prm->endChangeGesture();
    };
    addAndMakeVisible (suggestBtn);
    addChildComponent (popup);
}

void ShaperPanel::setupK (K& k, const juce::String& id, const juce::String& name, const juce::String& tip)
{
    setupParamKnob (*this, proc.apvts, k.s, k.l, k.a, id, name, { false, 56, 10.5f, true, true }, tip);
}

void ShaperPanel::setChoice (const juce::String& id, int index)
{
    if (auto* prm = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id)))
    {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->convertTo0to1 ((float) index));
        prm->endChangeGesture();
    }
}

int ShaperPanel::choice (int band, const char* what) const
{
    return juce::roundToInt (proc.apvts.getRawParameterValue (ParamID::sp (band, what))->load());
}

void ShaperPanel::timerCallback()
{
    auto msText = [] (float v) { return juce::String (v, v < 10.0f ? 1 : 0) + " ms"; };
    for (int b = 0; b < 3; ++b)
    {
        auto& C = cols[(size_t) b];
        const float v = proc.takeShaperDynDb (b);
        C.shownDyn = std::abs (v) > std::abs (C.shownDyn) * 0.92f ? v : C.shownDyn * 0.92f;
        if (! C.dynOn.getToggleState()) continue;
        repaint (C.meter);
        const bool aA = C.autoAtt.getToggleState(), aR = C.autoRel.getToggleState();
        const float a = proc.shaperDynAttackMs (b), r = proc.shaperDynReleaseMs (b);
        const bool known = a > 0.0f && r > 0.0f;
        C.attNow.setText (known ? msText (a) : juce::String ("-"), juce::dontSendNotification);
        C.relNow.setText (known ? msText (r) : juce::String ("-"), juce::dontSendNotification);
        const juce::String info = ! aA && ! aR ? juce::String ("MANUAL")
                                : juce::String (aA && aR ? "AUTO " : "AUTO + MANUAL ") + (known && aA && aR ? msText (a) + " / " + msText (r) : juce::String());
        if (C.expert.getProperties()["info"].toString() != info) { C.expert.getProperties().set ("info", info); C.expert.repaint(); }
    }
    suggestBtn.setButtonText ("USE " + juce::String (proc.suggestedLookMs(), 2) + " ms");
    if (popup.isVisible()) popup.repaint (popup.curveArea);
    refreshStates();
}

void ShaperPanel::refreshStates()
{
    std::vector<int> st { sectionOn ? 1 : 0, proc.apvts.getRawParameterValue (ParamID::clipOn)->load() > 0.5f ? 1 : 0 };
    const auto xo = proc.currentShaper().xoverHz;
    for (float x : xo) st.push_back (juce::roundToInt (x));
    for (int b = 0; b < 3; ++b)
    {
        for (auto* w : { "DynOn", "On", "DynDir", "DynSpeed", "DynAutoAtt", "DynAutoRel", "Harm" }) st.push_back (choice (b, w));
        int changed = 0;
        for (auto* w : { "Ceil", "Mix", "H2", "H3", "AsymAmt" })
            if (auto* prm = proc.apvts.getParameter (ParamID::sp (b, w))) if (std::abs (prm->getValue() - prm->getDefaultValue()) > 1.0e-4f) changed = 1;
        st.push_back (changed);
        int shaped = 0;
        for (auto* w : { "TrFocus", "TrLen", "TrSoft" })
            if (auto* prm = proc.apvts.getParameter (ParamID::sp (b, w))) if (std::abs (prm->getValue() - prm->getDefaultValue()) > 1.0e-4f) shaped = 1;
        st.push_back (shaped);
        st.push_back (cols[(size_t) b].expert.getToggleState() ? 1 : 0);
    }
    if (st == last) return;
    last = st;
    const juce::String lo (juce::roundToInt (xo[0])), hi (juce::roundToInt (xo[1]));
    const juce::String ranges[3] = { "< " + lo + " Hz", lo + " - " + hi + " Hz", "> " + hi + " Hz" };
    for (int b = 0; b < 3; ++b)
    {
        auto& C = cols[(size_t) b];
        const int* v = st.data() + 4 + b * 10;
        C.range.setButtonText (ranges[b]);
        C.dynOn.getProperties().set ("info", v[0] ? "" : "OFF");
        C.satOn.getProperties().set ("info", v[1] ? "" : "OFF");
        const bool anyAuto = v[4] || v[5];
        for (int k = 0; k < 4; ++k) C.dir[(size_t) k].setToggleState (v[2] == k, juce::dontSendNotification);
        for (int k = 0; k < 3; ++k)
        {
            C.speed[(size_t) k].setToggleState (anyAuto && v[3] == k, juce::dontSendNotification);   // both times manual: no speed is active
        }
        showHarm (C.harm, v[6]);
        C.details.setToggleState (v[7] == 1, juce::dontSendNotification);
        C.punchMore.setToggleState (v[8] == 1, juce::dontSendNotification);
    }
    for (auto* c : getChildren()) if (c != &popup) dim (*c, sectionOn);
    resized();
    repaint();
}

void ShaperPanel::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    g.setColour (panel); g.fillRoundedRectangle (area, 8.0f);
    g.setColour (panelLine); g.drawRoundedRectangle (area.reduced (0.5f), 8.0f, 1.0f);
    for (int b = 0; b < 3; ++b)
    {
        auto& C = cols[(size_t) b];
        const auto c = C.area.toFloat();
        g.setColour (shaperCols[b].withAlpha (sectionOn ? 1.0f : 0.3f)); g.fillRoundedRectangle (c.withHeight (3.0f), 1.5f);
        g.setFont (juce::Font (juce::FontOptions (12.0f, juce::Font::bold)));
        g.drawText (shaperNames[b], c.withHeight (24).translated (0, 3), juce::Justification::centredLeft);
        g.setColour (panelLine);
        for (int y : C.lines) g.drawHorizontalLine (y, c.getX(), c.getRight());
        if (! C.dynOn.getToggleState()) continue;
        // gain change of the dynamics: cut red to the left, boost teal to the right
        auto mm = C.meter.toFloat();
        auto txt = mm.removeFromRight (50.0f);
        auto m = mm.withSizeKeepingCentre (mm.getWidth(), 4.0f);
        g.setColour (bg); g.fillRoundedRectangle (m, 2.0f);
        const float v = std::clamp (C.shownDyn / 18.0f, -1.0f, 1.0f), half = m.getWidth() * 0.5f, mid = m.getCentreX();
        g.setColour (v < 0 ? warn : accent);
        g.fillRect (juce::Rectangle<float> (v < 0 ? mid + v * half : mid, m.getY(), std::abs (v) * half, m.getHeight()));
        g.setColour (textDim); g.drawVerticalLine ((int) mid, m.getY() - 2.0f, m.getBottom() + 2.0f);
        g.setFont (juce::Font (juce::FontOptions (10.0f)));
        g.drawText ((C.shownDyn > 0.05f ? "+" : "") + juce::String (C.shownDyn, 1) + " dB", txt, juce::Justification::centredRight);
    }
    g.setColour (panelLine); g.drawHorizontalLine (clipLine, 12.0f, (float) getWidth() - 12.0f);
}

void ShaperPanel::resized()
{
    popup.setBounds (getLocalBounds());
    auto r = getLocalBounds().reduced (12, 8);
    {   // output clipper: one line along the bottom, details only while it is on
        auto c = r.removeFromBottom (28);
        clipLine = c.getY() - 3;
        r.removeFromBottom (6);
        const bool on = clipOn.getToggleState();
        clipOn.setBounds (c.removeFromLeft (100).withSizeKeepingCentre (100, 26));
        for (juce::Component* k : { (juce::Component*) &clipMode, (juce::Component*) &clipCeil.s, (juce::Component*) &clipCeil.l,
                                    (juce::Component*) &clipLook.s, (juce::Component*) &clipLook.l, (juce::Component*) &suggestBtn }) k->setVisible (on);
        clipMode.setBounds (c.removeFromLeft (76).reduced (0, 1)); c.removeFromLeft (10);
        suggestBtn.setBounds (c.removeFromRight (82).reduced (0, 1)); c.removeFromRight (8);
        auto a = c.removeFromLeft (c.getWidth() * 47 / 100);
        clipCeil.l.setBounds (a.removeFromLeft (58)); clipCeil.s.setBounds (a);
        c.removeFromLeft (6);
        clipLook.l.setBounds (c.removeFromLeft (76)); clipLook.s.setBounds (c);
    }
    constexpr int gap = 12, titleH = 28, sep = 7;
    const int cw = (r.getWidth() - 2 * gap) / 3;

    // One row height for all bands: as tall as the fullest band allows
    int rowH = 52;
    for (auto& C : cols)
    {
        int rows = 7, fixed = titleH + 3 * sep;     // 4 focus rows, two switches, output
        if (C.dynOn.getToggleState())
        {
            const bool up = C.dir[1].getToggleState(), dual = C.dir[2].getToggleState();
            rows += 6 + (dual ? 1 : 0) + (up || dual ? 1 : 0) + (C.expert.getToggleState() ? 2 : 0);
        }
        if (C.satOn.getToggleState()) rows += 2;
        rowH = std::min (rowH, (r.getHeight() - fixed) / rows);
    }
    const int btnH = std::min (rowH - 2, 26);

    for (int b = 0; b < 3; ++b)
    {
        auto& C = cols[(size_t) b];
        C.area = juce::Rectangle<int> (r.getX() + b * (cw + gap), r.getY(), cw, r.getHeight());
        auto c = C.area;
        auto title = c.removeFromTop (titleH);
        C.range.setBounds (title.withTrimmedLeft (50).withTrimmedTop (3).withHeight (24));

        constexpr int labelW = 66;
        auto show = [] (K& k, bool on) { k.s.setVisible (on); k.l.setVisible (on); };
        auto place = [&] (K& k) { auto row = c.removeFromTop (rowH); k.l.setBounds (row.removeFromLeft (labelW).translated (-4, 0)); k.s.setBounds (row); };
        auto button = [btnH] (juce::Component& t, juce::Rectangle<int> cell) { t.setBounds (cell.withSizeKeepingCentre (cell.getWidth(), btnH)); };
        auto segment = [&] (auto& t, juce::Rectangle<int> cell)
        {
            const int w = cell.getWidth(), n = (int) t.size();
            for (int k = 0; k < n; ++k) button (t[(size_t) k], { cell.getX() + k * w / n, cell.getY(), (k + 1) * w / n - k * w / n - (k < n - 1 ? 2 : 0), cell.getHeight() });
        };
        auto line = [&] (int i) { C.lines[(size_t) i] = c.getY() + sep / 2; c.removeFromTop (sep); };

        {   // output keeps its place at the bottom
            auto row = c.removeFromBottom (rowH);
            C.out.l.setBounds (row.removeFromLeft (labelW).translated (-4, 0)); C.out.s.setBounds (row);
            c.removeFromBottom (sep); C.lines[2] = c.getBottom() + sep / 2;
        }
        for (auto* k : { &C.ms, &C.ts, &C.trAtk, &C.trSus }) place (*k);
        {   // "..." at the end of the PUNCH row
            auto row = C.trAtk.s.getBounds();
            button (C.punchMore, row.removeFromRight (26)); row.removeFromRight (3);
            C.trAtk.s.setBounds (row);
        }
        line (0);

        // dynamics
        const bool dyn = C.dynOn.getToggleState(), up = C.dir[1].getToggleState(), dual = C.dir[2].getToggleState();
        const bool ex = dyn && C.expert.getToggleState(), aA = C.autoAtt.getToggleState(), aR = C.autoRel.getToggleState();
        for (auto* k : { &C.thr, &C.ratio, &C.dynRange }) show (*k, dyn);
        show (C.upRatio, dyn && dual); show (C.floor, dyn && (up || dual));
        C.expert.setVisible (dyn);
        for (auto& t : C.dir) t.setVisible (dyn);
        for (auto& t : C.speed) t.setVisible (dyn);
        C.att.l.setVisible (ex); C.rel.l.setVisible (ex); C.autoAtt.setVisible (ex); C.autoRel.setVisible (ex);
        C.att.s.setVisible (ex && ! aA); C.rel.s.setVisible (ex && ! aR); C.attNow.setVisible (ex && aA); C.relNow.setVisible (ex && aR);
        auto hdr = c.removeFromTop (rowH);
        if (! dyn) button (C.dynOn, hdr);
        else
        {
            button (C.dynOn, hdr.removeFromLeft (92));
            hdr.removeFromLeft (8); C.meter = hdr;
            segment (C.dir, c.removeFromTop (rowH));
            segment (C.speed, c.removeFromTop (rowH));
            place (C.thr); place (C.ratio);
            if (dual) place (C.upRatio);
            place (C.dynRange);
            if (up || dual) place (C.floor);
            button (C.expert, c.removeFromTop (rowH));
            if (ex)
            {
                auto timeRow = [&] (K& k, juce::TextButton& au, juce::Label& now)
                {
                    auto row = c.removeFromTop (rowH);
                    k.l.setBounds (row.removeFromLeft (58).translated (-4, 0));
                    button (au, row.removeFromLeft (40)); row.removeFromLeft (6);
                    k.s.setBounds (row); now.setBounds (row);
                };
                timeRow (C.att, C.autoAtt, C.attNow); timeRow (C.rel, C.autoRel, C.relNow);
            }
        }
        line (1);

        // saturation
        const bool sat = C.satOn.getToggleState();
        show (C.drive, sat); C.curve.setVisible (sat); C.details.setVisible (sat); C.harmL.setVisible (sat);
        for (auto& t : C.harm) t.setVisible (sat);
        hdr = c.removeFromTop (rowH);
        if (! sat) button (C.satOn, hdr);
        else
        {
            button (C.satOn, hdr.removeFromLeft (106));
            button (C.details, hdr.removeFromRight (26)); hdr.removeFromRight (3);
            button (C.curve, hdr);
            auto row = c.removeFromTop (rowH);
            C.harmL.setBounds (row.removeFromLeft (labelW).translated (-4, 0));
            segment (C.harm, row);
            place (C.drive);
        }
    }
}

//==============================================================================
void ShaperPanel::Popup::open (Kind what, int forBand, juce::Point<int> anchor)
{
    kind = what; band = forBand;
    struct Row { juce::String id, name, tip; };
    std::vector<Row> def;
    if (kind == split)
        def = { { ParamID::shX (0), "LOW | MID", "Split between the LOW and the MID band." },
                { ParamID::shX (1), "MID | HIGH", "Split between the MID and the HIGH band." } };
    else if (kind == punch)
        def = { { ParamID::sp (band, "TrFocus"), "FOCUS", "Only clear hits are shaped, weaker ones are left alone. 0 % = every hit." },
                { ParamID::sp (band, "TrLen"), "LENGTH", "How long a hit is shaped: short = only the click, long = the body too." },
                { ParamID::sp (band, "TrSoft"), "SOFT", "Rounds the very first edge of a boosted hit. 0 % = hard." } };
    else
        def = { { ParamID::sp (band, "Ceil"), "CEILING", "Level at which the curve limits: lower = clips earlier." },
                { ParamID::sp (band, "Mix"), "MIX", "Dry / wet of this band's saturation." },
                { ParamID::sp (band, "H2"), "ADD 2ND", "Adds a 2nd harmonic at any level (warm)." },
                { ParamID::sp (band, "H3"), "ADD 3RD", "Adds a 3rd harmonic at any level (edge)." },
                { ParamID::sp (band, "AsymAmt"), "EVEN AMT", "EVEN / BOTH only: how strong the even harmonics are. ODD ignores it." } };
    const int curveH = kind == saturation ? 96 : 0, w = 250, hgt = 32 + curveH + (int) def.size() * 26 + 8;
    box = juce::Rectangle<int> (anchor.x, kind != saturation ? anchor.y + 2 : anchor.y - hgt - 4, w, hgt).constrainedWithin (getLocalBounds().reduced (6));
    auto r = box.reduced (12, 0).withTrimmedTop (32);
    curveArea = r.removeFromTop (curveH).withTrimmedBottom (curveH > 0 ? 8 : 0);
    for (size_t i = 0; i < rows.size(); ++i)
    {
        auto& k = rows[i];
        const bool used = i < def.size();
        k.a.reset();   // detach first: the new range and value must not reach the old parameter
        k.s.setVisible (used); k.l.setVisible (used);
        if (! used) continue;
        setupParamKnob (*this, proc.apvts, k.s, k.l, k.a, def[i].id, def[i].name, { false, 60, 10.5f, true, true }, def[i].tip);
        auto row = r.removeFromTop (26);
        k.l.setBounds (row.removeFromLeft (76).translated (-4, 0)); k.s.setBounds (row);
    }
    setVisible (true); toFront (false); repaint();
}

void ShaperPanel::Popup::paint (juce::Graphics& g)
{
    g.fillAll (bg.withAlpha (0.45f));
    const auto b = box.toFloat();
    const auto col = kind == split ? accent : shaperCols[band];
    g.setColour (panel.brighter (0.05f)); g.fillRoundedRectangle (b, 8.0f);
    g.setColour (col.withAlpha (0.6f)); g.drawRoundedRectangle (b.reduced (0.5f), 8.0f, 1.0f);
    g.setColour (col); g.setFont (juce::Font (juce::FontOptions (11.0f, juce::Font::bold)));
    g.drawText (kind == split ? juce::String ("BAND SPLIT") : juce::String (shaperNames[band]) + (kind == punch ? "  PUNCH" : "  SATURATION"), b.reduced (12.0f, 0.0f).withHeight (30.0f), juce::Justification::centredLeft);
    if (kind != saturation) return;
    const auto r = curveArea.toFloat();
    g.setColour (bg); g.fillRoundedRectangle (r, 4.0f);
    g.setColour (grid);
    g.drawHorizontalLine ((int) r.getCentreY(), r.getX(), r.getRight());
    g.drawVerticalLine ((int) r.getCentreX(), r.getY(), r.getBottom());
    const auto sb = proc.currentShaper().band[(size_t) band];
    juce::Path pth;
    for (int i = 0; i <= 120; ++i)
    {
        const float x = -1.0f + (float) i / 60.0f, y = std::clamp (clarity::ShaperStage::transfer (x, sb), -1.3f, 1.3f);
        const juce::Point<float> pt (r.getX() + (x + 1.0f) * 0.5f * r.getWidth(), r.getCentreY() - y / 1.3f * r.getHeight() * 0.5f);
        if (i == 0) pth.startNewSubPath (pt); else pth.lineTo (pt);
    }
    g.setColour (col); g.strokePath (pth, juce::PathStrokeType (1.8f));
}
