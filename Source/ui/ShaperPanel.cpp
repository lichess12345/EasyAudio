#include "ShaperPanel.h"

using namespace ClarityColours;
using namespace ui;

static const juce::Colour shaperCols[3] = { bandColours[0], bandColours[1], bandColours[3] };
static const char* const shaperNames[3] = { "LOW", "MID", "HIGH" };

// The curve menu. "Linear" is only a gain, which OUTPUT already is, so it is listed only while a project uses it.
static void showCurve (juce::ComboBox& box, juce::AudioParameterChoice& parameter)
{
    const int chosen = parameter.getIndex();
    const bool listed = box.indexOfItemId (1) >= 0, needed = chosen == 0;
    if (box.getNumItems() == 0 || listed != needed)
    {
        box.clear (juce::dontSendNotification);
        for (int i = needed ? 0 : 1; i < parameter.choices.size(); ++i) box.addItem (parameter.choices[i], i + 1);   // id = index + 1
    }
    box.setSelectedId (chosen + 1, juce::dontSendNotification);
}

ShaperPanel::ShaperPanel (ClarityAudioProcessor& p) : proc (p), popup (p)
{
    auto& apvts = proc.apvts;
    auto smallLabel = [this] (juce::Label& l, const juce::String& text, bool dimmed)
    {
        l.setText (text, juce::dontSendNotification);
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

        attachRow (C.ms, ParamID::sp (b, "MS"), "STEREO",
                "Where in the stereo image this band's dynamics / saturation / punch act. "
                "Mid+Side = everywhere. Right = more on the centre (vocals, kick, bass), \"Mid only\" = side untouched. "
                "Left = more on the sides (width, room), \"Side only\" = centre untouched. The unprocessed band itself is never changed.");
        attachRow (C.ts, ParamID::sp (b, "TS"), "HITS/TAILS",
                "When in time this band's processing acts. Hits+Tails = always. "
                "Right = only on the hits (drum and syllable onsets), left = only on the tails between them (sustain, reverb, breaths).");
        attachRow (C.trAtk, ParamID::sp (b, "TrAtk"), "PUNCH", "Hits of this band louder (+) or softer (-) - a transient shaper. "
                "Brings back drum and piano hits that AI generation smeared. Follows STEREO.");
        attachRow (C.trSus, ParamID::sp (b, "TrSus"), "TAIL", "What rings on after each hit: louder / more room (+) or shorter and drier (-) - a transient shaper. Follows STEREO.");
        C.punchMore.setComponentID ("block");
        C.punchMore.setName ("punch" + juce::String (b));
        C.punchMore.setTooltip ("Shape of PUNCH: FOCUS, LENGTH and SOFT. Lit = something differs from the default.");
        C.punchMore.onClick = [this, b] { popup.open (Popup::punch, b, cols[(size_t) b].trAtk.slider.getBounds().getBottomLeft()); };
        addAndMakeVisible (C.punchMore);

        attach (*this, apvts, C.dynOn, ParamID::sp (b, "DynOn"), "switch", "Band compressor on/off. Runs in front of the saturation. Its settings are kept while it is off.");
        const char* dirTips[4] = { "Classic compression: what is above the threshold gets quieter.",
                                   "Upward compression: quiet parts below the threshold are lifted (max +18 dB, nothing below UP FLOOR).",
                                   "Both at once: RATIO works downward, UP RATIO upward.",
                                   "Upward expansion: what is above the threshold gets louder (max +12 dB) - more life and punch for flat, squashed material." };
        const char* speedTips[3] = { "Slow and gentle, like an opto or tube compressor: vocals, bass, pads, whole mixes. The attack and release times follow the material.",
                                     "All-round, like a VCA compressor. The attack and release times follow the material.",
                                     "Fast and firm, like a FET or PWM compressor: drums and peaks. The attack and release times follow the material." };
        setupSegment (*this, C.dir, dirTips, [&apvts, b] (int k) { setValue (apvts, ParamID::sp (b, "DynDir"), (float) k); });
        setupSegment (*this, C.speed, speedTips, [&apvts, b] (int k)
        {   // choosing a speed always means: the material sets the times
            setValue (apvts, ParamID::sp (b, "DynSpeed"), (float) k);
            for (auto* what : { "DynAutoAtt", "DynAutoRel" })
                if (! isOn (apvts, ParamID::sp (b, what))) setValue (apvts, ParamID::sp (b, what), 1.0f);
        });
        attachRow (C.thr, ParamID::sp (b, "DynThr"), "THRESH", "Threshold of the band compressor.");
        attachRow (C.ratio, ParamID::sp (b, "DynRatio"), "RATIO", "How strong the dynamics work. In DUAL: the downward ratio. In EXPAND: 2:1 = 1 dB above the threshold becomes 2 dB.");
        attachRow (C.dynRange, ParamID::sp (b, "DynRange"), "RANGE", "The most the level may change, up or down. Full = no limit (EXPAND: 12 dB).");
        attachRow (C.upRatio, ParamID::sp (b, "DynUpRatio"), "UP RATIO", "Ratio of the upward part (quiet parts lifted), set separately from the downward RATIO.");
        attachRow (C.floor, ParamID::sp (b, "DynFloor"), "UP FLOOR", "Below this level quiet parts are no longer lifted "
                "(the lift fades out over 12 dB). Keeps silence, noise and reverb tails down. Lower = lifts quieter parts too.");
        C.expert.setClickingTogglesState (true);
        C.expert.setComponentID ("expert" + juce::String (b));
        C.expert.getProperties().set ("look", "fold");
        C.expert.setTooltip ("Attack and release by hand. AUTO shows the times in use right now (attack / release).");
        const juce::Identifier openId ("uiExpert" + juce::String (b));
        C.expert.setToggleState ((bool) proc.apvts.state.getProperty (openId, false), juce::dontSendNotification);
        C.expert.onClick = [this, b, openId] { proc.apvts.state.setProperty (openId, cols[(size_t) b].expert.getToggleState(), nullptr); refreshStates(); };
        addAndMakeVisible (C.expert);
        attachRow (C.att, ParamID::sp (b, "DynAtt"), "ATTACK", "Attack time, set by hand.");
        attachRow (C.rel, ParamID::sp (b, "DynRel"), "RELEASE", "Release time, set by hand.");
        attach (*this, apvts, C.autoAtt, ParamID::sp (b, "DynAutoAtt"), "block", "Attack follows the material: short on spiky sounds, longer on dense ones. SLOW / MEDIUM / FAST sets the range.");
        attach (*this, apvts, C.autoRel, ParamID::sp (b, "DynAutoRel"), "block", "Release follows the material: fast after short peaks, slow after long loud parts. SLOW / MEDIUM / FAST sets the range.");
        smallLabel (C.attNow, {}, false); smallLabel (C.relNow, {}, false);

        attach (*this, apvts, C.satOn, ParamID::sp (b, "On"), "switch", "Band saturation / clipper on/off. Its settings are kept while it is off.");
        styleBox (C.curve); addAndMakeVisible (C.curve);
        C.curve.setTooltip ("Curve of the saturation. Soft Clip / Hard Clip = this band's clipper (ceiling under \"...\").");
        C.curve.onChange = [this, &apvts, b] { setValue (apvts, ParamID::sp (b, "Curve"), (float) cols[(size_t) b].curve.getSelectedId() - 1.0f); };
        C.details.setComponentID ("block");
        C.details.setName ("details" + juce::String (b));
        C.details.setTooltip ("Curve display, ceiling, mix and the amount of even harmonics. Lit = something differs from the default.");
        C.details.onClick = [this, b] { popup.open (Popup::saturation, b, cols[(size_t) b].satOn.getBounds().getTopLeft()); };
        addAndMakeVisible (C.details);
        smallLabel (C.harmL, "HARM", true);
        const char* harmTips[3] = { "Odd harmonics (3rd, 5th ...): symmetric curve - edgy, like tape / transistor clipping.",
                                    "Only even harmonics (2nd, 4th ...): warm, like tubes (the odd part of the asymmetric curve is removed).",
                                    "Odd and even harmonics together: asymmetric curve (bias + softer negative side). DC is removed automatically." };
        setupSegment (*this, C.harm, harmTips, [&apvts, b] (int k) { setValue (apvts, ParamID::sp (b, "Harm"), (float) k); });
        attachRow (C.drive, ParamID::sp (b, "Drive"), "DRIVE", "Saturation drive.");
        attachRow (C.out, ParamID::sp (b, "Out"), "OUTPUT", "Band output level.");
    }
    attach (*this, apvts, clipOn, ParamID::clipOn, "switch", "Output clipper on the sum of all bands: catches the peaks the three bands create together, "
            "so the output never exceeds the ceiling.");
    attach (*this, apvts, clipMode, ParamID::clipMode, "How the output clipper limits.");
    attachRow (clipCeil, ParamID::clipCeil, "CEILING", "Highest level that leaves the SHAPER.");
    attachRow (clipLook, ParamID::clipLook, "LOOKAHEAD", "0 = pure clipper. 0.5-1.5 ms transparent (master / drums), 2-5 ms smoother. Latency stays constant.");
    suggestBtn.setComponentID ("block");
    suggestBtn.setTooltip ("Use the look-ahead measured from the rise time of the peaks that hit the ceiling.");
    suggestBtn.onClick = [this] { setValue (proc.apvts, ParamID::clipLook, std::round (proc.suggestedLookMs() * 20.0f) / 20.0f); };
    addAndMakeVisible (suggestBtn);
    addChildComponent (popup);
}

