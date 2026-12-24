#pragma once
// Shared by the parts of ClaritySnapshot (Snapshot.cpp, ProcessorTest.cpp, WindowTest.cpp).
#include "PluginProcessor.h"
#include "PluginEditor.h"

// The tests return the number of failures.
int procTest();
int windowTest();

void applySettings (ClarityAudioProcessor& p, const juce::StringArray& args);   // "parameterID=value" in real units
juce::Component* findComponent (juce::Component* c, const juce::String& id);    // by component ID, nullptr if missing
