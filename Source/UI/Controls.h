#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

/** Rounded pill toggle (CLASSIC, FORMANT, BASIC/ADVANCED, HOLD). Cyan when on. */
class TextToggle : public juce::Button
{
public:
    TextToggle (const juce::String& offText, const juce::String& onText = {});
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;

private:
    juce::String offLabel, onLabel;
};

//==============================================================================
/** Horizontal two-state pill switch with a cyan thumb: "AUTO [ o ] GRAPH". */
class PillSwitch : public juce::Button
{
public:
    PillSwitch (const juce::String& leftText, const juce::String& rightText);
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;

private:
    juce::String left, right;
};

//==============================================================================
/**
    Vertical two-position switch (KEYBOARD EDIT: REMOVE / BYPASS, KEYBOARD MODE:
    LATCH / MOMENTARY) bound to a two-choice parameter, with a cyan LED dot beside
    the active option.
*/
class VerticalSwitch : public juce::Component,
                       public juce::SettableTooltipClient
{
public:
    VerticalSwitch (juce::AudioProcessorValueTreeState&, const juce::String& paramID,
                    const juce::String& title, const juce::String& topOption, const juce::String& bottomOption);

    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    juce::String title, top, bottom;
    int index = 0;
    std::unique_ptr<juce::ParameterAttachment> attachment;
};

//==============================================================================
/** Cyan outline icon buttons for the header (settings gear, help "?", visualiser mode). */
class IconButton : public juce::Button
{
public:
    enum class Icon { gear, help, visualizer };
    explicit IconButton (Icon);
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;

private:
    Icon icon;
};

//==============================================================================
/** Original Raygun's Plugins logo: a stylised ray-gun firing an energy beam. */
class LogoComponent : public juce::Component
{
public:
    void paint (juce::Graphics&) override;
    static void drawGlyph (juce::Graphics&, juce::Rectangle<float> area);
};
