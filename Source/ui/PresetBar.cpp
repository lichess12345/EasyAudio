// Preset name, menu, previous / next and SAVE.
#include "PresetBar.h"

PresetBar::PresetBar (ClarityAudioProcessor& p) : proc (p)
{
    for (auto* b : { &previous, &name, &next, &save }) addAndMakeVisible (*b);
    previous.onClick = [this] { step (-1); };
    next.onClick     = [this] { step (1); };
    name.onClick     = [this] { showMenu(); };
    save.onClick     = [this] { askForNameAndSave(); };
    save.setTooltip ("Save the current settings as your own preset (Documents/EasyAudio Lite Presets)");
    timerCallback();
    startTimerHz (8);
}

void PresetBar::timerCallback() { name.setButtonText (proc.currentPresetName()); }   // does nothing if the text is the same

void PresetBar::step (int direction)
{
    const int n = proc.getNumPrograms();
    proc.getHistory().recordAll ([&] { proc.setCurrentProgram ((proc.getCurrentProgram() + direction + n) % n); });
}

void PresetBar::showMenu()
{
    enum { factory = 1, user = 1000, remove = 2000, openFolder = 9000 };   // first menu id of each group
    const auto current = proc.currentPresetName();
    const auto names = proc.userPresetNames();

    juce::PopupMenu menu, removeMenu;
    menu.addSectionHeader ("Factory");
    for (int i = 0; i < proc.getNumPrograms(); ++i) menu.addItem (factory + i, proc.getProgramName (i), true, current == proc.getProgramName (i));
    menu.addSeparator();
    menu.addSectionHeader ("My presets");
    if (names.isEmpty()) menu.addItem (-1, "(none yet - use SAVE)", false);
    for (int i = 0; i < names.size(); ++i)
    {
        menu.addItem (user + i, names[i], true, current == names[i]);
        removeMenu.addItem (remove + i, names[i]);
    }
    menu.addSeparator();
    if (! names.isEmpty()) menu.addSubMenu ("Delete preset", removeMenu);
    menu.addItem (openFolder, "Open preset folder");

    juce::Component::SafePointer<PresetBar> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (name), [safe, names] (int id)
    {
        if (safe == nullptr || id <= 0) return;
        auto& proc = safe->proc;
        if (id == openFolder)
        {
            const auto dir = ClarityAudioProcessor::userPresetDir();
            dir.createDirectory();
            dir.startAsProcess();
        }
        else if (id >= remove) proc.deleteUserPreset (names[id - remove]);
        else if (id >= user)   proc.getHistory().recordAll ([&] { proc.loadUserPreset (names[id - user]); });
        else                   proc.getHistory().recordAll ([&] { proc.setCurrentProgram (id - factory); });
        safe->timerCallback();
    });
}

void PresetBar::askForNameAndSave()
{
    auto* window = new juce::AlertWindow ("Save preset", "Name for your preset:", juce::MessageBoxIconType::NoIcon, this);
    window->addTextEditor ("name", proc.currentPresetName() + " (my)");
    window->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    window->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<PresetBar> safe (this);
    window->enterModalState (true, juce::ModalCallbackFunction::create ([safe, window] (int result)
    {
        if (safe == nullptr || result != 1) return;
        if (! safe->proc.saveUserPreset (window->getTextEditorContents ("name")))
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Save preset",
                                                    "Could not save the preset. Please use a different name.");
        safe->timerCallback();
    }), true);
}

void PresetBar::resized()
{
    auto r = getLocalBounds();
    previous.setBounds (r.removeFromLeft (26));
    save.setBounds (r.removeFromRight (46)); r.removeFromRight (4);
    next.setBounds (r.removeFromRight (26));
    name.setBounds (r.reduced (4, 0));
}
