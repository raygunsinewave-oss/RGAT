#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Controls.h"
#include "KnobComponent.h"

/**
    The row under the main knobs:

      CREATE VIBRATO  SHAPE v | RATE | ONSET DELAY | ONSET RATE | VARIATION | PITCH AMT | AMPLITUDE AMT | FORMANT AMT
      VOCODER         [ON] CARRIER v | MIX | BANDS | RESPONSE | SIBILANCE | FORMANT
*/
class EffectsPanel : public juce::Component
{
public:
    explicit EffectsPanel (juce::AudioProcessorValueTreeState&);

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr float designWidth = 1695.0f, designHeight = 126.0f;

private:
    juce::Rectangle<int> scaled (float x, float y, float w, float h) const;

    juce::ComboBox shapeBox, carrierBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> shapeAttachment, carrierAttachment;
    KnobComponent rate, onsetDelay, onsetRate, variation, pitchAmt, amplitudeAmt, formantAmt;

    TextToggle vocoderToggle { "OFF", "ON" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> vocoderAttachment;
    KnobComponent vocMix, vocBands, vocResponse, vocSibilance, vocFormant;
};

//==============================================================================
/** Retro theme overlay: CRT scanlines and a soft vignette over the whole editor. */
class RetroOverlay : public juce::Component
{
public:
    RetroOverlay()   { setInterceptsMouseClicks (false, false); }
    void paint (juce::Graphics&) override;
};
