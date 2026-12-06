#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

/**
    Rotary slider with the Raygun interaction model:
      - vertical drag (Shift = fine adjustment, ~7x finer)
      - double-click resets to the parameter default
      - mouse-wheel support
      - hover tooltip with the exact value
*/
class FineSlider : public juce::Slider
{
public:
    FineSlider();

    juce::String tooltipName;

    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void valueChanged() override;

private:
    float lastY = 0.0f;
    double dragProportion = 0.0;
    bool customDrag = false;
};

//==============================================================================
/**
    A parameter knob plus its label plate.

    Style::large: knob with a dark rounded pill underneath showing "NAME  value".
    Style::small: header style; name above, knob left, value in cyan beside it.
    Style::compact: name above, knob in the middle, value below (effect rows).
*/
class KnobComponent : public juce::Component,
                      private juce::Slider::Listener
{
public:
    enum class Style { large, small, compact };

    KnobComponent (juce::AudioProcessorValueTreeState&, const juce::String& paramID,
                   const juce::String& displayName, Style, bool bipolar = false);
    ~KnobComponent() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    juce::Slider& getSlider() noexcept   { return slider; }

private:
    void sliderValueChanged (juce::Slider*) override   { repaint(); }
    juce::String valueText();

    FineSlider slider;
    juce::String name;
    Style style;
    juce::RangedAudioParameter* parameter = nullptr;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    juce::Rectangle<float> plate, nameArea, valueArea;
};
