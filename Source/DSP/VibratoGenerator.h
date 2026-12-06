#pragma once

#include "DspCommon.h"

namespace raygun
{

/**
    CREATE VIBRATO: a synthetic vibrato added on top of the corrected pitch.

    Each new note restarts it: nothing during ONSET DELAY, then the depth ramps in over
    ONSET RATE. VARIATION adds slow random drift to rate and depth so it never sounds
    like a pure LFO. The same LFO can also wobble loudness (AMPLITUDE) and formants
    (FORMANT, needs the FORMANT switch on). Runs at the control rate (~2 ms).
*/
class VibratoGenerator
{
public:
    enum class Shape { none = 0, sine, triangle, square, sawtooth, numShapes };

    struct Settings
    {
        Shape shape = Shape::none;
        float rateHz = 5.5f;
        float onsetDelayMs = 0.0f, onsetRampMs = 200.0f;
        float variation = 0.0f;          // 0..100
        float pitchCents = 0.0f;         // 0..100
        float amplitudePct = 0.0f;       // 0..100
        float formantPct = 0.0f;         // 0..100
    };

    struct Output
    {
        float pitchSemitones = 0.0f;
        float gain = 1.0f;
        float formantRatio = 1.0f;
    };

    void reset() noexcept   { phase = 0.0f; noteSeconds = 0.0f; driftRate = driftDepth = 0.0f; }
    void noteStarted() noexcept   { noteSeconds = 0.0f; phase = 0.0f; }

    Output process (const Settings& s, bool voiced, float dt) noexcept
    {
        Output out;
        if (s.shape == Shape::none || ! voiced)
            return out;

        noteSeconds += dt;
        const float delay = s.onsetDelayMs * 0.001f;
        const float ramp = juce::jlimit (0.0f, 1.0f, (noteSeconds - delay) / juce::jmax (0.001f, s.onsetRampMs * 0.001f));
        if (ramp <= 0.0f)
            return out;

        // Slow random drift (VARIATION)
        const float v = s.variation / 100.0f;
        rng = rng * 1664525u + 1013904223u;
        const float r1 = (float) (rng >> 9) / 8388608.0f - 1.0f;
        rng = rng * 1664525u + 1013904223u;
        const float r2 = (float) (rng >> 9) / 8388608.0f - 1.0f;
        const float driftCoeff = 1.0f - std::exp (-dt / 0.25f);
        driftRate  += driftCoeff * (r1 - driftRate);
        driftDepth += driftCoeff * (r2 - driftDepth);

        const float rate = juce::jmax (0.05f, s.rateHz * (1.0f + 0.35f * v * driftRate * 4.0f));
        phase += rate * dt;
        phase -= std::floor (phase);

        float lfo = 0.0f;
        switch (s.shape)
        {
            case Shape::sine:     lfo = std::sin (juce::MathConstants<float>::twoPi * phase); break;
            case Shape::triangle: lfo = 1.0f - 4.0f * std::abs (phase - 0.5f); break;
            case Shape::square:   lfo = phase < 0.5f ? 1.0f : -1.0f; break;
            case Shape::sawtooth: lfo = 2.0f * phase - 1.0f; break;
            case Shape::none:
            case Shape::numShapes:
            default: break;
        }

        const float depth = ramp * juce::jmax (0.0f, 1.0f + 0.5f * v * driftDepth * 4.0f);
        out.pitchSemitones = lfo * depth * s.pitchCents / 100.0f;
        out.gain = juce::jmax (0.0f, 1.0f + 0.5f * lfo * depth * s.amplitudePct / 100.0f);
        out.formantRatio = std::exp2 (lfo * depth * 0.25f * s.formantPct / 100.0f);
        return out;
    }

private:
    float phase = 0.0f, noteSeconds = 0.0f, driftRate = 0.0f, driftDepth = 0.0f;
    uint32_t rng = 12345u;
};

} // namespace raygun