void ShaperPanel::attachRow (Control& c, const juce::String& id, const juce::String& name, const juce::String& tip)
{
    attach (*this, proc.apvts, c, id, name, Style::row, 56, tip);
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

ShaperPanel::BandState ShaperPanel::readState (int band) const
{
    const auto& apvts = proc.apvts;
    auto id      = [band] (const char* what) { return ParamID::sp (band, what); };
    auto on      = [&] (const char* what) { return isOn (apvts, id (what)); };
    auto index   = [&] (const char* what) { return juce::roundToInt (value (apvts, id (what))); };
    auto changed = [&] (std::initializer_list<const char*> list) { return std::any_of (list.begin(), list.end(), [&] (auto* what) { return ! isDefault (apvts, id (what)); }); };
    BandState s {};
    s.dynOn = on ("DynOn");            s.satOn = on ("On");
    s.autoAttack = on ("DynAutoAtt");  s.autoRelease = on ("DynAutoRel");
    s.expertOpen = cols[(size_t) band].expert.getToggleState();
    s.punchChanged = changed ({ "TrFocus", "TrLen", "TrSoft" });
    s.satChanged = changed ({ "Ceil", "Mix", "H2", "H3", "AsymAmt" });
    s.direction = index ("DynDir");    s.speed = index ("DynSpeed");
    s.harmonics = index ("Harm");      s.curve = index ("Curve");
    return s;
}

void ShaperPanel::refreshStates()
{
    const bool on = isOn (proc.apvts, ParamID::satOn), clip = isOn (proc.apvts, ParamID::clipOn);
    const auto splitHz = proc.currentShaper().xoverHz;
    const std::array<int, 2> split { juce::roundToInt (splitHz[0]), juce::roundToInt (splitHz[1]) };
    const std::array<BandState, 3> now { readState (0), readState (1), readState (2) };
    if (cols[0].curve.getNumItems() > 0 && on == sectionOn && clip == clipShown && split == shownSplit && now == state) return;
    sectionOn = on; clipShown = clip; shownSplit = split; state = now;

    const juce::String low (split[0]), high (split[1]);
    const juce::String ranges[3] = { "< " + low + " Hz", low + " - " + high + " Hz", "> " + high + " Hz" };
    for (int b = 0; b < 3; ++b)
    {
        auto& C = cols[(size_t) b];
        const auto& s = state[(size_t) b];
        C.range.setButtonText (ranges[b]);
        C.dynOn.getProperties().set ("info", s.dynOn ? "" : "OFF");
        C.satOn.getProperties().set ("info", s.satOn ? "" : "OFF");
        showSegment (C.dir, s.direction);
        showSegment (C.speed, s.autoAttack || s.autoRelease ? s.speed : -1);   // both times by hand: no speed is active
        showSegment (C.harm, s.harmonics);
        showCurve (C.curve, *dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (ParamID::sp (b, "Curve"))));
        C.details.setToggleState (s.satChanged, juce::dontSendNotification);
        C.punchMore.setToggleState (s.punchChanged, juce::dontSendNotification);
    }
    for (auto* c : getChildren()) if (c != &popup) setActive (*c, sectionOn);
    resized();
    repaint();
}

