#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Controls.h"

class RaygunAudioProcessor;

/** Dimmed full-editor backdrop with a centred raised panel; click outside to close. */
class OverlayBase : public juce::Component
{
public:
    explicit OverlayBase (const juce::String& title);

    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent&) override;

    /** Panel area in design units (the editor's 1735 x 1036 space). */
    void setPanelDesignBounds (juce::Rectangle<float> r)   { panelDesign = r; resized(); }

    std::function<void()> onClose;

protected:
    juce::Rectangle<int> panelBounds() const;
    float scale() const noexcept   { return (float) getWidth() / 1735.0f; }

    juce::String title;
    juce::Rectangle<float> panelDesign { 520.0f, 150.0f, 695.0f, 640.0f };
    juce::TextButton closeButton { "Close" };
};

//==============================================================================
/** Visualiser mode and intensity, MPM detector fallback, latency info. */
class SettingsOverlay : public OverlayBase
{
public:
    explicit SettingsOverlay (RaygunAudioProcessor&);

    void resized() override;
    void paint (juce::Graphics&) override;

    /** Refresh readouts (call when shown). */
    void refresh (const juce::String& rendererName);

    std::function<void (int mode)> onVisualizerModeChanged;
    std::function<void (float intensity)> onIntensityChanged;

private:
    RaygunAudioProcessor& processor;
    juce::ComboBox visModeBox;
    juce::Slider intensity;
    TextToggle mpmToggle { "OFF", "ON" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> mpmAttachment;
    juce::String infoText;
};

//==============================================================================
/** Scrollable explanation of every control. */
class HelpOverlay : public OverlayBase
{
public:
    HelpOverlay();
    void resized() override;

private:
    juce::TextEditor text;
};
