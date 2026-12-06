#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Controls.h"

class RaygunAudioProcessor;

/**
    Row of scale and MIDI tools:
      [SET MAJOR] [SET MINOR] [SET ALL] [BYPASS ALL] [REMOVE ALL]
      MIDI [TARGET NOTES] [LEARN SCALE] [ALL OCTAVES]   TARGETING [IGNORES VIBRATO]
*/
class ScaleToolsBar : public juce::Component
{
public:
    explicit ScaleToolsBar (RaygunAudioProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    RaygunAudioProcessor& processor;
    juce::TextButton setMajor { "Set Major" }, setMinor { "Set Minor" }, setAll { "Set All" },
                     bypassAll { "Bypass All" }, removeAll { "Remove All" };
    TextToggle targetNotes { "TARGET NOTES" }, learnScale { "LEARN SCALE" }, allOctaves { "ALL OCTAVES" },
               ignoreVibrato { "IGNORES VIBRATO" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> targetAttachment, learnAttachment,
                                                                          octavesAttachment, ignoreAttachment;
    juce::Rectangle<int> midiLabel, targetingLabel;
};

//==============================================================================
/**
    12-column note table, starting from the key's root:

        < >    A     A#    B    ...
        CENTS  0     100   200  ...
        BYPASS [ ]   [ ]   [ ]          orange when a note is bypassed
        REMOVE [ ]   [ ]   [ ]          lit when a note is out of the scale

    < > move the key down / up a semitone.
*/
class NoteTable : public juce::Component,
                  public juce::SettableTooltipClient
{
public:
    explicit NoteTable (RaygunAudioProcessor&);

    void setState (int key, uint16_t allowedMask, uint16_t bypassMask, int litPitchClass);

    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    juce::Rectangle<float> cell (int row, int column) const;   // column -1 = label column
    juce::Rectangle<float> arrowArea (bool right) const;

    RaygunAudioProcessor& processor;
    int key = 0, lit = -1;
    uint16_t allowed = 0xfff, bypassed = 0;
};
