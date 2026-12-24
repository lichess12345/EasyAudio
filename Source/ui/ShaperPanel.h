#pragma once
#include "Controls.h"

// SHAPER page (one page). One column per band: where it acts (STEREO, HITS/TAILS),
// PUNCH / TAIL, DYNAMICS, SATURATION, OUTPUT; the output clipper runs along the bottom. A block that is off is folded.
class ShaperPanel : public juce::Component, private juce::Timer
{
public:
    explicit ShaperPanel (ClarityAudioProcessor&);
    void visibilityChanged() override { if (isVisible()) startTimerHz (20); else { stopTimer(); popup.setVisible (false); } }
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void refreshStates();
    void attachRow (ui::Control&, const juce::String& id, const juce::String& name, const juce::String& tip);
    int choice (int band, const char* what) const;

    // What decides the look of one band; the panel is laid out again when it changes.
    struct BandState
    {
        bool dynOn, satOn, autoAttack, autoRelease, expertOpen, punchChanged, satChanged;
        int direction, speed, harmonics, curve;
        auto all() const { return std::tie (dynOn, satOn, autoAttack, autoRelease, expertOpen, punchChanged, satChanged, direction, speed, harmonics, curve); }
        bool operator== (const BandState& other) const { return all() == other.all(); }
    };
    BandState readState (int band) const;

    // Rarely used settings: band split (clicked on a band's range), the saturation details or the punch shape of one band ("...")
    struct Popup : public juce::Component
    {
        explicit Popup (ClarityAudioProcessor& p) : proc (p) {}
        enum Kind { split, saturation, punch };
        void open (Kind, int band, juce::Point<int> anchor);
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent& e) override { if (! box.contains (e.getPosition())) setVisible (false); }
        ClarityAudioProcessor& proc;
        Kind kind = split;
        int band = 0;
        std::array<ui::Control, 5> rows;
        juce::Rectangle<int> box, curveArea;
    };

    ClarityAudioProcessor& proc;
    struct Col
    {
        ui::Control ms, ts, trAtk, trSus, thr, ratio, dynRange, upRatio, floor, att, rel, drive, out;
        ui::ParamButton dynOn { "DYNAMICS" }, satOn { "SATURATION" }, autoAtt { "AUTO" }, autoRel { "AUTO" };
        juce::TextButton range, expert { "EXPERT" }, details { "..." }, punchMore { "..." };
        std::array<juce::TextButton, 4> dir { juce::TextButton { "DOWN" }, juce::TextButton { "UP" }, juce::TextButton { "DUAL" }, juce::TextButton { "EXPAND" } };
        std::array<juce::TextButton, 3> speed { juce::TextButton { "SLOW" }, juce::TextButton { "MEDIUM" }, juce::TextButton { "FAST" } };
        std::array<juce::TextButton, 3> harm { juce::TextButton { "ODD" }, juce::TextButton { "EVEN" }, juce::TextButton { "BOTH" } };
        juce::ComboBox curve;
        juce::Label harmL, attNow, relNow;                 // attNow / relNow: the running AUTO times
        juce::Rectangle<int> area, meter;
        std::array<int, 3> lines {};                       // y of the separators
        float shownDyn = 0.0f;
    };
    std::array<Col, 3> cols;
    ui::ParamButton clipOn { "OUT CLIP" };
    juce::TextButton suggestBtn;
    ui::ChoiceBox clipMode;
    ui::Control clipCeil, clipLook;
    int clipLine = 0;
    Popup popup;
    bool sectionOn = true, clipShown = false;
    std::array<int, 2> shownSplit {};                      // Hz
    std::array<BandState, 3> state {};
};
