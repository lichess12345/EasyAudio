// Undo / redo. How steps are recorded is described in EditHistory.h.
#include "EditHistory.h"
#include "Parameters.h"

// Switches for listening, not for the sound: undoing them would only confuse.
static bool isMonitoring (const juce::AudioProcessorParameter& p)
{
    auto* named = dynamic_cast<const juce::AudioProcessorParameterWithID*> (&p);
    return named != nullptr && (named->paramID == ParamID::bypass || named->paramID == ParamID::delta || named->paramID == ParamID::abMatch);
}

EditHistory::EditHistory (juce::AudioProcessor& p, std::function<PresetMark()> get, std::function<void (const PresetMark&)> set)
    : processor (p), getPreset (std::move (get)), setPreset (std::move (set))
{
    processor.addListener (this);
}
EditHistory::~EditHistory() { processor.removeListener (this); }

void EditHistory::audioProcessorParameterChangeGestureBegin (juce::AudioProcessor*, int index)
{
    if (! listening || ! juce::MessageManager::existsAndIsCurrentThread() || isMonitoring (*processor.getParameters()[index])) return;
    applyClear();
    if (openGestures++ == 0) { open = {}; open.presetBefore = getPreset(); openTime = juce::Time::getMillisecondCounter(); }
    for (auto& c : open.changes) if (c.index == index) return;
    open.changes.push_back ({ index, current (index), 0.0f });
}

void EditHistory::audioProcessorParameterChangeGestureEnd (juce::AudioProcessor*, int index)
{
    if (! listening || openGestures == 0 || isMonitoring (*processor.getParameters()[index])) return;
    if (--openGestures > 0) return;                        // for example In, while LINK still moves Out
    open.presetAfter = getPreset();
    finish (std::move (open));
}

void EditHistory::recordAll (const std::function<void()>& change)
{
    applyClear();
    Step s; s.presetBefore = getPreset();
    const auto& all = processor.getParameters();
    for (int i = 0; i < all.size(); ++i) if (! isMonitoring (*all[i])) s.changes.push_back ({ i, current (i), 0.0f });
    listening = false; change(); listening = true;
    s.presetAfter = getPreset();
    openTime = juce::Time::getMillisecondCounter() - 1000;   // never joined to the step before
    finish (std::move (s));
}

void EditHistory::finish (Step s)
{
    for (auto& c : s.changes) c.after = current (c.index);
    s.changes.erase (std::remove_if (s.changes.begin(), s.changes.end(), [] (const Change& c) { return juce::exactlyEqual (c.before, c.after); }), s.changes.end());
    if (s.changes.empty() && s.presetBefore.program == s.presetAfter.program && s.presetBefore.user == s.presetAfter.user) return;
    s.endTime = juce::Time::getMillisecondCounter();
    const bool join = belongsToLast (s);
    steps.resize (position);                               // a new change ends the redo list
    if (join)
    {
        auto& last = steps.back();
        for (auto& c : s.changes)
        {
            auto same = std::find_if (last.changes.begin(), last.changes.end(), [&] (const Change& l) { return l.index == c.index; });
            if (same != last.changes.end()) same->after = c.after; else last.changes.push_back (c);
        }
        last.presetAfter = s.presetAfter; last.endTime = s.endTime;
        return;
    }
    steps.push_back (std::move (s));
    if (steps.size() > maxSteps) steps.erase (steps.begin());
    position = steps.size();
}

// One action of the user can be several gestures: a click that switches an EQ point on and then drags it,
// or the single notches of the mouse wheel.
bool EditHistory::belongsToLast (const Step& s) const
{
    if (position == 0 || position != steps.size()) return false;
    const auto& last = steps.back();
    const auto pause = (int) (openTime - last.endTime);
    if (pause < 0) return false;
    if (pause < 100) return true;
    return pause < 700 && s.changes.size() == 1 && last.changes.size() == 1 && s.changes[0].index == last.changes[0].index;
}

void EditHistory::undo() { if (canUndo()) apply (steps[--position], false); }
void EditHistory::redo() { if (canRedo()) apply (steps[position++], true); }

void EditHistory::apply (const Step& s, bool forward)
{
    listening = false;
    for (auto& c : s.changes)
    {
        auto* p = processor.getParameters()[c.index];
        p->beginChangeGesture(); p->setValueNotifyingHost (forward ? c.after : c.before); p->endChangeGesture();
    }
    setPreset (forward ? s.presetAfter : s.presetBefore);
    listening = true;
    if (position > 0) steps[position - 1].endTime -= 1000;   // the next change is a step of its own
}

void EditHistory::applyClear()
{
    if (! clearRequested.exchange (false)) return;
    steps.clear(); position = 0; openGestures = 0;
}
