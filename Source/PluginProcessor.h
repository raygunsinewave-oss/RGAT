#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Parameters.h"
#include "PresetManager.h"
#include "Shared/AnalysisBridge.h"
#include "DSP/VocalEngine.h"

class RaygunAudioProcessor : public juce::AudioProcessor,
                             private juce::Timer
{
public:
    RaygunAudioProcessor();
    ~RaygunAudioProcessor() override;

    //==============================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    using AudioProcessor::processBlockBypassed;

    juce::AudioProcessorParameter* getBypassParameter() const override   { return bypassParam; }

    //==============================================================================
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                     { return true; }

    const juce::String getName() const override         { return JucePlugin_Name; }
    bool acceptsMidi() const override                   { return true; }
    bool producesMidi() const override                  { return false; }
    bool isMidiEffect() const override                  { return false; }
    double getTailLengthSeconds() const override        { return 0.0; }

    //==============================================================================
    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==============================================================================
    /** Keyboard click from the GUI (message thread). In REMOVE mode the note is toggled
        in/out of the scale (converting the current scale to Custom first); in BYPASS mode
        its bypass flag is toggled. */
    void handleKeyboardNoteClick (int pitchClass);

    uint16_t getRemovedMask() const noexcept;
    uint16_t getBypassMask() const noexcept;

    /** Note table / scale tools (message thread). */
    void toggleNoteRemove (int pitchClass);
    void toggleNoteBypass (int pitchClass);
    enum class ScaleAction { setMajor, setMinor, setAll, bypassAll, removeAll };
    void applyScaleAction (ScaleAction);

    /** Sets a parameter from the message thread as one undoable host gesture. */
    void setParameterValue (const juce::String& id, float plainValue);

    juce::AudioProcessorValueTreeState apvts;
    AnalysisBridge bridge;
    PresetManager presets { apvts };

private:
    void timerCallback() override;
    raygun::VocalEngine::Parameters readParameters() const noexcept;

    raygun::VocalEngine engine;

    // Cached raw parameter values (lock-free reads on the audio thread)
    std::atomic<float>* retune = nullptr;
    std::atomic<float>* humanize = nullptr;
    std::atomic<float>* flex = nullptr;
    std::atomic<float>* vibrato = nullptr;
    std::atomic<float>* inputType = nullptr;
    std::atomic<float>* key = nullptr;
    std::atomic<float>* scale = nullptr;
    std::atomic<float>* transpose = nullptr;
    std::atomic<float>* detune = nullptr;
    std::atomic<float>* tracking = nullptr;
    std::atomic<float>* throat = nullptr;
    std::atomic<float>* formant = nullptr;
    std::atomic<float>* classic = nullptr;
    std::atomic<float>* keyboardMode = nullptr;
    std::atomic<float>* midiControl = nullptr;
    std::atomic<float>* mpmFallback = nullptr;
    std::atomic<float>* bypass = nullptr;
    std::atomic<float>* mix = nullptr;
    std::atomic<float>* ignoreVibrato = nullptr;
    std::atomic<float>* midiAllOctaves = nullptr;
    std::atomic<float>* learnScale = nullptr;
    std::atomic<float>* vibShape = nullptr;
    std::atomic<float>* vibRate = nullptr;
    std::atomic<float>* vibOnsetDelay = nullptr;
    std::atomic<float>* vibOnsetRate = nullptr;
    std::atomic<float>* vibVariation = nullptr;
    std::atomic<float>* vibPitch = nullptr;
    std::atomic<float>* vibAmplitude = nullptr;
    std::atomic<float>* vibFormant = nullptr;
    std::atomic<float>* vocoderOn = nullptr;
    std::atomic<float>* vocoderMix = nullptr;
    std::atomic<float>* vocoderCarrier = nullptr;
    std::atomic<float>* vocoderBands = nullptr;
    std::atomic<float>* vocoderResponse = nullptr;
    std::atomic<float>* vocoderSibilance = nullptr;
    std::atomic<float>* vocoderFormant = nullptr;
    uint16_t lastAppliedLearnMask = 0;
    std::array<std::atomic<float>*, 12> noteRemove {}, noteBypass {};
    juce::AudioProcessorParameter* bypassParam = nullptr;

    std::atomic<int> engineLatency { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RaygunAudioProcessor)
};
