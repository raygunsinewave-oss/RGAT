#pragma once

#include "VisualizerGL.h"
#include "NoteDisplay.h"
#include "Controls.h"
#include <array>

/**
    The circular pitch-correction meter around the visualiser.

    Scale: -100 cents (bottom-left) through 0 (top) to +100 cents (bottom-right).
    Flat corrections fill an orange arc from 0 to the left, sharp corrections a
    cyan/teal arc to the right. Ballistics: fast attack, ~150 ms release, with a
    faint glowing trail. HOLD freezes the display.

    The inner circle is left transparent for the OpenGL visualiser.
*/
class PitchHUD : public juce::Component
{
public:
    PitchHUD();

    VisualizerGL& getVisualizer() noexcept   { return visualizer; }
    NoteDisplay& getNoteDisplay() noexcept   { return noteDisplay; }

    /** displayCents: -100 (flat) .. +100 (sharp). dt: seconds since the last call. */
    void setMeter (float displayCents, float dt);

    std::function<void()> onModeButton;

    void paint (juce::Graphics&) override;
    void resized() override;

    /** Inner (visualiser) circle in this component's coordinates. */
    juce::Rectangle<float> getInnerCircle() const;

    static constexpr float design = 640.0f;

private:
    float s() const noexcept   { return (float) getWidth() / design; }

    VisualizerGL visualizer;
    NoteDisplay noteDisplay;
    TextToggle holdButton { "HOLD" };
    IconButton modeButton { IconButton::Icon::visualizer };

    float meter = 0.0f;
    std::array<float, 12> trail {};
    int trailPos = 0;
};
