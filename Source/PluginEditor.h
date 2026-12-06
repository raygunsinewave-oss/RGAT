#pragma once

#include "PluginProcessor.h"
#include "UI/CustomLookAndFeel.h"
#include "UI/HeaderBar.h"
#include "UI/KnobComponent.h"
#include "UI/PitchHUD.h"
#include "UI/PianoKeyboard.h"
#include "UI/GraphView.h"
#include "UI/Overlays.h"
#include "UI/SpectrumAnalyser.h"
#include "UI/EffectsPanel.h"
#include "UI/ScalePanel.h"

/**
    Main window (design size 1735 x 1036, resizable with a fixed aspect ratio).

    Layout (after the classic hardware-tuner arrangement):
      header strip (title, preset bar, global controls)
      main row: RETUNE SPEED, FLEX-TUNE | pitch HUD + visualiser | NATURAL VIBRATO, HUMANIZE
      CREATE VIBRATO + VOCODER row
      scale tools row + 12-note table, with TRANSPOSE / THROAT beside them
      keyboard with KEYBOARD EDIT / KEYBOARD MODE switches

    GRAPH mode (and the BASIC view) replace the middle panels with a full-width pitch graph.
    The Daft Punk preset bank switches the whole editor to the retro theme.
*/
class RaygunAudioProcessorEditor : public juce::AudioProcessorEditor,
                                   private juce::Timer,
                                   private juce::ValueTree::Listener
{
public:
    explicit RaygunAudioProcessorEditor (RaygunAudioProcessor&);
    ~RaygunAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr float designWidth = 1735.0f, designHeight = 1036.0f;

private:
    void timerCallback() override;
    void valueTreePropertyChanged (juce::ValueTree&, const juce::Identifier&) override;
    void valueTreeRedirected (juce::ValueTree&) override   { applyTheme(); }

    juce::Rectangle<int> scaled (float x, float y, float w, float h) const;
    float scale() const noexcept   { return (float) getWidth() / designWidth; }

    void setAdvancedView (bool);
    void setGraphMode (bool);
    void updateMiddleSection();
    void setVisualizerMode (int);
    void showOverlay (OverlayBase&, bool);
    void applyTheme();
    uint16_t currentAllowedMask() const;
    juce::String keyScaleText() const;

    RaygunAudioProcessor& processor;
    RaygunLookAndFeel lookAndFeel;
    juce::TooltipWindow tooltipWindow { this, 600 };

    HeaderBar header;
    KnobComponent retuneKnob, flexKnob, vibratoKnob, humanizeKnob;
    PitchHUD hud;
    EffectsPanel effects;
    ScaleToolsBar tools;
    NoteTable noteTable;
    KnobComponent transposeKnob, throatKnob;
    GraphView graph;
    PianoKeyboard keyboard;
    VerticalSwitch keyboardEditSwitch, keyboardModeSwitch;
    RetroOverlay retroOverlay;
    SettingsOverlay settings;
    HelpOverlay help;
    std::unique_ptr<juce::ParameterAttachment> formantWatcher;

    SpectrumAnalyser spectrum;
    VisualState visual;
    uint32_t lastOnsetCount = 0;
    double lastTimerTime = 0.0;
    bool advanced = true, graphMode = false, retroActive = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RaygunAudioProcessorEditor)
};
