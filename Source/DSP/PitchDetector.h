#pragma once

#include <juce_dsp/juce_dsp.h>
#include "DspCommon.h"
#include <array>
#include <memory>
#include <vector>

namespace raygun
{

/**
    Monophonic, causal pitch detector.

    Pipeline (all allocation-free after prepare()):
      1. The full-rate input is low-passed (4th-order Butterworth) and decimated by an
         integer factor to roughly 11-12.6 kHz.
      2. Every ~2 ms an analysis frame of (W + maxLag) decimated samples is taken, where
         W = maxLag = one period of the lowest detectable frequency for the INPUT TYPE.
      3. One FFT cross-correlation gives r(tau). Together with prefix sums of the energy it
         gives both:
           - the YIN difference function d(tau) and its cumulative-mean normalisation, and
           - the McLeod (MPM) normalised square difference function n(tau),
         so the MPM fallback costs almost nothing extra.
      4. YIN picks the first dip below the TRACKING-dependent threshold. If YIN finds no
         reliable dip, MPM's key-maximum picking is tried (when enabled).
      5. The period is refined to sub-sample accuracy at the full sample rate using a short
         difference-function search, so high notes are accurate to well under a cent.
      6. A 3-frame median and voicing hysteresis remove isolated octave errors and chatter.
*/
class PitchDetector
{
public:
    struct Result
    {
        bool  voiced     = false;
        float frequency  = 0.0f;   // Hz
        float period     = 0.0f;   // full-rate samples
        float confidence = 0.0f;   // 0..1 (1 - YIN aperiodicity, or MPM clarity)
        float rms        = 0.0f;   // RMS of the analysed window
    };

    void prepare (double sampleRate);
    void reset() noexcept;

    /** Sets the detection range. Safe on the audio thread (no allocation). */
    void setRange (float minHz, float maxHz) noexcept;

    /** 0 = relaxed (follows breathy / noisy input), 100 = strict. */
    void setTracking (float tracking0to100) noexcept;

    void setUseMpmFallback (bool shouldUse) noexcept   { useMpm = shouldUse; }

    /** Feeds one full-rate sample. Returns true when a new analysis result is available. */
    bool pushSample (float x) noexcept;

    const Result& getResult() const noexcept           { return result; }

    /** Seconds between analysis frames (the control rate of the corrector). */
    double getHopSeconds() const noexcept               { return (double) hopDecimated / decimatedRate; }

    int getDecimationFactor() const noexcept            { return decimation; }

private:
    void analyse() noexcept;
    float refinePeriodAtFullRate (float roughPeriod) noexcept;

    double sampleRate = 44100.0, decimatedRate = 11025.0;
    int decimation = 4, decimationCounter = 0;
    Biquad aaFilter1, aaFilter2;

    // Decimated history
    std::vector<float> decRing;
    int decMask = 0, decWrite = 0;

    // Full-rate history for refinement
    std::vector<float> fullRing;
    int fullMask = 0, fullWrite = 0;

    // Analysis sizes (decimated samples)
    int minLag = 2, maxLag = 64, window = 64, hopDecimated = 24, hopCounter = 0;
    int fftOrder = 8;
    std::array<std::unique_ptr<juce::dsp::FFT>, 16> ffts;

    std::vector<float> frame, fftA, fftB, prefixEnergy, diff, cmndf, nsdf, refineScratch;

    float yinThreshold = 0.2f, mpmClarityThreshold = 0.75f;
    bool useMpm = true;

    float minHz = 80.0f, maxHz = 1000.0f;

    // Post processing
    std::array<float, 3> medianHistory {};
    int medianCount = 0;
    int voicedRun = 0, unvoicedRun = 0, holdFrames = 10;
    bool voicedState = false;
    float lastFrequency = 0.0f;

    Result result;
};

} // namespace raygun
