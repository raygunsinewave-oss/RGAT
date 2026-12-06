#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

/**
    Overlay in the exact centre of the visualiser:
      - a huge, thin, glowing cyan note letter (target note, or an em dash when there is
        no pitch), on a soft dark radial vignette so it stays legible,
      - the selected KEY + SCALE in light-grey caps,
      - a tiny readout of the detected pitch: "A4 · 440.2 Hz",
      - the visualiser mode name, briefly, after it changes.
*/
class NoteDisplay : public juce::Component
{
public:
    NoteDisplay();

    void setReading (bool voiced, int targetNote, float detectedHz, float detectedMidi, bool midiTarget);
    void setKeyScale (const juce::String& text);
    void showModeName (const juce::String& name);

    /** Advance fades (called from the editor timer). */
    void advance (float dtSeconds);

    void paint (juce::Graphics&) override;

private:
    static void drawDotMatrix (juce::Graphics&, const juce::String& text, juce::Point<float> centre, float height);

    juce::String noteText { juce::String::fromUTF8 ("\xe2\x80\x94") }, keyScaleText, readoutText, modeText;
    float modeAlpha = 0.0f;
    bool midi = false;
};
