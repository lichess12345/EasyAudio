// Arranges header, page, RESYNTH strip, meters and side panel.
#include "MainView.h"

using namespace ClarityColours;
using namespace ui;

ClarityMainView::ClarityMainView (ClarityAudioProcessor& p)
    : presets (p), historyButtons (p.getHistory()), graph (p), motion (p), shaper (p), analyzer (p), meters (p), resynth (p), side (p), quality (p), apvts (p.apvts)
{
    setLookAndFeel (&lookAndFeel);
    for (juce::Component* c : { (juce::Component*) &presets, (juce::Component*) &historyButtons, (juce::Component*) &meters, (juce::Component*) &resynth, (juce::Component*) &side })
        addAndMakeVisible (*c);

    addPage (0, "CLEAN", "tabClean", ParamID::cleanOn, "Spectral cleaning on/off");
    addPage (1, "MOTION", "tabMotion", ParamID::motionOn, "Motion (band drift, spread, lean) on/off");
    addPage (2, "SHAPER", "tabShaper", ParamID::satOn, "Shaper (3-band dynamics / saturation / clipper) on/off");
    addPage (3, "ANALYZER", "tabAnalyzer", nullptr, nullptr);
    pages[0].tab.setToggleState (true, juce::sendNotificationSync);

    attach (*this, apvts, live, ParamID::liveMode, "block",
            "LIVE: low latency for tracking and live playing (about 16 ms instead of about 157 ms). "
            "CLEAN uses a short analysis window, oversampling is off and every filter is minimum phase. "
            "Resolution and oversampling are fixed while LIVE is on. Switch it off again for mixing and mastering.");

    qualityButton.getProperties().set ("tab", true);
    qualityButton.setComponentID ("quality");
    qualityButton.setTooltip ("Resolution of CLEAN, oversampling and the band filter of MOTION and SHAPER. LIVE fixes these settings.");
    qualityButton.onClick = [this] { quality.setVisible (true); };
    addAndMakeVisible (qualityButton);
    addChildComponent (quality);

    setSize (baseW, baseH);
}

ClarityMainView::~ClarityMainView() { setLookAndFeel (nullptr); }

void ClarityMainView::addPage (size_t index, const char* name, const char* componentId, const char* powerId, const char* powerTip)
{
    auto& page = pages[index];
    addChildComponent (page.content);
    page.tab.setButtonText (name);
    page.tab.setComponentID (componentId);
    page.tab.getProperties().set ("tab", true);
    page.tab.setClickingTogglesState (true);
    page.tab.setRadioGroupId (77);
    page.tab.onClick = [this, index] { if (pages[index].tab.getToggleState()) showPage (index); };
    addAndMakeVisible (page.tab);
    if (powerId == nullptr) return;
    page.tab.getProperties().set ("inset", 22);          // room for the dot
    attach (*this, apvts, page.power, powerId, "power", powerTip);
}

void ClarityMainView::showPage (size_t index)
{
    for (size_t i = 0; i < pages.size(); ++i)
    {
        pages[i].content.setVisible (i == index);
        pages[i].power.getProperties().set ("onAccent", i == index);
        pages[i].power.repaint();
    }
}

void ClarityMainView::paint (juce::Graphics& g)
{
    g.fillAll (bg);
    int x = 18;
    auto write = [&] (const juce::String& t, juce::Font font, juce::Colour colour, int y, int height)
    {
        const int width = juce::roundToInt (juce::GlyphArrangement::getStringWidth (font, t)) + 2;
        g.setFont (font); g.setColour (colour);
        g.drawText (t, x, y, width, height, juce::Justification::left, false);
        x += width;
    };
    write ("EASY", boldFont (22.0f), text, 10, 28);
    write ("AUDIO", boldFont (22.0f), accent, 10, 28);
    x += 4;
    write ("LITE " JucePlugin_VersionString, plainFont (10.0f), textDim, 17, 16);
}

void ClarityMainView::resized()
{
    presets.setBounds (196, 13, 214, 28);
    live.setBounds (414, 13, 48, 28);
    int x = 476;
    for (auto& page : pages)
    {
        page.tab.setBounds (x, 13, page.tabWidth, 28);
        page.power.setBounds (x, 13, 28, 28);
        x += page.tabWidth + 4;
    }
    historyButtons.setBounds (890, 13, 60, 28);
    qualityButton.setBounds (966, 13, 84, 28);
    quality.setBounds (getLocalBounds());
    quality.setBox ({ 810, 46 });

    auto area = getLocalBounds().withTrimmedTop (50).withTrimmedBottom (12);
    side.setBounds (area.removeFromRight (290).withTrimmedRight (10));
    area = area.withTrimmedLeft (12).withTrimmedRight (12);
    meters.setBounds (area.removeFromRight (58)); area.removeFromRight (8);
    resynth.setBounds (area.removeFromBottom (140)); area.removeFromBottom (10);
    for (auto& page : pages) page.content.setBounds (area);
}
