#pragma once
// Undo / redo of what the user changes in the window or loads as a preset.
//  Every control announces a change to the host as a "gesture"; automation does not. So the history listens to gestures and
//  never records what the host or the project does. Message thread only (clear() may be called from anywhere).

#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <functional>
#include <vector>

class EditHistory : private juce::AudioProcessorListener
{
public:
    // Which preset is shown; it belongs to a step like the values do.
    struct PresetMark { int program = 0; juce::String user; };

    EditHistory (juce::AudioProcessor&, std::function<PresetMark()> getPreset, std::function<void (const PresetMark&)> setPreset);
    ~EditHistory() override;

    bool canUndo() { applyClear(); return position > 0; }
    bool canRedo() { applyClear(); return position < steps.size(); }
    void undo();
    void redo();
    // Runs something that changes many parameters at once (a preset) and records it as one step.
    void recordAll (const std::function<void()>& change);
    // A project was loaded: nothing before it can be undone.
    void clear() noexcept { clearRequested.store (true); }

    static constexpr size_t maxSteps = 100;

private:
    struct Change { int index; float before, after; };   // normalised 0..1
    struct Step { std::vector<Change> changes; PresetMark presetBefore, presetAfter; juce::uint32 endTime = 0; };

    void audioProcessorParameterChanged (juce::AudioProcessor*, int, float) override {}
    void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails&) override {}
    void audioProcessorParameterChangeGestureBegin (juce::AudioProcessor*, int index) override;
    void audioProcessorParameterChangeGestureEnd (juce::AudioProcessor*, int index) override;
    void finish (Step);
    bool belongsToLast (const Step&) const;
    void apply (const Step&, bool forward);
    void applyClear();
    float current (int index) const { return processor.getParameters()[index]->getValue(); }

    juce::AudioProcessor& processor;
    std::function<PresetMark()> getPreset;
    std::function<void (const PresetMark&)> setPreset;
    std::vector<Step> steps;
    size_t position = 0;                                  // steps before it can be undone, the others redone
    Step open; int openGestures = 0; juce::uint32 openTime = 0;
    bool listening = true;
    std::atomic<bool> clearRequested { false };
};
