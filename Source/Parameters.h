#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "DSP/DspCommon.h"

//==============================================================================
//  Branding. JucePlugin_Name / JucePlugin_Manufacturer come from CMakeLists.txt
//  (RAYGUN_PLUGIN_NAME / RAYGUN_COMPANY_NAME), so renaming happens in one place.
//==============================================================================
namespace RaygunConfig
{
   #ifdef JucePlugin_Name
    inline const juce::String pluginName  { JucePlugin_Name };
    inline const juce::String companyName { JucePlugin_Manufacturer };
   #else
    inline const juce::String pluginName  { "Raygun AutoTune V2" };
    inline const juce::String companyName { "Raygun's Plugins" };
   #endif
}

//==============================================================================
namespace ParamIDs
{
    inline constexpr const char* retuneSpeed    = "retuneSpeed";
    inline constexpr const char* humanize       = "humanize";
    inline constexpr const char* flexTune       = "flexTune";
    inline constexpr const char* naturalVibrato = "naturalVibrato";
    inline constexpr const char* inputType      = "inputType";
    inline constexpr const char* key            = "key";
    inline constexpr const char* scale          = "scale";
    inline constexpr const char* transpose      = "transpose";
    inline constexpr const char* detune         = "detune";
    inline constexpr const char* tracking       = "tracking";
    inline constexpr const char* throat         = "throat";
    inline constexpr const char* formant        = "formant";
    inline constexpr const char* classic        = "classic";
    inline constexpr const char* keyboardEdit   = "keyboardEdit";
    inline constexpr const char* keyboardMode   = "keyboardMode";
    inline constexpr const char* midiControl    = "midiControl";
    inline constexpr const char* mpmFallback    = "mpmFallback";
    inline constexpr const char* bypass         = "bypass";
    inline constexpr const char* mix            = "mix";
    inline constexpr const char* ignoreVibrato  = "ignoreVibrato";
    inline constexpr const char* midiAllOctaves = "midiAllOctaves";
    inline constexpr const char* learnScale     = "learnScale";

    // Create Vibrato
    inline constexpr const char* vibShape       = "vibShape";
    inline constexpr const char* vibRate        = "vibRate";
    inline constexpr const char* vibOnsetDelay  = "vibOnsetDelay";
    inline constexpr const char* vibOnsetRate   = "vibOnsetRate";
    inline constexpr const char* vibVariation   = "vibVariation";
    inline constexpr const char* vibPitch       = "vibPitch";
    inline constexpr const char* vibAmplitude   = "vibAmplitude";
    inline constexpr const char* vibFormant     = "vibFormant";

    // Vocoder
    inline constexpr const char* vocoderOn       = "vocoderOn";
    inline constexpr const char* vocoderMix      = "vocoderMix";
    inline constexpr const char* vocoderCarrier  = "vocoderCarrier";
    inline constexpr const char* vocoderBands    = "vocoderBands";
    inline constexpr const char* vocoderResponse = "vocoderResponse";
    inline constexpr const char* vocoderSibilance = "vocoderSibilance";
    inline constexpr const char* vocoderFormant  = "vocoderFormant";

    /** Per pitch-class flags edited from the on-screen keyboard (0 = C ... 11 = B). */
    juce::String noteRemove (int pitchClass);
    juce::String noteBypass (int pitchClass);
}

/** Non-parameter UI state stored in the APVTS ValueTree (saved with the session). */
namespace UIStateIDs
{
    inline const juce::Identifier advancedView     { "advancedView" };
    inline const juce::Identifier graphMode        { "graphMode" };
    inline const juce::Identifier visualizerMode   { "visualizerMode" };
    inline const juce::Identifier visualizerAmount { "visualizerIntensity" };
    inline const juce::Identifier presetName       { "presetName" };
    inline const juce::Identifier editorScale      { "editorScale" };
    inline const juce::Identifier theme            { "theme" };          // "default" or "retro"
    inline const juce::Identifier presetIndex      { "presetIndex" };      // factory preset index, -1 otherwise
}

//==============================================================================
using raygun::getInputTypeSpec;

juce::StringArray getInputTypeNames();
juce::StringArray getKeyNames();
juce::StringArray getScaleNames();
juce::StringArray getVibratoShapeNames();
juce::StringArray getVocoderCarrierNames();

/** Index of the "Custom" entry in the scale list. */
inline constexpr int customScaleIndex = 13;

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
