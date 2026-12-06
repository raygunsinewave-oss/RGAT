#pragma once

#include "DspCommon.h"
#include <array>
#include <vector>

namespace raygun
{

/**
    Polyphonic channel vocoder (the robot voice of the Daft Punk bank).

    Modulator: the singer (dry voice, latency-aligned). It is split into N log-spaced
    band-pass channels (100 Hz .. 9 kHz) whose envelopes are followed.
    Carrier: an internal synth with up to 4 voices. Its pitch follows the tuned voice,
    or the held MIDI notes when MIDI is playing (chords). The carrier is split into the
    same bands (optionally shifted by FORMANT) and each band is scaled by the voice's
    envelope. High-passed voice is mixed back in for consonants ("sibilance").

    Allocation-free after prepare(); everything runs per sample on the audio thread.
*/
class Vocoder
{
public:
    enum class Carrier { saw = 0, square, pulse, talkBox, superSaw, numCarriers };

    static constexpr int maxBands = 32;
    static constexpr int maxVoices = 4;

    void prepare (double sampleRate);
    void reset() noexcept;

    /** Rebuilds the filter banks if anything changed (no allocation). */
    void setup (int numBands, float formantShiftSemitones, float responseMs) noexcept;
    void setCarrier (Carrier c) noexcept        { carrier = c; }
    void setSibilance (float amount01) noexcept { sibilance = juce::jlimit (0.0f, 1.0f, amount01); }

    /** Voice frequencies in Hz (0 = voice off). Glides over a few ms. */
    void setVoices (const float* frequencies, int numVoices) noexcept;

    /** One sample: modulator in, vocoded sample out. */
    float processSample (float modulator) noexcept;

private:
    float renderCarrier() noexcept;
    void designBands() noexcept;

    double sampleRate = 44100.0;
    int bands = 20;
    float formantShift = 0.0f, response = 15.0f;
    Carrier carrier = Carrier::saw;
    float sibilance = 0.4f;

    struct Band
    {
        Biquad mod1, mod2, car1, car2;
        float env = 0.0f;
    };
    std::array<Band, maxBands> bank;
    float attackCoeff = 0.0f, releaseCoeff = 0.0f;

    struct Voice
    {
        float freq = 0.0f, target = 0.0f;
        std::array<float, 3> phase { 0.0f, 0.33f, 0.66f };
    };
    std::array<Voice, maxVoices> voices;
    int activeVoices = 1;
    float glideCoeff = 0.0f;

    Biquad sibilanceFilter, mouth1, mouth2;
    float modRms = 0.0f, outRms = 0.0f, makeup = 1.0f, rmsCoeff = 0.0f, modPeak = 0.0f, peakRelease = 0.0f;
    uint32_t noiseState = 22222u;
};

} // namespace raygun
