#include "PluginEditor.h"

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
