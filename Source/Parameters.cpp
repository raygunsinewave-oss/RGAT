#include "Parameters.h"

juce::String ParamIDs::noteRemove (int pc) { return "noteRemove" + juce::String (pc); }
juce::String ParamIDs::noteBypass (int pc) { return "noteBypass" + juce::String (pc); }

juce::StringArray getInputTypeNames()
{
    juce::StringArray s;
    for (int i = 0; i < raygun::numInputTypes; ++i)
        s.add (getInputTypeSpec (i).name);
    return s;
}

juce::StringArray getKeyNames()
{
    return { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
}

juce::StringArray getScaleNames()
{
    return { "Chromatic", "Major", "Minor", "Harmonic Minor", "Melodic Minor",
             "Pentatonic Maj", "Pentatonic Min", "Blues", "Dorian", "Phrygian",
             "Lydian", "Mixolydian", "Locrian", "Custom" };
}

juce::StringArray getVibratoShapeNames()
{
    return { "None", "Sine Wave", "Triangle", "Square Wave", "Sawtooth" };
}

juce::StringArray getVocoderCarrierNames()
{
    return { "Saw", "Square", "Pulse", "Talk Box", "Super Saw" };
}

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    using namespace juce;
    using APF = AudioParameterFloat;
    using APC = AudioParameterChoice;
    using APB = AudioParameterBool;
    using API = AudioParameterInt;

    AudioProcessorValueTreeState::ParameterLayout layout;

    auto intText = [] (float v, int) { return String (roundToInt (v)); };

    // Retune speed in milliseconds, skewed so the musically important fast end gets more travel.
    {
        NormalisableRange<float> r (0.0f, 400.0f, 1.0f);
        r.setSkewForCentre (60.0f);
        layout.add (std::make_unique<APF> (ParameterID { ParamIDs::retuneSpeed, 1 }, "Retune Speed", r, 20.0f,
                                           AudioParameterFloatAttributes().withLabel ("ms").withStringFromValueFunction (intText)));
    }

    layout.add (std::make_unique<APF> (ParameterID { ParamIDs::humanize, 1 }, "Humanize",
                                       NormalisableRange<float> (0.0f, 100.0f, 1.0f), 0.0f,
                                       AudioParameterFloatAttributes().withStringFromValueFunction (intText)));

    layout.add (std::make_unique<APF> (ParameterID { ParamIDs::flexTune, 1 }, "Flex-Tune",
                                       NormalisableRange<float> (0.0f, 100.0f, 1.0f), 0.0f,
                                       AudioParameterFloatAttributes().withLabel ("cents").withStringFromValueFunction (intText)));

    layout.add (std::make_unique<APF> (ParameterID { ParamIDs::naturalVibrato, 1 }, "Natural Vibrato",
                                       NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f,
                                       AudioParameterFloatAttributes().withLabel ("dB")
                                           .withStringFromValueFunction ([] (float v, int) { return String (v, 1); })));

    layout.add (std::make_unique<APC> (ParameterID { ParamIDs::inputType, 1 }, "Input Type", getInputTypeNames(), 1));
    layout.add (std::make_unique<APC> (ParameterID { ParamIDs::key, 1 }, "Key", getKeyNames(), 0));
    layout.add (std::make_unique<APC> (ParameterID { ParamIDs::scale, 1 }, "Scale", getScaleNames(), 0));

    layout.add (std::make_unique<API> (ParameterID { ParamIDs::transpose, 1 }, "Transpose", -24, 24, 0,
                                       AudioParameterIntAttributes().withLabel ("st")
                                           .withStringFromValueFunction ([] (int v, int) { return v > 0 ? "+" + String (v) : String (v); })));

    layout.add (std::make_unique<APF> (ParameterID { ParamIDs::detune, 1 }, "Detune",
                                       NormalisableRange<float> (410.0f, 470.0f, 0.1f), 440.0f,
                                       AudioParameterFloatAttributes().withLabel ("Hz")
                                           .withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " Hz"; })));

    layout.add (std::make_unique<APF> (ParameterID { ParamIDs::tracking, 1 }, "Tracking",
                                       NormalisableRange<float> (0.0f, 100.0f, 1.0f), 50.0f,
                                       AudioParameterFloatAttributes().withStringFromValueFunction (intText)));

    layout.add (std::make_unique<APF> (ParameterID { ParamIDs::throat, 1 }, "Throat",
                                       NormalisableRange<float> (-100.0f, 100.0f, 1.0f), 0.0f,
                                       AudioParameterFloatAttributes()
                                           .withStringFromValueFunction ([] (float v, int) { auto i = roundToInt (v); return i > 0 ? "+" + String (i) : String (i); })));

    layout.add (std::make_unique<APB> (ParameterID { ParamIDs::formant, 1 }, "Formant", false));
    layout.add (std::make_unique<APB> (ParameterID { ParamIDs::classic, 1 }, "Classic", false));
    layout.add (std::make_unique<APC> (ParameterID { ParamIDs::keyboardEdit, 1 }, "Keyboard Edit", StringArray { "Remove", "Bypass" }, 0));
    layout.add (std::make_unique<APC> (ParameterID { ParamIDs::keyboardMode, 1 }, "Keyboard Mode", StringArray { "Latch", "Momentary" }, 1));
    layout.add (std::make_unique<APB> (ParameterID { ParamIDs::midiControl, 1 }, "MIDI Target", true));
    layout.add (std::make_unique<APB> (ParameterID { ParamIDs::mpmFallback, 1 }, "MPM Fallback", true));
    layout.add (std::make_unique<APB> (ParameterID { ParamIDs::bypass, 1 }, "Bypass", false));

    auto percentText = [] (float v, int) { return String (roundToInt (v)) + "%"; };

    layout.add (std::make_unique<APF> (ParameterID { ParamIDs::mix, 1 }, "Mix",
                                       NormalisableRange<float> (0.0f, 100.0f, 1.0f), 100.0f,
                                       AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction (intText)));
    layout.add (std::make_unique<APB> (ParameterID { ParamIDs::ignoreVibrato, 1 }, "Targeting Ignores Vibrato", true));
    layout.add (std::make_unique<APB> (ParameterID { ParamIDs::midiAllOctaves, 1 }, "MIDI All Octaves", false));
    layout.add (std::make_unique<APB> (ParameterID { ParamIDs::learnScale, 1 }, "Learn Scale From MIDI", false));

    // ---- Create Vibrato ----------------------------------------------------------------
    layout.add (std::make_unique<APC> (ParameterID { ParamIDs::vibShape, 1 }, "Vibrato Shape", getVibratoShapeNames(), 0));
    layout.add (std::make_unique<APF> (ParameterID { ParamIDs::vibRate, 1 }, "Vibrato Rate",
                                       NormalisableRange<float> (0.1f, 10.0f, 0.1f), 5.5f,
                                       AudioParameterFloatAttributes().withLabel ("Hz")
                                           .withStringFromValueFunction ([] (float v, int) { return String (v, 1); })));
    layout.add (std::make_unique<APF> (ParameterID { ParamIDs::vibOnsetDelay, 1 }, "Vibrato Onset Delay",
                                       NormalisableRange<float> (0.0f, 1000.0f, 1.0f), 0.0f,
                                       AudioParameterFloatAttributes().withLabel ("ms").withStringFromValueFunction (intText)));
    layout.add (std::make_unique<APF> (ParameterID { ParamIDs::vibOnsetRate, 1 }, "Vibrato Onset Rate",
                                       NormalisableRange<float> (0.0f, 1000.0f, 1.0f), 200.0f,
                                       AudioParameterFloatAttributes().withLabel ("ms").withStringFromValueFunction (intText)));
    layout.add (std::make_unique<APF> (ParameterID { ParamIDs::vibVariation, 1 }, "Vibrato Variation",
                                       NormalisableRange<float> (0.0f, 100.0f, 1.0f), 0.0f,
                                       AudioParameterFloatAttributes().withStringFromValueFunction (intText)));
    layout.add (std::make_unique<APF> (ParameterID { ParamIDs::vibPitch, 1 }, "Vibrato Pitch Amount",
                                       NormalisableRange<float> (0.0f, 100.0f, 1.0f), 0.0f,
                                       AudioParameterFloatAttributes().withLabel ("cents").withStringFromValueFunction (intText)));
    layout.add (std::make_unique<APF> (ParameterID { ParamIDs::vibAmplitude, 1 }, "Vibrato Amplitude Amount",
                                       NormalisableRange<float> (0.0f, 100.0f, 1.0f), 0.0f,
                                       AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction (intText)));
    layout.add (std::make_unique<APF> (ParameterID { ParamIDs::vibFormant, 1 }, "Vibrato Formant Amount",
                                       NormalisableRange<float> (0.0f, 100.0f, 1.0f), 0.0f,
                                       AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction (intText)));

    // ---- Vocoder -------------------------------------------------------------------------
    layout.add (std::make_unique<APB> (ParameterID { ParamIDs::vocoderOn, 1 }, "Vocoder", false));
    layout.add (std::make_unique<APF> (ParameterID { ParamIDs::vocoderMix, 1 }, "Vocoder Mix",
                                       NormalisableRange<float> (0.0f, 100.0f, 1.0f), 100.0f,
                                       AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction (percentText)));
    layout.add (std::make_unique<APC> (ParameterID { ParamIDs::vocoderCarrier, 1 }, "Vocoder Carrier", getVocoderCarrierNames(), 0));
    layout.add (std::make_unique<API> (ParameterID { ParamIDs::vocoderBands, 1 }, "Vocoder Bands", 8, 32, 20));
    layout.add (std::make_unique<APF> (ParameterID { ParamIDs::vocoderResponse, 1 }, "Vocoder Response",
                                       NormalisableRange<float> (2.0f, 100.0f, 1.0f), 15.0f,
                                       AudioParameterFloatAttributes().withLabel ("ms").withStringFromValueFunction (intText)));
    layout.add (std::make_unique<APF> (ParameterID { ParamIDs::vocoderSibilance, 1 }, "Vocoder Sibilance",
                                       NormalisableRange<float> (0.0f, 100.0f, 1.0f), 40.0f,
                                       AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction (percentText)));
    layout.add (std::make_unique<APF> (ParameterID { ParamIDs::vocoderFormant, 1 }, "Vocoder Formant",
                                       NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f,
                                       AudioParameterFloatAttributes().withLabel ("st")
                                           .withStringFromValueFunction ([] (float v, int) { return (v > 0.05f ? "+" : "") + String (v, 1); })));

    const auto keys = getKeyNames();
    for (int pc = 0; pc < 12; ++pc)
    {
        layout.add (std::make_unique<APB> (ParameterID { ParamIDs::noteRemove (pc), 1 }, "Remove " + keys[pc], false));
        layout.add (std::make_unique<APB> (ParameterID { ParamIDs::noteBypass (pc), 1 }, "Bypass " + keys[pc], false));
    }

    return layout;
}
