#pragma once
// Header: undo and redo. Greyed out while there is nothing to go back or forward to.
#include "Controls.h"

class HistoryButtons : public juce::Component, private juce::Timer
{
public:
    explicit HistoryButtons (EditHistory&);
    void resized() override;

private:
    struct ArrowButton : public juce::Button
    {
        ArrowButton (const juce::String& name, bool pointsLeft) : juce::Button (name), left (pointsLeft) { setComponentID (name); }
        void paintButton (juce::Graphics&, bool over, bool down) override;
        bool left;
    };
    void timerCallback() override;
    EditHistory& history;
    ArrowButton undo { "undo", true }, redo { "redo", false };
};
