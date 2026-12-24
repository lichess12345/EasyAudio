#pragma once
#include "Controls.h"

// SPAN-style analyzer view (input vs output, max hold, hover readout)
class AnalyzerView : public juce::Component, private juce::Timer
{
public:
    explicit AnalyzerView (ClarityAudioProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent&) override { mouse = { -1.0f, -1.0f }; hoverNode = -1; repaint(); }
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override;
    void visibilityChanged() override { if (isVisible()) startTimerHz (30); else stopTimer(); }

private:
    void timerCallback() override;
    float yForDb (float db) const;
    ClarityAudioProcessor& proc;
    clarity::SpectrumComputer inSpec { 600 }, outSpec { 600 }, inSide { 600 }, outSide { 600 };
    clarity::SpectrumSettings settings;
    juce::ComboBox blockBox, smoothBox, slopeBox, avgBox, chanBox, rangeBox;
    juce::Label blockL, smoothL, slopeL, avgL, chanL, rangeL;
    juce::ToggleButton showIn { "In" }, showOut { "Out" }, showHold { "Hold" };
    juce::Rectangle<float> plot;
    // Utility-style stereo section (linear phase)
    ui::ParamButton stereoPower { "STEREO" }, mono { "MONO" }, audition { "AUDITION" };
    ui::Control width, monoAmt, monoHz, balance, sideVol;
    ui::Control midVol;                                     // old projects only: SIDE VOLUME and Out do the same
    ui::ChoiceBox monoSlope;
    void attachBassMono (bool live);                        // LIVE has its own bass-mono frequency and slope
    int  bassMonoLive = -1;
    bool stereoActive = true;
    void refreshStereoState();
    juce::Rectangle<int> stereoArea;
    // Mid/Side EQ nodes drawn on the spectrum: 0 high pass, 1 bell, 2 low pass
    juce::TextButton eqMidBtn { "EQ MID" }, eqSideBtn { "EQ SIDE" };
    int eqTarget = 0, dragNode = -1, hoverNode = -1;
    float yForGain (float db) const;
    float gainForY (float y) const;
    juce::Point<float> nodePos (int node) const;
    int hitNode (juce::Point<float>) const;
    static const char* nodeFreqId (int node);
    static const char* nodeGainId (int node);              // nullptr: this node has no gain
    juce::StringArray nodeDragIds (int node) const;
    static const char* nodeOnId (int node);
    bool nodeOn (int node) const;
    void setNodeOn (int node, bool on);
    juce::Point<float> downPos; bool dragged = false;
    juce::Point<float> mouse { -1.0f, -1.0f };
    float topDb = 6.0f, bottomDb = -84.0f;
    double lastTime = 0.0;
    // 1.4.0: AI check + loudness strip (measurement only)
    clarity::AiCheck aiIn, aiOut;
    juce::TextButton aiReset { "RESET" };
    juce::Rectangle<int> aiArea;
    void paintAiCheck (juce::Graphics&);
};
