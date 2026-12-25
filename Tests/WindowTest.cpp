// ClaritySnapshot --windowtest: every control is visible, inside the window, and no parameter has two controls.
#include "SnapshotTools.h"
#include <map>

// The window: every control exists once, old-project controls only appear when needed, LINK follows only the user.
int windowTest()
{
    int fails = 0;
    auto check = [&fails] (const char* what, bool ok) { std::printf ("%s %s\n", what, ok ? "OK" : "FAIL"); fails += ok ? 0 : 1; };
    auto wait = [] { juce::MessageManager::getInstance()->runDispatchLoopUntil (400); };
    ClarityAudioProcessor proc;
    proc.setPlayConfigDetails (2, 2, 48000, 512); proc.prepareToPlay (48000, 512);
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    auto find = [&] (const juce::String& id) { return findComponent (ed.get(), id); };
    auto open = [&] (const char* tab) { dynamic_cast<juce::Button*> (find (tab))->triggerClick(); wait(); };
    auto slider = [&] (const juce::String& id) { return dynamic_cast<juce::Slider*> (find (id)); };
    auto value = [&] (const juce::String& id) { return proc.apvts.getRawParameterValue (id)->load(); };
    wait();

    std::map<juce::String, int> count;
    std::function<void (juce::Component*)> walk = [&] (juce::Component* c)
    {
        if (proc.apvts.getParameter (c->getName()) != nullptr) ++count[c->getName()];
        for (auto* child : c->getChildren()) walk (child);
    };
    walk (ed.get());
    int twice = 0; for (auto& [id, n] : count) if (n > 1) { ++twice; std::printf ("  %s: %d controls\n", id.toRawUTF8(), n); }
    check ("every parameter has at most one control", twice == 0 && count.size() > 80);

    // nothing may be cut off by its panel or lie on top of another control, also with everything unfolded
    auto layoutFaults = [&]
    {
        int faults = 0;
        std::function<void (juce::Component*)> look = [&] (juce::Component* parent)
        {
            std::vector<juce::Component*> controls;
            for (auto* c : parent->getChildren())
            {
                if (! c->isVisible()) continue;
                look (c);
                if (proc.apvts.getParameter (c->getName()) == nullptr) continue;
                if (! parent->getLocalBounds().contains (c->getBounds()) || c->getHeight() < 14 /* a full panel squeezes the last row */) { ++faults; std::printf ("  cut off: %s\n", c->getName().toRawUTF8()); }
                for (auto* other : controls)
                    if (other->getBounds().intersects (c->getBounds())) { ++faults; std::printf ("  overlap: %s / %s\n", other->getName().toRawUTF8(), c->getName().toRawUTF8()); }
                controls.push_back (c);
            }
        };
        look (ed.get());
        return faults;
    };
    check ("no control is cut off or covered", layoutFaults() == 0);
    std::function<juce::Button* (juce::Component*)> advancedLine = [&] (juce::Component* c) -> juce::Button*
    {
        if (auto* b = dynamic_cast<juce::Button*> (c)) if (b->getButtonText() == "ADVANCED") return b;
        for (auto* child : c->getChildren()) if (auto* b = advancedLine (child)) return b;
        return nullptr;
    };
    auto* fold = advancedLine (ed.get());
    applySettings (proc, { "declickOn=1" });
    fold->triggerClick(); wait(); wait();
    check ("the same with ADVANCED and DE-CLICK unfolded", slider (ParamID::mix)->isVisible() && layoutFaults() == 0);
    applySettings (proc, { "declickOn=0" });
    fold->triggerClick(); wait(); wait();

    open ("tabMotion");
    check ("new project: no old controls", ! find ("updateSound")->isVisible() && ! slider (ParamID::bLevel (1))->isVisible() && ! slider (ParamID::midVol)->isVisible()
           && ! slider (ParamID::sideVol)->isVisible());
    check ("Wet is on the front, Clean Mix is folded away in ADVANCED", slider (ParamID::wet)->isVisible() && ! slider (ParamID::mix)->isVisible());
    applySettings (proc, { "enhMode=0", "earModel=0", "midVolume=-3", "sideVolume=2", ParamID::bLevel (1) + "=2" });
    wait();
    check ("1.0 project: MOTION level and update button appear", find ("updateSound")->isVisible() && slider (ParamID::bLevel (1))->isVisible());
    open ("tabAnalyzer");
    check ("old project: MID VOLUME and SIDE VOLUME appear", slider (ParamID::midVol)->isVisible() && slider (ParamID::sideVol)->isVisible());
    applySettings (proc, { "eqMidBellOn=1", "eqMidBellDyn=1", "eqMidBellThr=-20", "eqMidBellAuto=0", "eqSideBellThr=-50", "eqSideBellAtt=3" });
    wait();
    check ("dynamic bell: THRESH and ATTACK work", slider ("eqMidBellThr")->isEnabled() && slider ("eqMidBellAtt")->isEnabled());
    for (auto* child : find ("eqMidBellDyn")->getParentComponent()->getChildren())
        if (auto* b = dynamic_cast<juce::TextButton*> (child); b != nullptr && b->getButtonText() == "EQ SIDE") b->onClick();
    wait();
    check ("EQ SIDE shows the side values and changes nothing", std::abs (slider ("eqSideBellThr")->getValue() + 50.0) < 0.01 && std::abs (value ("eqMidBellThr") + 20.0f) < 0.01f
           && std::abs (value ("eqSideBellAtt") - 3.0f) < 0.01f && value ("eqSideBellDyn") < 0.5f && value ("eqMidBellDyn") > 0.5f && ! slider ("eqSideBellThr")->isEnabled());
    dynamic_cast<juce::Button*> (find ("updateSound"))->triggerClick(); wait();
    check ("update button switches to the current sound", value ("enhMode") > 0.5f && value ("earModel") > 0.5f && ! find ("updateSound")->isVisible());

    applySettings (proc, { "liveMode=1" }); wait(); wait();
    check ("LIVE prepares the plugin again", proc.isLivePrepared());
    applySettings (proc, { "liveMode=0" }); wait(); wait();
    check ("and back", ! proc.isLivePrepared());

    auto* in = slider (ParamID::input);
    in->onDragStart(); in->setValue (6.0, juce::sendNotificationSync); in->onDragEnd();
    check ("LINK: user moves In +6, Out goes to -6", std::abs (value (ParamID::output) + 6.0f) < 0.01f);
    applySettings (proc, { "input=2", "output=1" }); wait();
    check ("LINK: automation / presets keep their own values", std::abs (value (ParamID::input) - 2.0f) < 0.01f && std::abs (value (ParamID::output) - 1.0f) < 0.01f);
    applySettings (proc, { "input=20", "output=20" });
    in->onDragStart(); in->setValue (-24.0, juce::sendNotificationSync); in->setValue (20.0, juce::sendNotificationSync); in->onDragEnd();
    check ("LINK: there and back past the limit returns to the start", std::abs (value (ParamID::output) - 20.0f) < 0.01f);

    // undo / redo
    auto& history = proc.getHistory(); auto pause = [] { juce::Thread::sleep (750); };
    auto near = [&] (const juce::String& id, float want) { return std::abs (value (id) - want) < 0.01f; };
    auto drag = [&] (const juce::String& id, float v) { ui::beginDrag (proc.apvts, { id }); ui::dragTo (proc.apvts, id, v); ui::endDrag (proc.apvts, { id }); };
    history.clear(); applySettings (proc, { "input=0", "output=0", "strength=1", "ioLink=1" });
    check ("undo: automation is not recorded", ! history.canUndo());
    drag (ParamID::strength, 1.5f); pause(); 
    ui::beginDrag (proc.apvts, { ParamID::input }); in->onDragStart();     // what a mouse drag on In does
    in->setValue (6.0, juce::sendNotificationSync); in->onDragEnd(); ui::endDrag (proc.apvts, { ParamID::input }); pause();
    history.undo();
    check ("undo: In and the linked Out go back together", near (ParamID::input, 0.0f) && near (ParamID::output, 0.0f) && near (ParamID::strength, 1.5f));
    history.undo(); check ("undo: the step before", near (ParamID::strength, 1.0f) && ! history.canUndo());
    history.redo(); check ("redo", near (ParamID::strength, 1.5f) && history.canRedo());
    drag (ParamID::detail, 0.6f); check ("a new change ends redo", ! history.canRedo()); pause();
    const auto presetBefore = proc.currentPresetName();
    history.recordAll ([&] { proc.setCurrentProgram (3); });
    check ("preset is loaded", proc.currentPresetName() != presetBefore);
    history.undo(); check ("undo: preset, name and values", proc.currentPresetName() == presetBefore && near (ParamID::detail, 0.6f) && near (ParamID::strength, 1.5f));
    drag (ParamID::bypass, 1.0f); drag (ParamID::bypass, 0.0f); check ("bypass is not a step", history.canRedo());
    juce::MemoryBlock state; proc.getStateInformation (state); proc.setStateInformation (state.getData(), (int) state.getSize());
    check ("loading a project clears the history", ! history.canUndo() && ! history.canRedo());
    std::printf (fails == 0 ? "WINDOW TEST PASSED\n" : "WINDOW TEST: %d FAILED\n", fails);
    return fails;
}
