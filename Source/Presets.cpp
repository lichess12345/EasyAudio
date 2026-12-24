// Factory presets, user presets and the saved state of the plugin.
#include "PluginProcessor.h"

// ---------------------------------------------------------------- presets
const std::vector<Preset>& ClarityAudioProcessor::presets()
{
    using namespace ParamID;
    static const std::vector<Preset> list = {
        { "Default", { {strength,1.0f},{detail,0.3f},{attack,5},{release,150},{bright,0},{harmonic,2.0f},{percussive,2.0f},
                       {knee,3},{transient,0.75f},{resDepth,0.5f},{resSel,0.5f},{resThr,3},{range,12},{mix,1},{output,0},{sub,0},{lowHarm,0},{midHarm,0},{highHarm,0},{air,0} } },
        { "AI Vocal Shimmer", { {strength,1.4f},{detail,0.55f},{attack,4},{release,120},{bright,0.5f},{harmonic,2.6f},{percussive,1.6f},
                       {knee,2},{transient,0.65f},{resDepth,0.35f},{resSel,0.6f},{resThr,4},{range,12},{mix,1},{output,0},{sub,0},{lowHarm,0},{midHarm,0},{highHarm,0},{air,0} } },
        { "Full Mix Gentle", { {strength,0.7f},{detail,0.25f},{attack,8},{release,200},{bright,0.5f},{harmonic,2.2f},{percussive,2.2f},
                       {knee,4},{transient,0.85f},{resDepth,0.25f},{resSel,0.5f},{resThr,5},{range,6},{mix,1},{output,0},{sub,0},{lowHarm,0},{midHarm,0},{highHarm,0},{air,0} } },
        { "Stem Cleanup", { {strength,1.6f},{detail,0.4f},{attack,3},{release,100},{bright,0},{harmonic,3.2f},{percussive,2.0f},
                       {knee,2},{transient,0.75f},{resDepth,0.4f},{resSel,0.5f},{resThr,3},{range,15},{mix,1},{output,0},{sub,0},{lowHarm,0},{midHarm,0},{highHarm,0},{air,0} } },
        { "Codec Fix (MP3)", { {strength,1.2f},{detail,0.7f},{attack,2},{release,80},{bright,1.5f},{harmonic,2.0f},{percussive,1.8f},
                       {knee,2},{transient,0.75f},{resDepth,0.2f},{resSel,0.6f},{resThr,5},{range,10},{mix,1},{output,0},{sub,0},{lowHarm,0},{midHarm,0},{highHarm,0},{air,0} } },
        { "Resonance Tamer", { {strength,0.0f},{detail,0.3f},{attack,5},{release,150},{bright,0},{harmonic,2.0f},{percussive,2.0f},
                       {knee,3},{transient,0.75f},{resDepth,0.8f},{resSel,0.7f},{resThr,2},{range,12},{mix,1},{output,0},{sub,0},{lowHarm,0},{midHarm,0},{highHarm,0},{air,0} } },
        { "Restore Lost (Suno Master)", { {strength,0.9f},{detail,0.45f},{attack,5},{release,150},{bright,0},{harmonic,2.4f},{percussive,2.0f},
                       {knee,3},{transient,0.8f},{resDepth,0.35f},{resSel,0.55f},{resThr,4},{range,9},{mix,1},{output,0},
                       {sub,0.25f},{subNote,7},{lowHarm,0.3f},{midHarm,0.1f},{highHarm,0.2f},{air,0.3f},{airBand,4.0f},
                       {ParamID::sp(0,"On"),1},{ParamID::sp(0,"Curve"),3},{ParamID::sp(0,"Drive"),4} } },
        { "Analog Motion (Mix Bus)", { {strength,0.5f},{detail,0.35f},{resDepth,0.2f},{range,6},
                       {ParamID::bMotion(0),0.15f},{ParamID::bMotion(1),0.35f},{ParamID::bMotion(2),0.45f},{ParamID::bMotion(3),0.5f},
                       {ParamID::bSpread(2),0.25f},{ParamID::bSpread(3),0.35f},
                       {ParamID::sp(0,"On"),1},{ParamID::sp(0,"Drive"),3},{ParamID::sp(1,"On"),1},{ParamID::sp(1,"Drive"),2},
                       {motionRate,0.3f},{lowHarm,0.1f} } },
        { "Wide & Alive (Stems)", { {strength,1.0f},{detail,0.4f},{resDepth,0.4f},
                       {ParamID::bMotion(1),0.4f},{ParamID::bMotion(2),0.6f},{ParamID::bMotion(3),0.6f},
                       {ParamID::bSpread(1),0.3f},{ParamID::bSpread(2),0.5f},{ParamID::bSpread(3),0.5f},
                       {ParamID::sp(1,"On"),1},{ParamID::sp(1,"Curve"),3},{ParamID::sp(1,"Drive"),3},{motionRate,0.6f},{air,0.2f} } },
        // 1.4.0: metallic syllable snaps of AI vocals (artefact #7) + slightly firmer onsets (#8)
        { "AI Snap Fix (De-Click)", { {strength,0.8f},{detail,0.35f},{resDepth,0.3f},{range,9},
                       {declickOn,1},{declickAmt,0.8f},{declickSens,0.55f},
                       {ParamID::sp(0,"TrAtk"),0.2f},{ParamID::sp(1,"TrAtk"),0.2f},{ParamID::sp(2,"TrAtk"),0.2f} } },
    };
    return list;
}

