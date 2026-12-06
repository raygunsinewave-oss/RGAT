#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

/**
    Factory banks + user presets (message thread only).

    - Factory presets live in banks (Raygun Essentials, Hyperpop, EDM, Trap, Underground,
      artist banks, Daft Punk). Loading one first resets every "sound" parameter to its
      default and then applies the preset, so nothing leaks between presets. Key, scale,
      input type, keyboard edits and MIDI settings are never touched.
    - Daft Punk presets switch the editor to the retro theme; every other preset switches
      back to the default theme.
    - User presets are complete APVTS snapshots (including the theme) stored as XML in
      <user app data>/Raygun's Plugins/<plugin name>/Presets (files ending .raygunpreset).
    - isModified() compares the current sound parameters with the values just after the
      last load/save, for the "*" marker in the preset bar.
*/
class PresetManager
{
public:
    struct FactoryPreset
    {
        juce::String bank;
        juce::String name;
        std::vector<std::pair<juce::String, float>> values;
    };

    explicit PresetManager (juce::AudioProcessorValueTreeState&);

    static const std::vector<FactoryPreset>& getFactoryPresets();
    static juce::StringArray getBankNames();
    static bool isRetroBank (const juce::String& bank)   { return bank == "Daft Punk"; }

    /** Parameter IDs a preset controls (everything that shapes the sound). */
    static const juce::StringArray& getSoundParameterIDs();

    void loadDefault();
    void loadFactoryPreset (int index);
    bool loadUserPreset (const juce::File& file);

    /** Save: overwrite the current user preset (returns false when there is none). */
    bool saveCurrentUserPreset();
    bool saveUserPreset (const juce::String& name);
    bool deleteCurrentUserPreset();
    bool deleteUserPreset (const juce::File& file);

    /** Step through factory presets then user presets, wrapping around. */
    void loadNext()       { step (1); }
    void loadPrevious()   { step (-1); }

    juce::Array<juce::File> getUserPresetFiles() const;
    juce::File getUserPresetDirectory() const;
    void revealPresetFolder() const;

    juce::String getCurrentPresetName() const;
    juce::String getCurrentBank() const;
    int getCurrentFactoryIndex() const noexcept   { return currentFactory; }
    juce::File getCurrentUserFile() const         { return currentUserFile; }
    bool isModified() const;

    /** After the host restores a session: pick up which preset it was and mark it clean. */
    void syncFromState();

    static constexpr const char* fileExtension = ".raygunpreset";

private:
    void resetSoundParameters();
    void setParameter (const juce::String& id, float value);
    void takeSnapshot();
    void step (int delta);

    juce::AudioProcessorValueTreeState& apvts;
    int currentFactory = -1;
    juce::File currentUserFile;
    std::vector<float> snapshot;
};
