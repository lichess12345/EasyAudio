// CLEAN page: spectrum, reduction curve and the four WEIGHT nodes.
#include "ReductionGraph.h"
#include <cmath>

using namespace ClarityColours;
using namespace ui;

ReductionGraph::ReductionGraph (ClarityAudioProcessor& p) : proc (p)
{
    red.fill (0.0f); peak.fill (0.0f);
    setMouseCursor (juce::MouseCursor::CrosshairCursor);
    startTimerHz (30);
}

void ReductionGraph::resized() { plot = getLocalBounds().toFloat().reduced (36.0f, 18.0f).withTrimmedBottom (6.0f); }

// upper 28% = band-weight zone, below = reduction (0 .. -range)
float ReductionGraph::yForRed (float db) const
{
    const float range = value (proc.apvts, ParamID::range);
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
    const float hz  = value (proc.apvts, ParamID::nodeFreq (i));
    const float amt = value (proc.apvts, ParamID::nodeAmt (i));
    return { xForHz (plot, hz), yForWeight (1.0f + amt) };
}

int ReductionGraph::hitNode (juce::Point<float> pt) const
{
    for (int i = 0; i < 4; ++i)
        if (nodePos (i).getDistanceFrom (pt) < 10.0f) return i;
    return -1;
}

void ReductionGraph::timerCallback()
{
    setAlpha (isOn (proc.apvts, ParamID::cleanOn) ? 1.0f : 0.35f);
    const int version = proc.displayVersion();
    const bool fresh = version != lastVersion;
    lastVersion = version;

    for (int i = 0; i < numPts; ++i)
    {
        // sample the (interpolated) reduction across the display cell, keep the deepest cut
        float r = 0.0f;
        for (int k = 0; k <= 4; ++k)
        {
            const float f = minHz * std::pow (maxHz / minHz, ((float) i + (float) k * 0.25f) / numPts);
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

    const float range = value (proc.apvts, ParamID::range);
    const float y0 = yForRed (0.0f);
    g.setFont (plainFont (11.0f));

    // weight zone tint
    g.setColour (bg.withAlpha (0.35f));
    g.fillRect (juce::Rectangle<float> (plot.getX(), plot.getY(), plot.getWidth(), y0 - plot.getY()));

    // frequency grid
    for (float f : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f, 20000.0f })
    {
        const float x = xForHz (plot, f);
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
            sp.lineTo (xForHz (plot, spectrum.hzAt (i)), plot.getBottom() - t * (plot.getBottom() - y0));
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
            const float hz = minHz * std::pow (maxHz / minHz, (float) i / 200.0f);
            const float y = yForWeight (clarity::SpectralEngine::bandWeight (hz, p));
            if (i == 0) wp.startNewSubPath (xForHz (plot, hz), y); else wp.lineTo (xForHz (plot, hz), y);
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
        const float hz = value (proc.apvts, ParamID::nodeFreq (n));
        const float amt = value (proc.apvts, ParamID::nodeAmt (n));
        const auto pt = nodePos (n);
        const juce::String s = (hz >= 1000 ? juce::String (hz / 1000.0f, 2) + " kHz" : juce::String ((int) hz) + " Hz")
                               + "   " + (amt >= 0 ? "+" : "") + juce::String (juce::roundToInt (amt * 100)) + " %";
        auto box = juce::Rectangle<float> (pt.x + 12, pt.y - 22, 120, 18);
        if (box.getRight() > plot.getRight()) box.setX (pt.x - 132);
        g.setColour (bg.withAlpha (0.9f)); g.fillRoundedRectangle (box, 4.0f);
        g.setColour (text); g.drawText (s, box, juce::Justification::centred);
    }

    // header readout
    g.setFont (boldFont (12.0f));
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

// A node is dragged in two directions: frequency and weight.
static juce::StringArray nodeIds (int node) { return { ParamID::nodeFreq (node), ParamID::nodeAmt (node) }; }

void ReductionGraph::mouseDown (const juce::MouseEvent& e)
{
    dragNode = hitNode (e.position);
    if (dragNode >= 0) beginDrag (proc.apvts, nodeIds (dragNode));
}

void ReductionGraph::mouseDrag (const juce::MouseEvent& e)
{
    if (dragNode < 0) return;
    dragTo (proc.apvts, ParamID::nodeFreq (dragNode), hzForX (plot, e.position.x));
    dragTo (proc.apvts, ParamID::nodeAmt (dragNode), weightForY (e.position.y) - 1.0f);
    repaint();
}

void ReductionGraph::mouseUp (const juce::MouseEvent&)
{
    if (dragNode >= 0) endDrag (proc.apvts, nodeIds (dragNode));
    dragNode = -1;
}

void ReductionGraph::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (const int node = hitNode (e.position); node >= 0) setValue (proc.apvts, ParamID::nodeAmt (node), 0.0f);
}

void ReductionGraph::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (const int node = hitNode (e.position); node >= 0)
        setValue (proc.apvts, ParamID::nodeAmt (node), value (proc.apvts, ParamID::nodeAmt (node)) + w.deltaY * 0.25f);
}
