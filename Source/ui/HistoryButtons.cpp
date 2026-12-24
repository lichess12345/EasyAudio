// Undo and redo in the header.
#include "HistoryButtons.h"

HistoryButtons::HistoryButtons (EditHistory& h) : history (h)
{
    undo.setTooltip ("Undo the last change you made in this window (up to 100 steps, presets included). Automation is not touched.");
    redo.setTooltip ("Redo");
    undo.onClick = [this] { history.undo(); timerCallback(); };
    redo.onClick = [this] { history.redo(); timerCallback(); };
    addAndMakeVisible (undo); addAndMakeVisible (redo);
    timerCallback();
    startTimerHz (8);
}

void HistoryButtons::timerCallback()
{
    ui::setActive (undo, history.canUndo());
    ui::setActive (redo, history.canRedo());
}

void HistoryButtons::resized()
{
    auto r = getLocalBounds();
    undo.setBounds (r.removeFromLeft (28)); r.removeFromLeft (4);
    redo.setBounds (r.removeFromLeft (28));
}

// A curved arrow, drawn: not every system font has the character.
void HistoryButtons::ArrowButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    const auto area = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (ClarityColours::panel.brighter (down ? 0.15f : over ? 0.1f : 0.05f)); g.fillRoundedRectangle (area, 5.0f);
    g.setColour (ClarityColours::panelLine); g.drawRoundedRectangle (area, 5.0f, 1.0f);
    juce::Path arrow;                                      // points left; mirrored for redo
    arrow.startNewSubPath (-6.0f, -2.5f); arrow.lineTo (2.0f, -2.5f);
    arrow.cubicTo (7.5f, -2.5f, 7.5f, 5.0f, 2.0f, 5.0f); arrow.lineTo (-2.0f, 5.0f);
    arrow.startNewSubPath (-2.5f, -6.0f); arrow.lineTo (-6.0f, -2.5f); arrow.lineTo (-2.5f, 1.0f);
    g.setColour (ClarityColours::text);
    g.strokePath (arrow, juce::PathStrokeType (1.7f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded),
                  juce::AffineTransform::scale (left ? 1.0f : -1.0f, 1.0f).translated (area.getCentre()));
}
