#pragma once
#include "Controls.h"

// Header: previous / name with menu / next / SAVE.
class PresetBar : public juce::Component, private juce::Timer
{
public:
    explicit PresetBar (ClarityAudioProcessor&);
    void resized() override;

private:
    void timerCallback() override;
    void step (int direction);
    void showMenu();
    void askForNameAndSave();

    ClarityAudioProcessor& proc;
    juce::TextButton previous { "<" }, name, next { ">" }, save { "SAVE" };
};
