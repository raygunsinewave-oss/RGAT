#pragma once

#include "FormantProcessor.h"
#include <array>
#include <vector>

namespace raygun
{

/**
    Low-latency, pitch-synchronous overlap-add (TD-PSOLA) pitch shifter.

    Analysis (epoch marks)
      A low-passed copy of the input is scanned for one peak per pitch period: each new
      mark is searched within +/- T/4 of (previous mark + T), where T is the period from
      the PitchDetector. In unvoiced/silent passages marks are placed at a fixed spacing.

    Synthesis
      Synthesis marks advance by Ts = Ta / ratio. For every synthesis mark the nearest
      analysis mark whose grain is already fully available is chosen (marks are repeated
      when shifting up and skipped when shifting down), and that grain is overlap-added
      with its epoch on the synthesis mark.

      Grains are epoch-anchored and asymmetric: a grain starts just before its epoch and
      runs to just before the next one, with short complementary raised-cosine crossfades
      at the boundaries. This needs only ~1 period of look-ahead (instead of the 2-3
      periods of classic symmetric 2T grains), which is what keeps the latency below
      10 ms for vocal ranges, and it reconstructs the input exactly when no shift is
      applied. When shifting down, the space after one period is left silent, exactly as
      in classic PSOLA.

    Formants
      - FORMANT on:  grains are not resampled, so formants stay put (natural PSOLA
                     behaviour). THROAT then warps formants through the FormantProcessor.
      - FORMANT off: each grain is resampled by the pitch ratio, so formants move with
                     pitch, which gives the classic "hard-tune" character.

    Stereo is processed as linked mono: one set of marks (from the mono sum) drives
    identical grain positions in every channel, preserving the stereo image.
*/
class PitchShifter
{
public:
    static constexpr int maxChannels = 2;

    void prepare (double sampleRate, int numChannels);

    /** Sets the latency and longest expected period. Resets the state; call when the
        INPUT TYPE changes. Not real-time safe only in the sense that it clears buffers. */
    void configure (int latencySamples, float maxPeriodSamples) noexcept;

    void reset() noexcept;

    /** Updates the analysis (period in samples, 0 when unvoiced) and the pitch shift. */
    void setControl (float periodSamples, float shiftSemitones) noexcept;

    void setFormantMode (bool preserveFormants, float formantScale) noexcept;

    /** Processes one sample frame. `dry` receives the input delayed by the latency. */
    void processFrame (const float* in, float* out, float* dry) noexcept;

    int getLatencySamples() const noexcept   { return latency; }

    /** Latency needed to hold one full period of the lowest frequency, plus crossfades. */
    static int computeLatency (double sampleRate, float minHz) noexcept;

private:
    struct Mark
    {
        int64_t pos = 0;      // absolute input index of the epoch
        float period = 0.0f;  // local period in samples
        bool voiced = false;
    };

    void updateMarks() noexcept;
    void scheduleGrain (int64_t outputIndex) noexcept;
    float readInput (int ch, double position) const noexcept;
    void pushMark (const Mark&) noexcept;

    double sampleRate = 44100.0;
    int numChannels = 1;
    int latency = 256;
    float maxPeriod = 512.0f, minPeriod = 16.0f, unvoicedPeriod = 220.0f;
    float maxCrossfade = 22.0f;
    int lpGroupDelay = 0;
    static constexpr int guard = 4;

    // Input history
    std::array<std::vector<float>, maxChannels> inRing;
    std::vector<float> markerRing;           // low-passed mono, used to find epochs
    int ringMask = 0;
    int64_t inputCount = 0;                  // number of samples written so far
    Biquad markerFilter;

    // Output overlap-add accumulator
    std::array<std::vector<float>, maxChannels> olaRing;

    // Epoch marks (ring, ascending positions)
    static constexpr int markCapacity = 1024;
    std::array<Mark, markCapacity> marks;
    int markHead = 0, markCount = 0;
    int64_t lastPeakPos = -1;

    // Synthesis state
    bool synthStarted = false, firstGrainDone = false;
    double nextSynthMark = 0.0, boundaryStart = 0.0, boundaryWidth = 0.0;

    // Control
    float currentPeriod = 0.0f, currentShift = 0.0f;
    bool preserveFormants = true;
    float formantScale = 1.0f;

    // Grain scratch + formant processing
    std::array<std::vector<float>, maxChannels> grain;
    std::vector<float> analysisMono;
    int samplesSinceFormantAnalysis = 0;
    FormantProcessor formant;
};

} // namespace raygun