int ClarityAudioProcessor::getNumPrograms() { return (int) presets().size(); }

const juce::String ClarityAudioProcessor::getProgramName (int index)
{
    return juce::isPositiveAndBelow (index, (int) presets().size()) ? presets()[(size_t) index].name : juce::String();
}

void ClarityAudioProcessor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) presets().size())) return;
    currentPreset = index;
    currentUserPreset.clear();
    // start from defaults, then apply the preset; section switches and user preferences are kept
    static const juce::StringArray keep { ParamID::bypass, ParamID::cleanOn, ParamID::enhanceOn, ParamID::motionOn,
                                          ParamID::satOn, ParamID::stereoOn, ParamID::ioLink, ParamID::autoGain,
                                          ParamID::liveMode, ParamID::abMatch };   // LIVE / A/B MATCH are working modes, not part of a sound
    for (auto* prm : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm))
            if (! keep.contains (rp->getParameterID()))
                rp->setValueNotifyingHost (rp->getDefaultValue());
    for (auto& [id, value] : presets()[(size_t) index].values)
        if (auto* prm = apvts.getParameter (id))
            prm->setValueNotifyingHost (prm->convertTo0to1 (value));
}

// ---------------------------------------------------------------- user presets
juce::File ClarityAudioProcessor::userPresetDir()
{
    const auto docs = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory);
    return docs.getChildFile ("EasyAudio Lite Presets");
}

juce::StringArray ClarityAudioProcessor::userPresetNames() const
{
    juce::StringArray names;
    for (const auto& f : userPresetDir().findChildFiles (juce::File::findFiles, false, "*.clxpreset"))
        names.add (f.getFileNameWithoutExtension());
    names.sortNatural();
    return names;
}

static juce::String safePresetName (const juce::String& name)
{
    return juce::File::createLegalFileName (name.trim()).substring (0, 64);
}

bool ClarityAudioProcessor::saveUserPreset (const juce::String& name)
{
    const auto clean = safePresetName (name);
    if (clean.isEmpty()) return false;
    auto dir = userPresetDir();
    if (! dir.isDirectory() && ! dir.createDirectory()) return false;
    auto state = apvts.copyState();
    state.removeProperty ("uiWidth", nullptr);      // window size is not part of a sound
    state.setProperty ("presetName", clean, nullptr);
    auto xml = state.createXml();
    if (xml == nullptr || ! xml->writeTo (dir.getChildFile (clean + ".clxpreset"))) return false;
    currentUserPreset = clean;
    return true;
}

// Older states and presets keep the sound they were made with: exciter and hearing model (before Lite 1.1), linear-phase EQ (before 1.2)
static void upgradeState (juce::ValueTree& tree)
{
    juce::StringArray ids { ParamID::enhMode, ParamID::earModel, ParamID::eqPhase };
    for (int b = 0; b < 3; ++b) ids.add (ParamID::sp (b, "DynFloorLink"));
    for (auto& id : ids)
    {
        if (tree.getChildWithProperty ("id", id).isValid()) continue;
        juce::ValueTree prm ("PARAM");
        prm.setProperty ("id", id, nullptr);
        prm.setProperty ("value", 0.0f, nullptr);
        tree.appendChild (prm, nullptr);
    }
}

bool ClarityAudioProcessor::loadUserPreset (const juce::String& name)
{
    auto xml = juce::XmlDocument::parse (userPresetDir().getChildFile (safePresetName (name) + ".clxpreset"));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return false;
    auto tree = juce::ValueTree::fromXml (*xml);
    upgradeState (tree);
    // keep the window size and the global bypass of the running instance
    if (apvts.state.hasProperty ("uiWidth")) tree.setProperty ("uiWidth", apvts.state.getProperty ("uiWidth"), nullptr);
    const float byp = apvts.getRawParameterValue (ParamID::bypass)->load();
    const float abm = apvts.getRawParameterValue (ParamID::abMatch)->load();
    apvts.replaceState (tree);
    if (auto* b = apvts.getParameter (ParamID::bypass)) b->setValueNotifyingHost (byp);
    if (auto* m = apvts.getParameter (ParamID::abMatch)) m->setValueNotifyingHost (abm);   // 1.0.2: a monitoring mode
    currentUserPreset = safePresetName (name);
    return true;
}

bool ClarityAudioProcessor::deleteUserPreset (const juce::String& name)
{
    const bool ok = userPresetDir().getChildFile (safePresetName (name) + ".clxpreset").deleteFile();
    if (ok && currentUserPreset == safePresetName (name)) currentUserPreset.clear();
    return ok;
}

juce::String ClarityAudioProcessor::currentPresetName() const
{
    return currentUserPreset.isNotEmpty() ? currentUserPreset
                                          : presets()[(size_t) juce::jlimit (0, (int) presets().size() - 1, currentPreset)].name;
}

// ---------------------------------------------------------------- state
void ClarityAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("preset", currentPreset, nullptr);
    state.setProperty ("userPreset", currentUserPreset, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void ClarityAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            upgradeState (tree);
            currentPreset = (int) tree.getProperty ("preset", 0);
            currentUserPreset = tree.getProperty ("userPreset", "").toString();
            apvts.replaceState (tree);
            history.clear();
        }
}