void ShaperPanel::paint (juce::Graphics& g)
{
    drawPanel (g, getLocalBounds());
    for (int b = 0; b < 3; ++b)
    {
        auto& C = cols[(size_t) b];
        const auto c = C.area.toFloat();
        g.setColour (shaperCols[b].withAlpha (sectionOn ? 1.0f : 0.3f)); g.fillRoundedRectangle (c.withHeight (3.0f), 1.5f);
        g.setFont (boldFont (12.0f));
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
        g.setFont (plainFont (10.0f));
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
        for (juce::Component* k : { (juce::Component*) &clipMode, (juce::Component*) &clipCeil.slider, (juce::Component*) &clipCeil.label,
                                    (juce::Component*) &clipLook.slider, (juce::Component*) &clipLook.label, (juce::Component*) &suggestBtn }) k->setVisible (on);
        clipMode.setBounds (c.removeFromLeft (76).reduced (0, 1)); c.removeFromLeft (10);
        suggestBtn.setBounds (c.removeFromRight (82).reduced (0, 1)); c.removeFromRight (8);
        auto a = c.removeFromLeft (c.getWidth() * 47 / 100);
        clipCeil.label.setBounds (a.removeFromLeft (58)); clipCeil.slider.setBounds (a);
        c.removeFromLeft (6);
        clipLook.label.setBounds (c.removeFromLeft (76)); clipLook.slider.setBounds (c);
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
        auto show = [] (Control& k, bool on) { k.slider.setVisible (on); k.label.setVisible (on); };
        auto place = [&] (Control& k) { auto row = c.removeFromTop (rowH); k.label.setBounds (row.removeFromLeft (labelW).translated (-4, 0)); k.slider.setBounds (row); };
        auto button = [btnH] (juce::Component& t, juce::Rectangle<int> cell) { t.setBounds (cell.withSizeKeepingCentre (cell.getWidth(), btnH)); };
        auto segment = [&] (auto& t, juce::Rectangle<int> cell)
        {
            const int w = cell.getWidth(), n = (int) t.size();
            for (int k = 0; k < n; ++k) button (t[(size_t) k], { cell.getX() + k * w / n, cell.getY(), (k + 1) * w / n - k * w / n - (k < n - 1 ? 2 : 0), cell.getHeight() });
        };
        auto line = [&] (int i) { C.lines[(size_t) i] = c.getY() + sep / 2; c.removeFromTop (sep); };

        {   // output keeps its place at the bottom
            auto row = c.removeFromBottom (rowH);
            C.out.label.setBounds (row.removeFromLeft (labelW).translated (-4, 0)); C.out.slider.setBounds (row);
            c.removeFromBottom (sep); C.lines[2] = c.getBottom() + sep / 2;
        }
        for (auto* k : { &C.ms, &C.ts, &C.trAtk, &C.trSus }) place (*k);
        {   // "..." at the end of the PUNCH row
            auto row = C.trAtk.slider.getBounds();
            button (C.punchMore, row.removeFromRight (26)); row.removeFromRight (3);
            C.trAtk.slider.setBounds (row);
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
        C.att.label.setVisible (ex); C.rel.label.setVisible (ex); C.autoAtt.setVisible (ex); C.autoRel.setVisible (ex);
        C.att.slider.setVisible (ex && ! aA); C.rel.slider.setVisible (ex && ! aR); C.attNow.setVisible (ex && aA); C.relNow.setVisible (ex && aR);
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
                auto timeRow = [&] (Control& k, juce::TextButton& au, juce::Label& now)
                {
                    auto row = c.removeFromTop (rowH);
                    k.label.setBounds (row.removeFromLeft (58).translated (-4, 0));
                    button (au, row.removeFromLeft (40)); row.removeFromLeft (6);
                    k.slider.setBounds (row); now.setBounds (row);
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
    {
        def = { { ParamID::sp (band, "Ceil"), "CEILING", "Level at which the curve limits: lower = clips earlier." },
                { ParamID::sp (band, "Mix"), "MIX", "Dry / wet of this band's saturation." },
                { ParamID::sp (band, "AsymAmt"), "EVEN AMT", "EVEN / BOTH only: how strong the even harmonics are. ODD ignores it." } };
        // LOW / MID / HIGH in RESYNTH add harmonics now; these two only appear if the project uses them
        if (! isDefault (proc.apvts, ParamID::sp (band, "H2"))) def.push_back ({ ParamID::sp (band, "H2"), "ADD 2ND", "Used by this project: a 2nd harmonic at any level (warm)." });
        if (! isDefault (proc.apvts, ParamID::sp (band, "H3"))) def.push_back ({ ParamID::sp (band, "H3"), "ADD 3RD", "Used by this project: a 3rd harmonic at any level (edge)." });
    }
    const int curveH = kind == saturation ? 96 : 0, w = 250, hgt = 32 + curveH + (int) def.size() * 26 + 8;
    box = juce::Rectangle<int> (anchor.x, kind != saturation ? anchor.y + 2 : anchor.y - hgt - 4, w, hgt).constrainedWithin (getLocalBounds().reduced (6));
    auto r = box.reduced (12, 0).withTrimmedTop (32);
    curveArea = r.removeFromTop (curveH).withTrimmedBottom (curveH > 0 ? 8 : 0);
    for (size_t i = 0; i < rows.size(); ++i)
    {
        auto& k = rows[i];
        const bool used = i < def.size();
        k.attachment.reset();   // detach first: the new range and value must not reach the old parameter
        k.slider.setVisible (used); k.label.setVisible (used);
        if (! used) continue;
        ui::attach (*this, proc.apvts, k, def[i].id, def[i].name, Style::row, 60, def[i].tip);
        auto row = r.removeFromTop (26);
        k.label.setBounds (row.removeFromLeft (76).translated (-4, 0)); k.slider.setBounds (row);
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
    g.setColour (col); g.setFont (boldFont (11.0f));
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
