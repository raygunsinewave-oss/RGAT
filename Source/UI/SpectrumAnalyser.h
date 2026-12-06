#pragma once

#include <juce_dsp/juce_dsp.h>
#include "../Shared/AnalysisBridge.h"
#include <array>

/** Everything the visualiser needs for one frame (computed on the message thread). */
struct VisualState
{
    static constexpr int numBands = 64;
    std::array<float, numBands> bands {};
    float rms = 0.0f, peak = 0.0f;
    float pitchHue = 0.0f;       // pitch class / 12
    float hasPitch = 0.0f;       // 0..1 smoothed
    float cents = 0.0f;          // -1 (flat) .. +1 (sharp), smoothed
    float correction = 0.0f;     // 0..1, how hard the tuner is working
    float active = 0.0f;         // 0 in silence, 1 with audio (smoothed)
    float time = 0.0f;
    std::array<float, 4> ripples { 9.0f, 9.0f, 9.0f, 9.0f };   // seconds since recent onsets
    int mode = 0;
    float intensity = 0.8f;

    // Theme colours (RGB 0..1) and the retro (Daft Punk) switch
    float retro = 0.0f;
    std::array<float, 3> baseCentre { 0.055f, 0.227f, 0.333f }, baseEdge { 0.039f, 0.122f, 0.180f },
                         accent { 0.118f, 0.722f, 0.941f }, accent2 { 0.949f, 0.549f, 0.220f };
};

/**
    GUI-side spectrum: drains the AnalysisBridge FIFO, keeps the newest 2048 samples and
    turns them into 64 log-spaced bands (60 Hz .. 16 kHz), normalised to 0..1 with a fast
    attack / slow release. Runs on the message thread only.
*/
class SpectrumAnalyser
{
public:
    SpectrumAnalyser();

    /** Pull new audio and recompute the bands. */
    void update (AnalysisBridge& bridge, double sampleRate);

    const std::array<float, VisualState::numBands>& getBands() const noexcept   { return bands; }

private:
    static constexpr int fftOrder = 11, fftSize = 1 << fftOrder;
    juce::dsp::FFT fft { fftOrder };
    juce::dsp::WindowingFunction<float> window { (size_t) fftSize, juce::dsp::WindowingFunction<float>::hann };
    std::array<float, fftSize> history {};
    std::array<float, fftSize * 2> fftData {};
    std::array<float, 8192> incoming {};
    std::array<float, VisualState::numBands> bands {};
};
