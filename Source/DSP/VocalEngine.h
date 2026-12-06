#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include "PitchDetector.h"
#include "PitchCorrector.h"
#include "PitchShifter.h"
#include "ScaleQuantizer.h"
#include "VibratoGenerator.h"
#include "Vocoder.h"
#include <array>
#include <atomic>
#include <vector>

namespace raygun
{

/**
    The complete real-time chain, independent of the plug-in wrapper (unit-testable):

        input -> PitchDetector -> PitchCorrector (+ScaleQuantizer, MIDI, Create Vibrato)
              -> PitchShifter (PSOLA) -> [Vocoder blend] -> [Mix with dry] -> output

    Stereo is analysed as linked mono and shifted with shared epoch marks.
    All memory is allocated in prepare(); process() is lock- and allocation-free.
*/
class VocalEngine
{
public:
    struct Parameters
    {
        float retuneMs = 20.0f, humanize = 0.0f, flexTune = 0.0f, vibratoDb = 0.0f;
        float transpose = 0.0f, referenceA4 = 440.0f, tracking = 50.0f, throat = 0.0f;
        float mix = 100.0f;                    // dry/wet, percent
        int   inputType = 1, key = 0, scale = 0;
        uint16_t removedMask = 0, bypassMask = 0;
        bool  formant = false, classic = false, momentaryMidi = true, midiEnabled = true;
        bool  mpmFallback = true, bypass = false;
        bool  ignoreVibrato = true, midiAllOctaves = false, learnScale = false;

        VibratoGenerator::Settings vibrato;

        bool  vocoderOn = false;
        float vocoderMix = 100.0f;             // percent of vocoder vs tuned voice
        int   vocoderCarrier = 0;              // Vocoder::Carrier
        int   vocoderBands = 20;
        float vocoderResponseMs = 15.0f;
        float vocoderSibilance = 40.0f;        // percent
        float vocoderFormant = 0.0f;           // semitones
    };

    /** Values for the GUI, refreshed every detector frame. */
    struct Telemetry
    {
        bool  voiced = false;
        float detectedHz = 0.0f, detectedMidi = 0.0f, confidence = 0.0f;
        int   targetNote = -1;
        float deviationCents = 0.0f, correctionCents = 0.0f, outputMidi = 0.0f;
        bool  midiTargetActive = false;
    };

    void prepare (double sampleRate, int maxBlockSize, int numChannels);
    void reset() noexcept;

    /** Call once per block before process(). */
    void setParameters (const Parameters&) noexcept;

    void process (juce::AudioBuffer<float>& buffer, const juce::MidiBuffer& midi) noexcept;

    /** Host bypass: keeps the latency (delayed dry signal) without processing. */
    void processBypassed (juce::AudioBuffer<float>& buffer) noexcept;

    int getLatencySamples() const noexcept                 { return shifter.getLatencySamples(); }
    static int computeLatencySamples (double sampleRate, int inputType) noexcept;

    const Telemetry& getTelemetry() const noexcept          { return telemetry; }
    float getBlockRms() const noexcept                      { return blockRms; }
    float getBlockPeak() const noexcept                     { return blockPeak; }
    uint32_t getOnsetCount() const noexcept                 { return onsetCount; }

    /** 128-bit mask of MIDI notes currently held (4 x 32 bits). */
    std::array<uint32_t, 4> getHeldNotesMask() const noexcept;

    /** LEARN SCALE: pitch classes played on MIDI since learning was switched on. */
    uint16_t getLearnedMask() const noexcept                { return learnedMask.load(); }

private:
    void handleMidiMessage (const juce::MidiMessage&) noexcept;
    int  currentMidiTarget() const noexcept;
    void processRange (juce::AudioBuffer<float>& buffer, int start, int numSamples) noexcept;
    void onAnalysisFrame() noexcept;
    void applyInputType (int type) noexcept;

    double sampleRate = 44100.0;
    int numChannels = 2;

    PitchDetector    detector;
    ScaleQuantizer   quantizer;
    PitchCorrector   corrector;
    PitchShifter     shifter;
    VibratoGenerator vibratoGen;
    Vocoder          vocoder;

    Parameters params;
    int activeInputType = -1;
    bool wasMomentary = true, wasLearning = false;

    // Parameter smoothing (control rate for pitch parameters, audio rate for mixes)
    juce::SmoothedValue<float> retuneSmoothed, humanizeSmoothed, flexSmoothed, vibratoSmoothed,
                               transposeSmoothed, referenceSmoothed, throatSmoothed, trackingSmoothed;
    juce::SmoothedValue<float> bypassMix, dryWetMix, vocoderBlend;

    // INPUT TYPE changes alter the latency and reset the shifter: fade out, switch,
    // wait for the new delay line to fill, fade back in (no clicks).
    juce::SmoothedValue<float> switchGain;
    bool inputTypeSwitchPending = false;
    int fadeInCountdown = -1;

    // Create Vibrato state
    int lastTargetForVibrato = -1;
    bool lastVoicedForVibrato = false;
    float vibratoGainTarget = 1.0f, vibratoGain = 1.0f, vibratoGainCoeff = 0.0f;

    // Vocoder carrier pitches, delayed by the latency so they line up with the output
    std::vector<std::array<float, Vocoder::maxVoices>> carrierDelay;
    std::array<float, Vocoder::maxVoices> carrierNow {};
    int carrierMask = 0, carrierWrite = 0;
    float lastCarrierHz = 0.0f;

    // MIDI note state
    std::array<bool, 128> held {};
    std::array<int, 128> heldOrder {};
    int heldCount = 0;
    int latchedNote = -1;
    std::atomic<uint16_t> learnedMask { 0 };

    // Onset detection (fast vs slow energy envelopes)
    float fastEnv = 0.0f, slowEnv = 0.0f, fastCoeff = 0.0f, slowCoeff = 0.0f;
    int onsetRefractory = 0;
    uint32_t onsetCount = 0;

    float blockRms = 0.0f, blockPeak = 0.0f;
    Telemetry telemetry;
};

} // namespace raygun
