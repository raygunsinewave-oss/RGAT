#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Controls.h"
#include "KnobComponent.h"
#include "PresetBar.h"

class PresetManager;

/**
    Recessed strip across the top, split into dark rounded modules:

    [Logo] | VIEW | INPUT TYPE | KEY | SCALE | TITLE + preset bar | AUTO/GRAPH, CLASSIC,
    FORMANT | DETUNE | TRACKING | MIX | BYPASS | settings / help
*/
class HeaderBar : public juce::Component
{
public:
    HeaderBar (juce::AudioProcessorValueTreeState&, PresetManager&);

    void paint (juce::Graphics&) override;
    void resized() override;

    void setAdvancedView (bool advanced);
    void setGraphMode (bool graph);

    std::function<void (bool advanced)> onViewChanged;
    std::function<void (bool graph)> onGraphModeChanged;
    std::function<void()> onSettingsClicked, onHelpClicked, onPresetChanged;

    static constexpr float designWidth = 1715.0f, designHeight = 104.0f;

private:
    struct Module
    {
        juce::Rectangle<float> design;   // in design coordinates
        juce::String label;
        bool advancedOnly = false;
    };

    juce::Rectangle<int> scaled (juce::Rectangle<float> design) const;
    float scale() const noexcept   { return (float) getWidth() / designWidth; }

    juce::AudioProcessorValueTreeState& apvts;
    std::vector<Module> modules;
    bool advanced = true;

    LogoComponent logo;
    TextToggle viewToggle { "BASIC", "ADVANCED" };
    juce::ComboBox inputTypeBox, keyBox, scaleBox;
    PresetBar presetBar;
    PillSwitch autoGraph { "AUTO", "GRAPH" };
    TextToggle classicToggle { "CLASSIC" }, formantToggle { "FORMANT" }, bypassToggle { "BYPASS" };
    KnobComponent detune, tracking, mix;
    IconButton settingsButton { IconButton::Icon::gear }, helpButton { IconButton::Icon::help };

    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> inputTypeAttachment, keyAttachment, scaleAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> classicAttachment, formantAttachment, bypassAttachment;
};
