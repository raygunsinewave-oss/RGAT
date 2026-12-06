#include "PresetManager.h"
#include "Parameters.h"

PresetManager::PresetManager (juce::AudioProcessorValueTreeState& state) : apvts (state) {}

const juce::StringArray& PresetManager::getSoundParameterIDs()
{
    using namespace ParamIDs;
    static const juce::StringArray ids
    {
        retuneSpeed, humanize, flexTune, naturalVibrato, transpose, throat, formant, classic, tracking,
        mix, ignoreVibrato,
        vibShape, vibRate, vibOnsetDelay, vibOnsetRate, vibVariation, vibPitch, vibAmplitude, vibFormant,
        vocoderOn, vocoderMix, vocoderCarrier, vocoderBands, vocoderResponse, vocoderSibilance, vocoderFormant
    };
    return ids;
}

void PresetManager::setParameter (const juce::String& id, float value)
{
    if (auto* p = apvts.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (value));
        p->endChangeGesture();
    }
}

void PresetManager::resetSoundParameters()
{
    for (const auto& id : getSoundParameterIDs())
        if (auto* p = apvts.getParameter (id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->getDefaultValue());
            p->endChangeGesture();
        }
}

void PresetManager::takeSnapshot()
{
    snapshot.clear();
    for (const auto& id : getSoundParameterIDs())
        if (auto* p = apvts.getParameter (id))
            snapshot.push_back (p->getValue());
}

bool PresetManager::isModified() const
{
    if (snapshot.empty())
        return false;
    size_t i = 0;
    for (const auto& id : getSoundParameterIDs())
        if (auto* p = apvts.getParameter (id))
            if (i < snapshot.size() && std::abs (p->getValue() - snapshot[i++]) > 1.0e-4f)
                return true;
    return false;
}

//==============================================================================
void PresetManager::loadDefault()
{
    resetSoundParameters();
    currentFactory = -1;
    currentUserFile = juce::File();
    apvts.state.setProperty (UIStateIDs::presetName, "Default", nullptr);
    apvts.state.setProperty (UIStateIDs::presetIndex, -1, nullptr);
    apvts.state.setProperty (UIStateIDs::theme, "default", nullptr);
    takeSnapshot();
}

void PresetManager::loadFactoryPreset (int index)
{
    const auto& presets = getFactoryPresets();
    if (! juce::isPositiveAndBelow (index, (int) presets.size()))
        return;

    const auto& preset = presets[(size_t) index];
    resetSoundParameters();
    for (const auto& [id, value] : preset.values)
        setParameter (id, value);

    currentFactory = index;
    currentUserFile = juce::File();
    apvts.state.setProperty (UIStateIDs::presetName, preset.name, nullptr);
    apvts.state.setProperty (UIStateIDs::presetIndex, index, nullptr);
    apvts.state.setProperty (UIStateIDs::theme, isRetroBank (preset.bank) ? "retro" : "default", nullptr);
    takeSnapshot();
}

juce::String PresetManager::getCurrentBank() const
{
    const auto& presets = getFactoryPresets();
    if (juce::isPositiveAndBelow (currentFactory, (int) presets.size()))
        return presets[(size_t) currentFactory].bank;
    return currentUserFile.existsAsFile() ? "User" : juce::String();
}

void PresetManager::step (int delta)
{
    const int numFactory = (int) getFactoryPresets().size();
    const auto users = getUserPresetFiles();
    const int total = numFactory + users.size();

    int current = currentFactory;
    if (current < 0 && currentUserFile.existsAsFile())
        current = numFactory + users.indexOf (currentUserFile);
    if (current < 0)
        current = delta > 0 ? -1 : 0;

    const int next = ((current + delta) % total + total) % total;
    if (next < numFactory)
        loadFactoryPreset (next);
    else
        loadUserPreset (users[next - numFactory]);
}

//==============================================================================
juce::File PresetManager::getUserPresetDirectory() const
{
    auto dir = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                   .getChildFile (RaygunConfig::companyName)
                   .getChildFile (RaygunConfig::pluginName)
                   .getChildFile ("Presets");
    if (! dir.exists())
        dir.createDirectory();
    return dir;
}

void PresetManager::revealPresetFolder() const
{
    getUserPresetDirectory().revealToUser();
}

juce::Array<juce::File> PresetManager::getUserPresetFiles() const
{
    auto files = getUserPresetDirectory().findChildFiles (juce::File::findFiles, false, juce::String ("*") + fileExtension);
    files.sort();
    return files;
}

bool PresetManager::saveUserPreset (const juce::String& rawName)
{
    const auto name = juce::File::createLegalFileName (rawName.trim());
    if (name.isEmpty())
        return false;

    apvts.state.setProperty (UIStateIDs::presetName, name, nullptr);
    apvts.state.setProperty (UIStateIDs::presetIndex, -1, nullptr);
    auto state = apvts.copyState();
    if (auto xml = state.createXml())
    {
        const auto file = getUserPresetDirectory().getChildFile (name + fileExtension);
        if (xml->writeTo (file))
        {
            currentFactory = -1;
            currentUserFile = file;
            takeSnapshot();
            return true;
        }
    }
    return false;
}

bool PresetManager::saveCurrentUserPreset()
{
    if (! currentUserFile.existsAsFile())
        return false;
    return saveUserPreset (currentUserFile.getFileNameWithoutExtension());
}

bool PresetManager::loadUserPreset (const juce::File& file)
{
    auto xml = juce::XmlDocument::parse (file);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return false;

    auto tree = juce::ValueTree::fromXml (*xml);
    tree.setProperty (UIStateIDs::presetName, file.getFileNameWithoutExtension(), nullptr);
    tree.setProperty (UIStateIDs::presetIndex, -1, nullptr);
    if (! tree.hasProperty (UIStateIDs::theme))
        tree.setProperty (UIStateIDs::theme, "default", nullptr);

    // Keep the current window size and view; a preset is about sound.
    for (auto id : { UIStateIDs::editorScale, UIStateIDs::advancedView, UIStateIDs::graphMode })
        if (apvts.state.hasProperty (id))
            tree.setProperty (id, apvts.state.getProperty (id), nullptr);

    apvts.replaceState (tree);
    currentFactory = -1;
    currentUserFile = file;
    takeSnapshot();
    return true;
}

bool PresetManager::deleteUserPreset (const juce::File& file)
{
    const bool ok = file.hasFileExtension (fileExtension) && file.deleteFile();
    if (ok && file == currentUserFile)
        currentUserFile = juce::File();
    return ok;
}

bool PresetManager::deleteCurrentUserPreset()
{
    return currentUserFile.existsAsFile() && deleteUserPreset (currentUserFile);
}

void PresetManager::syncFromState()
{
    const int index = (int) apvts.state.getProperty (UIStateIDs::presetIndex, -1);
    currentFactory = juce::isPositiveAndBelow (index, (int) getFactoryPresets().size()) ? index : -1;

    currentUserFile = juce::File();
    if (currentFactory < 0)
    {
        const auto candidate = getUserPresetDirectory().getChildFile (getCurrentPresetName() + fileExtension);
        if (candidate.existsAsFile())
            currentUserFile = candidate;
    }
    takeSnapshot();
}

juce::String PresetManager::getCurrentPresetName() const
{
    return apvts.state.getProperty (UIStateIDs::presetName, "Default").toString();
}
