#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <array>

/**
    Scrollable piano keyboard (C1..B6, four octaves visible).

    - White keys with a soft gradient, glossy black keys.
    - Notes outside the effective scale are dimmed grey; bypassed notes carry an orange bar.
    - The current target note lights solid cyan; incoming MIDI notes light up too.
    - Clicking a key reports its pitch class (the processor toggles it in/out of the scale
      or its bypass flag, depending on KEYBOARD EDIT).
    - Scroll with the mouse wheel or by dragging the strip above the keys.
*/
class PianoKeyboard : public juce::Component,
                      public juce::SettableTooltipClient
{
public:
    PianoKeyboard();

    void setState (uint16_t allowedMask, uint16_t bypassMask, int litNote, const std::array<uint32_t, 4>& midiNotes);

    std::function<void (int pitchClass)> onNoteClicked;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    static constexpr int lowestNote = 24;           // C1
    static constexpr int numWhiteKeys = 42;         // 6 octaves
    static constexpr int visibleWhiteKeys = 28;     // 4 octaves

private:
    juce::Rectangle<float> keyArea() const;
    juce::Rectangle<float> scrollArea() const;
    float whiteWidth() const;
    juce::Rectangle<float> whiteKeyRect (int whiteIndex) const;
    juce::Rectangle<float> blackKeyRect (int whiteIndexLeft) const;
    int noteAt (juce::Point<float>) const;
    void setOffset (float newOffset);

    static int whiteIndexToNote (int whiteIndex);
    static bool hasBlackAfter (int whiteIndex);

    uint16_t allowed = 0xfff, bypassed = 0;
    int lit = -1;
    std::array<uint32_t, 4> midi {};
    float offset = 7.0f;          // first visible white key (7 = C2)
    bool draggingScroll = false;
    float dragStartX = 0.0f, dragStartOffset = 0.0f;
};
