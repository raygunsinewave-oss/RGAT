#pragma once

#include <juce_dsp/juce_dsp.h>
#include "DspCommon.h"
#include <array>
#include <memory>
#include <vector>

namespace raygun
{

/**
    LPC spectral-envelope correction applied to individual PSOLA grains.

    TD-PSOLA already preserves the formants of the voice (each grain keeps the vocal-tract
    response of one pitch period). This class moves formants independently of pitch,
    which is what THROAT does:

      1. analyse() fits an all-pole (LPC) model to a ~20 ms window of the input using the
         autocorrelation method + Levinson-Durbin, giving the envelope E(f) = 1 / |A(f)|.
      2. process() takes a grain to the frequency domain, multiplies it by the
         envelope-correction curve H(f) = E(f / s) / E(f) (the envelope warped by the
         formant scale s, divided by the original envelope), normalises energy and
         transforms back. The excitation (harmonics) is untouched, so pitch is unchanged.

    Everything is allocation-free after prepare().
*/
class FormantProcessor
{
public:
    void prepare (double sampleRate, int maxGrainLength, int maxAnalysisLength);
    void reset() noexcept   { hasEnvelope = false; }

    /** Fits the LPC envelope to a mono analysis segment. */
    void analyse (const float* mono, int length) noexcept;

    /** Applies the envelope warp in place. scale > 1 raises formants, < 1 lowers them. */
    void process (float* const* channels, int numChannels, int length, float scale) noexcept;

    int getMaxAnalysisLength() const noexcept   { return (int) analysisScratch.size(); }

private:
    double sampleRate = 44100.0;
    int lpcOrder = 24;
    bool hasEnvelope = false;

    std::vector<float> analysisScratch, autocorr, lpc, levinsonTmp;
    std::vector<float> fftBuffer, envelope, correction;
    std::array<std::vector<float>, 2> channelSpectra;
    std::array<std::unique_ptr<juce::dsp::FFT>, 18> ffts;
    int maxFftOrder = 6;
};

} // namespace raygun
