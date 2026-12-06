#pragma once

#include <juce_core/juce_core.h>
#include <cmath>
#include <cstdint>

namespace raygun
{

//==============================================================================
/** Detection range for each INPUT TYPE. The lowest frequency sets the analysis
    window and the shifter's look-ahead, and therefore the reported latency. */
struct InputTypeSpec
{
    const char* name;
    float minHz;
    float maxHz;
};

inline constexpr int numInputTypes = 5;

inline const InputTypeSpec& getInputTypeSpec (int index) noexcept
{
    // Soprano and Alto/Tenor stay under 10 ms of latency at 44.1 / 48 kHz.
    static const InputTypeSpec specs[numInputTypes] =
    {
        { "Soprano",         130.0f, 1100.0f },
        { "Alto/Tenor",      120.0f,  900.0f },
        { "Low Male",         65.0f,  450.0f },
        { "Instrument",       60.0f, 1600.0f },
        { "Bass Instrument",  30.0f,  500.0f },
    };
    return specs[juce::jlimit (0, numInputTypes - 1, index)];
}

/** The lowest frequency any input type can detect; used to size buffers once. */
inline constexpr float lowestDetectableHz = 30.0f;

//==============================================================================
inline float hzToMidi (float hz, float referenceA4) noexcept
{
    return 69.0f + 12.0f * std::log2 (hz / referenceA4);
}

inline float midiToHz (float midi, float referenceA4) noexcept
{
    return referenceA4 * std::exp2 ((midi - 69.0f) / 12.0f);
}

inline const char* pitchClassName (int pc) noexcept
{
    static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return names[((pc % 12) + 12) % 12];
}

inline int nextPowerOfTwo (int v) noexcept
{
    int p = 1;
    while (p < v) p <<= 1;
    return p;
}

//==============================================================================
/** Direct-form-II-transposed biquad with RBJ cookbook designs. Allocation free. */
struct Biquad
{
    float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f;
    float z1 = 0.0f, z2 = 0.0f;

    void setLowpass (double sampleRate, double cutoff, double q) noexcept
    {
        const double w0 = juce::MathConstants<double>::twoPi * juce::jlimit (1.0, sampleRate * 0.49, cutoff) / sampleRate;
        const double cosw = std::cos (w0), alpha = std::sin (w0) / (2.0 * q);
        const double a0 = 1.0 + alpha;
        b0 = (float) (((1.0 - cosw) * 0.5) / a0);
        b1 = (float) ((1.0 - cosw) / a0);
        b2 = b0;
        a1 = (float) ((-2.0 * cosw) / a0);
        a2 = (float) ((1.0 - alpha) / a0);
    }

    void setHighpass (double sampleRate, double cutoff, double q) noexcept
    {
        const double w0 = juce::MathConstants<double>::twoPi * juce::jlimit (1.0, sampleRate * 0.49, cutoff) / sampleRate;
        const double cosw = std::cos (w0), alpha = std::sin (w0) / (2.0 * q);
        const double a0 = 1.0 + alpha;
        b0 = (float) (((1.0 + cosw) * 0.5) / a0);
        b1 = (float) (-(1.0 + cosw) / a0);
        b2 = b0;
        a1 = (float) ((-2.0 * cosw) / a0);
        a2 = (float) ((1.0 - alpha) / a0);
    }

    /** Band-pass with 0 dB peak gain at the centre frequency. */
    void setBandpass (double sampleRate, double centre, double q) noexcept
    {
        const double w0 = juce::MathConstants<double>::twoPi * juce::jlimit (1.0, sampleRate * 0.49, centre) / sampleRate;
        const double cosw = std::cos (w0), alpha = std::sin (w0) / (2.0 * q);
        const double a0 = 1.0 + alpha;
        b0 = (float) (alpha / a0);
        b1 = 0.0f;
        b2 = (float) (-alpha / a0);
        a1 = (float) ((-2.0 * cosw) / a0);
        a2 = (float) ((1.0 - alpha) / a0);
    }

    void reset() noexcept { z1 = z2 = 0.0f; }

    inline float process (float x) noexcept
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
};

/** 4-point, 3rd-order Hermite interpolation. x is the fractional position between y0 and y1. */
inline float hermite (float x, float ym1, float y0, float y1, float y2) noexcept
{
    const float c0 = y0;
    const float c1 = 0.5f * (y1 - ym1);
    const float c2 = ym1 - 2.5f * y0 + 2.0f * y1 - 0.5f * y2;
    const float c3 = 0.5f * (y2 - ym1) + 1.5f * (y0 - y1);
    return ((c3 * x + c2) * x + c1) * x + c0;
}

} // namespace raygun
