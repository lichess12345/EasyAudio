// ANALYZER page: curves, AI CHECK row, stereo section and the draggable Mid/Side EQ.
#include "AnalyzerView.h"
#include <cmath>

using namespace ClarityColours;
using namespace ui;

AnalyzerView::AnalyzerView (ClarityAudioProcessor& p) : proc (p)
{
    auto box = [this] (juce::ComboBox& b, juce::Label& l, const juce::String& name, juce::StringArray items, int sel)
    {
        b.addItemList (items, 1); b.setSelectedItemIndex (sel, juce::dontSendNotification);
        styleBox (b);
        l.setText (name, juce::dontSendNotification);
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
    // stereo section
    attach (*this, proc.apvts, stereoPower, ParamID::stereoOn, "switch", "Switch the whole stereo / Mid-Side EQ section on or off (off = no effect on the sound, latency stays)");
    attach (*this, proc.apvts, mono, ParamID::monoAll, "block", "Whole signal mono");
    attach (*this, proc.apvts, audition, ParamID::audition, "block", "Listen to the bass band only (below the bass-mono frequency)");
    auto knob = [this] (Control& c, const char* id, const char* name, const char* tip) { attach (*this, proc.apvts, c, id, name, Style::row, 50, tip); };
    knob (width, ParamID::width, "WIDTH", "Stereo width above the bass-mono frequency (100 % = unchanged, up to 400 %). Changes only the room (reverb, "
          "diffuse layers): panned sources keep their place. For mono use the MONO button. LIVE changes the whole side signal.");
    knob (monoAmt, ParamID::monoAmt, "BASS MONO", "How much of the side signal below the frequency is removed (100 % = bass fully mono)");
    knob (monoHz, ParamID::monoHz, "BASS MONO FREQ", "Bass-mono split frequency (20-300 Hz). Linear phase in normal mode; LIVE keeps its own value (default 60 Hz)");
    knob (balance, ParamID::balance, "BALANCE", "Left / right balance");
    knob (midVol, ParamID::midVol, "MID VOLUME", "Level of the mid (centre) signal, used by this project. For new work use WIDTH and Out.");
    knob (sideVol, ParamID::sideVol, "SIDE VOLUME", "Level of the whole side (stereo) signal, used by this project. For new work use WIDTH.");
    for (auto* c : { &midVol, &sideVol }) c->setVisible (false);
    addAndMakeVisible (eqStrip);
    eqStrip.onTargetChanged = [this] { dragNode = hoverNode = -1; repaint(); };
    attach (*this, proc.apvts, monoSlope, ParamID::monoSlope, "Slope of the bass-mono filter. LIVE keeps its own value (default 12 dB/oct): its zero-latency filter "
            "turns the phase of panned sources, and a gentle slope keeps that small");
    attachBassMono (isOn (proc.apvts, ParamID::liveMode));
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
    monoHz.attachment.reset(); monoSlope.attachment.reset();   // detach first: attaching must not write one mode's value into the other
    monoHz.attachment = std::make_unique<Apvts::SliderAttachment> (proc.apvts, live ? ParamID::monoHzLive : ParamID::monoHz, monoHz.slider);
    monoSlope.attachment = std::make_unique<Apvts::ComboBoxAttachment> (proc.apvts, live ? ParamID::monoSlopeLive : ParamID::monoSlope, monoSlope);
    monoHz.label.setText (live ? "BASS MONO FREQ (LIVE)" : "BASS MONO FREQ", juce::dontSendNotification);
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
    stereoArea = r.removeFromBottom (138);
    {
        auto a = stereoArea.reduced (10, 6);
        eqStrip.setBounds (a.removeFromTop (42));
        auto row1 = a.removeFromTop (42), row2 = a.withTrimmedTop (2);
        // name above, control below
        auto place = [] (Control& c, juce::Rectangle<int> cell) { c.label.setBounds (cell.removeFromTop (14)); c.slider.setBounds (cell.withTrimmedTop (1).withHeight (24).translated (-4, 0)); };
        auto button = [] (juce::Component& c, juce::Rectangle<int> cell) { c.setBounds (cell.withTrimmedTop (15).withHeight (24).withTrimmedRight (6)); };
        constexpr int leftWidth = 238;                      // buttons on the left, sliders on the right
        auto left1 = row1.removeFromLeft (leftWidth);
        button (stereoPower, left1.removeFromLeft (92)); button (mono, left1.removeFromLeft (62)); button (audition, left1);
        button (monoSlope, row1.removeFromRight (104).translated (6, 0));
        place (monoAmt, row1.removeFromLeft (row1.getWidth() / 2).withTrimmedRight (6)); place (monoHz, row1.withTrimmedRight (6));
        std::vector<Control*> levels;
        for (auto* c : { &midVol, &sideVol, &width, &balance }) if (c->slider.isVisible()) levels.push_back (c);
        const int cellWidth = row2.getWidth() / (int) levels.size();
        for (auto* c : levels) place (*c, row2.removeFromLeft (cellWidth).withTrimmedRight (6));
    }
    r.removeFromBottom (2);
    aiArea = r.removeFromBottom (40);
    aiReset.setBounds (aiArea.getRight() - 58, aiArea.getY() + 9, 54, 22);
    r.removeFromBottom (2);
    plot = r.toFloat().reduced (30.0f, 4.0f).withTrimmedBottom (14.0f).withTrimmedLeft (4.0f);
    corrArea = plot.removeFromBottom (26.0f).withTrimmedTop (3.0f);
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
    correlation.update (proc.getCapture(), 1, std::max (300.0f, settings.avgMs), dt);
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
    g.setFont (boldFont (11.0f));
    g.setColour (textDim);
    g.drawText ("AI CHECK", a.getX() + 8, a.getY() + 2, 70, 18, juce::Justification::left);
    g.setFont (plainFont (10.0f));
    g.drawText ("LUFS / dBTP", a.getX() + 8, a.getY() + 20, 70, 14, juce::Justification::left);

    const float x0 = a.getX() + 80;
    for (int row = 0; row < 2; ++row)
    {
        const auto& res = (row == 0 ? aiIn : aiOut).result();
        auto& ld = row == 0 ? proc.inLoud : proc.outLoud;
        const float y = a.getY() + 3 + row * 17.0f;
        float x = x0;
        g.setFont (boldFont (11.0f));
        g.setColour (row == 0 ? textDim : accent);
        g.drawText (row == 0 ? "IN" : "OUT", (int) x, (int) y, 30, 15, juce::Justification::left); x += 30;
        g.setFont (plainFont (11.0f));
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

// One column per frequency: up and green = safe in mono, down and red = cancels in mono.
void AnalyzerView::paintCorrelation (juce::Graphics& g)
{
    g.setColour (bg.withAlpha (0.4f)); g.fillRect (corrArea);
    const float zero = corrArea.getCentreY(), half = corrArea.getHeight() * 0.5f;
    const juce::Colour good (0xff4cd486), wide (0xffffc24d);
    for (int i = 0; i < correlation.size(); ++i)
    {
        if (! correlation.audible (i)) continue;
        const float c = correlation.correlation (i);
        const float x = xForHz (corrArea, correlation.hzAt (i)), next = i + 1 < correlation.size() ? xForHz (corrArea, correlation.hzAt (i + 1)) : corrArea.getRight();
        g.setColour (c >= 0.0f ? wide.interpolatedWith (good, juce::jmin (1.0f, c * 2.0f)) : wide.interpolatedWith (warn, juce::jmin (1.0f, -c * 2.0f)));
        const float y = zero - c * half;
        g.fillRect (juce::Rectangle<float>::leftTopRightBottom (x, juce::jmin (y, zero - 0.5f), next + 0.5f, juce::jmax (y, zero + 0.5f)));
    }
    g.setColour (panelLine.brighter (0.4f)); g.drawHorizontalLine ((int) zero, corrArea.getX(), corrArea.getRight());
    g.setColour (textDim); g.setFont (plainFont (9.5f));
    auto label = juce::Rectangle<float> (corrArea.getX() - 34, corrArea.getY() - 1, 30, corrArea.getHeight() + 2);
    g.drawText ("+1", label.removeFromTop (12), juce::Justification::centredRight);
    g.drawText ("-1", label.removeFromBottom (12), juce::Justification::centredRight);
    if (corrArea.contains (mouse))
    {
        const float hz = hzForX (corrArea, mouse.x);
        int best = 0;
        while (best + 1 < correlation.size() && correlation.hzAt (best) < hz) ++best;
        const float c = correlation.correlation (best);
        const juce::String where = hz >= 1000.0f ? juce::String (hz / 1000.0f, 2) + " kHz" : juce::String (juce::roundToInt (hz)) + " Hz";
        const juce::String meaning = ! correlation.audible (best) ? "silent" : c < -0.2f ? "cancels in mono" : c < 0.3f ? "wide" : "safe in mono";
        auto box = juce::Rectangle<float> (mouse.x + 14, corrArea.getY() - 22, 250, 18);
        if (box.getRight() > corrArea.getRight()) box.setX (mouse.x - 264);
        g.setColour (bg.withAlpha (0.92f)); g.fillRoundedRectangle (box, 4.0f);
        g.setColour (text); g.setFont (plainFont (11.0f));
        g.drawText (where + "   correlation " + juce::String (c, 2) + "   " + meaning, box, juce::Justification::centred);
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

// Mid/Side EQ curves (own scale: +-18 dB around the plot centre). A dynamic bell shows its range as an area and its gain at
// this moment as the line.
void AnalyzerView::paintEq (juce::Graphics& g)
{
    const juce::Colour sideCol (0xffffa94d);
    const int eqTarget = eqStrip.target();
    auto yFor = [this] (const clarity::MsEq& e, float hz, double share)
    {
        return yForGain (juce::jlimit (-24.0f, 24.0f, 20.0f * (float) std::log10 (std::max (1e-6, e.magnitudeAt (hz, share)))));
    };
    const auto sp = proc.currentStereo();
    g.setColour (text.withAlpha (0.12f));
    g.drawHorizontalLine ((int) yForGain (0.0f), plot.getX(), plot.getRight());
    for (int c = 0; c < 2; ++c)
    {
        const auto& e = c == 0 ? sp.mid : sp.side;
        const bool dynamic = e.isDynamic();
        const double share = dynamic ? (std::pow (10.0, proc.bellGainDb (c) / 20.0) - 1.0) / (std::pow (10.0, e.bellGain / 20.0) - 1.0) : 1.0;
        juce::Path pth, range;
        if (dynamic) range.startNewSubPath (plot.getX(), yFor (e, minHz, 1.0));
        for (int i = 0; i <= 300; ++i)
        {
            const float hz = minHz * std::pow (maxHz / minHz, (float) i / 300.0f);
            const float x = xForHz (plot, hz), y = yFor (e, hz, share);
            if (i == 0) pth.startNewSubPath (x, y); else pth.lineTo (x, y);
            if (dynamic) range.lineTo (x, yFor (e, hz, 1.0));
        }
        if (dynamic)   // the area between no bell and the whole bell
        {
            for (int i = 300; i >= 0; --i) { const float hz = minHz * std::pow (maxHz / minHz, (float) i / 300.0f); range.lineTo (xForHz (plot, hz), yFor (e, hz, 0.0)); }
            range.closeSubPath();
        }
        const juce::Colour col = c == 0 ? accent : sideCol;
        if (dynamic) { g.setColour (col.withAlpha (c == eqTarget ? 0.22f : 0.10f)); g.fillPath (range); }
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
        const auto& edited = eqTarget == 0 ? sp.mid : sp.side;
        if (nd == 1 && edited.isDynamic()) t << "  now " << juce::String (proc.bellGainDb (eqTarget), 1) << " dB";
        const auto pt = nodePos (nd);
        auto box = juce::Rectangle<float> (pt.x + 12, pt.y - 24, 270, 18);
        if (box.getRight() > plot.getRight()) box.setX (pt.x - 282);
        g.setColour (bg.withAlpha (0.92f)); g.fillRoundedRectangle (box, 4.0f);
        g.setColour (text); g.setFont (plainFont (11.0f));
        g.drawText (t, box, juce::Justification::centred);
    }
}

void AnalyzerView::paint (juce::Graphics& g)
{
    using namespace ClarityColours;
    drawPanel (g, getLocalBounds());
    g.setColour (bg.withAlpha (0.4f)); g.fillRect (plot);
    paintAiCheck (g);

    g.setFont (plainFont (10.5f));
    // grid
    for (float f : { 30.0f, 50.0f, 100.0f, 200.0f, 300.0f, 500.0f, 1000.0f, 2000.0f, 3000.0f, 5000.0f, 10000.0f, 20000.0f })
    {
        const float x = xForHz (plot, f);
        g.setColour (grid); g.drawVerticalLine ((int) x, plot.getY(), plot.getBottom());
        g.setColour (textDim);
        g.drawText (f >= 1000 ? juce::String ((int) (f / 1000)) + "k" : juce::String ((int) f),
                    juce::Rectangle<float> (x - 20, corrArea.getBottom() + 1, 40, 13), juce::Justification::centred);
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
            const float x = xForHz (plot, sc.hzAt (i));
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
    if (stereoActive) paintEq (g);
    g.restoreState();
    if (ms)
    {
        g.setFont (boldFont (11.0f));
        g.setColour (accent);  g.drawText ("MID", juce::Rectangle<float> (plot.getX() + 8, plot.getY() + 4, 40, 14), juce::Justification::left);
        g.setColour (sideCol); g.drawText ("SIDE", juce::Rectangle<float> (plot.getX() + 44, plot.getY() + 4, 40, 14), juce::Justification::left);
    }
    {
        auto sa = stereoArea.toFloat();
        g.setColour (bg.withAlpha (0.35f)); g.fillRoundedRectangle (sa, 6.0f);
        // bass-mono frequency marker on the spectrum
        const float mh = proc.currentStereo().monoHz;
        g.setColour (sideCol.withAlpha (0.5f));
        const float xm = xForHz (plot, mh);
        for (float y = plot.getY(); y < plot.getBottom(); y += 6.0f) g.drawVerticalLine ((int) xm, y, y + 3.0f);
    }

    paintCorrelation (g);

    // legend
    g.setFont (boldFont (11.0f));
    g.setColour (text.withAlpha (0.6f)); g.drawText ("IN", juce::Rectangle<float> (plot.getRight() - 140, plot.getY() + 4, 40, 14), juce::Justification::right);
    g.setColour (accent);                g.drawText ("OUT", juce::Rectangle<float> (plot.getRight() - 96, plot.getY() + 4, 40, 14), juce::Justification::right);
    g.setColour (accent2);               g.drawText ("HOLD", juce::Rectangle<float> (plot.getRight() - 50, plot.getY() + 4, 46, 14), juce::Justification::right);

    // hover readout
    if (plot.contains (mouse) && hoverNode < 0 && dragNode < 0)
    {
        g.setColour (text.withAlpha (0.25f));
        g.drawVerticalLine ((int) mouse.x, plot.getY(), plot.getBottom());
        g.drawHorizontalLine ((int) mouse.y, plot.getX(), plot.getRight());
        const float hz = hzForX (plot, mouse.x);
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
        g.setFont (plainFont (11.5f));
        g.setColour (text); g.drawText (line1, box.reduced (8, 3).removeFromTop (15), juce::Justification::left);
        g.setColour (textDim); g.drawText (line2, box.reduced (8, 3).removeFromBottom (15), juce::Justification::left);
    }
}

void AnalyzerView::refreshStereoState()
{
    attachBassMono (isOn (proc.apvts, ParamID::liveMode));
    stereoActive = isOn (proc.apvts, ParamID::stereoOn);
    for (juce::Component* c : { (juce::Component*) &mono, (juce::Component*) &audition, (juce::Component*) &monoSlope }) setActive (*c, stereoActive);
    eqStrip.refresh (stereoActive);
    for (auto* c : { &width, &monoAmt, &monoHz, &balance, &midVol, &sideVol }) c->setActive (stereoActive);
    auto showIfUsed = [this] (Control& c, const char* id)
    {
        const bool show = neededByOldProject (proc.apvts, id, c);
        if (show == c.slider.isVisible()) return;
        c.setVisible (show);
        resized();
    };
    showIfUsed (midVol, ParamID::midVol);
    showIfUsed (sideVol, ParamID::sideVol);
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
bool AnalyzerView::nodeOn (int nd) const { return isOn (proc.apvts, ParamID::eq (eqStrip.target(), nodeOnId (nd))); }
void AnalyzerView::setNodeOn (int nd, bool on) { setValue (proc.apvts, ParamID::eq (eqStrip.target(), nodeOnId (nd)), on ? 1.0f : 0.0f); }
const char* AnalyzerView::nodeGainId (int nd)
{
    static const char* ids[3] = { nullptr, "BellGain", nullptr };
    return ids[juce::jlimit (0, 2, nd)];
}
juce::StringArray AnalyzerView::nodeDragIds (int nd) const
{
    juce::StringArray ids { ParamID::eq (eqStrip.target(), nodeFreqId (nd)) };
    if (nodeGainId (nd) != nullptr) ids.add (ParamID::eq (eqStrip.target(), nodeGainId (nd)));
    return ids;
}
juce::Point<float> AnalyzerView::nodePos (int nd) const
{
    const auto ids = nodeDragIds (nd);
    return { xForHz (plot, value (proc.apvts, ids[0])), yForGain (ids.size() > 1 ? value (proc.apvts, ids[1]) : 0.0f) };
}
int AnalyzerView::hitNode (juce::Point<float> p) const
{
    for (int nd = 2; nd >= 0; --nd) if (nodePos (nd).getDistanceFrom (p) < 10.0f) return nd;
    return -1;
}
void AnalyzerView::mouseMove (const juce::MouseEvent& e)
{
    mouse = e.position;
    hoverNode = stereoActive ? hitNode (e.position) : -1;
    setMouseCursor (hoverNode >= 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::CrosshairCursor);
    repaint();
}
void AnalyzerView::mouseDown (const juce::MouseEvent& e)
{
    dragNode = stereoActive ? hitNode (e.position) : -1;
    downPos = e.position; dragged = false;
    if (dragNode >= 0) beginDrag (proc.apvts, nodeDragIds (dragNode));
    else if (plot.contains (e.position)) for (auto* spectrum : { &inSpec, &outSpec, &inSide, &outSide }) spectrum->resetHold();
}
void AnalyzerView::mouseDrag (const juce::MouseEvent& e)
{
    if (dragNode < 0) return;
    if (! dragged && e.position.getDistanceFrom (downPos) < 3.0f) return;   // a click, not a drag (yet)
    if (! dragged) { dragged = true; if (! nodeOn (dragNode)) setNodeOn (dragNode, true); }   // moving a band switches it on
    const auto ids = nodeDragIds (dragNode);
    dragTo (proc.apvts, ids[0], hzForX (plot, e.position.x));
    if (ids.size() > 1) dragTo (proc.apvts, ids[1], gainForY (e.position.y));
    mouse = e.position; repaint();
}
void AnalyzerView::mouseUp (const juce::MouseEvent&)
{
    if (dragNode < 0) return;
    if (! dragged) setNodeOn (dragNode, ! nodeOn (dragNode));   // click = band on / off
    endDrag (proc.apvts, nodeDragIds (dragNode));
    dragNode = -1;
}
void AnalyzerView::mouseDoubleClick (const juce::MouseEvent& e)
{
    const int nd = hitNode (e.position);
    if (nd < 0) return;
    for (auto& id : nodeDragIds (nd)) setToDefault (proc.apvts, id);
    if (nd == 1) setToDefault (proc.apvts, ParamID::eq (eqStrip.target(), "BellQ"));
}
void AnalyzerView::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (hitNode (e.position) != 1) return;
    const auto id = ParamID::eq (eqStrip.target(), "BellQ");
    setValue (proc.apvts, id, value (proc.apvts, id) * std::pow (1.25f, w.deltaY * 4.0f));
}
