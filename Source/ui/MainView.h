#pragma once
// The whole window at its base size: arranges the panels, tabs and header. No parameter logic.
#include "AnalyzerView.h"
#include "HistoryButtons.h"
#include "MeterStrip.h"
#include "MotionPanel.h"
#include "PresetBar.h"
#include "QualityPopup.h"
#include "ReductionGraph.h"
#include "ResynthStrip.h"
#include "ShaperPanel.h"
#include "SidePanel.h"

// The whole window at its base size (ClarityEditor scales it). It only arranges the parts; each part looks after itself.
//
//   header: title | PresetBar | LIVE | page tabs | HistoryButtons | QUALITY
//   page (CLEAN, MOTION, SHAPER or ANALYZER) | MeterStrip | SidePanel
//   ResynthStrip                              |            |
class ClarityMainView : public juce::Component
{
public:
    static constexpr int baseW = 1060, baseH = 740;
    explicit ClarityMainView (ClarityAudioProcessor&);
    ~ClarityMainView() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Page
    {
        juce::Component& content;
        int tabWidth;
        juce::TextButton tab;
        ui::ParamButton power;                           // dot on the tab: section on/off; ANALYZER has none
    };
    void addPage (size_t index, const char* name, const char* componentId, const char* powerId, const char* powerTip);
    void showPage (size_t index);

    ClarityLookAndFeel lookAndFeel;
    juce::TooltipWindow tooltips { this, 600 };

    PresetBar presets;
    HistoryButtons historyButtons;
    ui::ParamButton live { "LIVE" };
    juce::TextButton qualityButton { "QUALITY" };

    ReductionGraph graph;
    MotionPanel motion;
    ShaperPanel shaper;
    AnalyzerView analyzer;
    std::array<Page, 4> pages { { { graph, 86, {}, {} }, { motion, 90, {}, {} }, { shaper, 90, {}, {} }, { analyzer, 80, {}, {} } } };

    MeterStrip meters;
    ResynthStrip resynth;
    SidePanel side;
    QualityPopup quality;

    juce::AudioProcessorValueTreeState& apvts;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ClarityMainView)
};
