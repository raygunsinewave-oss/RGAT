#include "PitchDetector.h"
#include <algorithm>

namespace raygun
{

void PitchDetector::prepare (double fs)
{
    sampleRate    = fs;
    decimation    = juce::jmax (1, (int) std::round (fs / 12000.0));
    decimatedRate = fs / decimation;

    // Anti-alias filter for the decimator: 4th-order Butterworth (two biquads).
    const double cutoff = juce::jmin (4500.0, decimatedRate * 0.4);
    aaFilter1.setLowpass (fs, cutoff, 0.5411961);
    aaFilter2.setLowpass (fs, cutoff, 1.3065630);

    // Worst-case sizes (lowest detectable frequency) so setRange() never allocates.
    const int worstMaxLag = (int) std::ceil (decimatedRate / lowestDetectableHz) + 2;
    const int worstFrame  = 2 * worstMaxLag + 4;
    const int worstFft    = nextPowerOfTwo (worstFrame + 1);

    decRing.assign ((size_t) nextPowerOfTwo (worstFrame * 2), 0.0f);
    decMask = (int) decRing.size() - 1;

    const int worstFullPeriod = (int) std::ceil (fs / lowestDetectableHz) + decimation * 2 + 8;
    fullRing.assign ((size_t) nextPowerOfTwo (worstFullPeriod * 3), 0.0f);
    fullMask = (int) fullRing.size() - 1;
    refineScratch.assign ((size_t) worstFullPeriod * 3, 0.0f);

    frame.assign ((size_t) worstFrame, 0.0f);
    fftA.assign ((size_t) worstFft * 2, 0.0f);
    fftB.assign ((size_t) worstFft * 2, 0.0f);
    prefixEnergy.assign ((size_t) worstFrame + 1, 0.0f);
    diff.assign ((size_t) worstMaxLag + 2, 0.0f);
    cmndf.assign ((size_t) worstMaxLag + 2, 0.0f);
    nsdf.assign ((size_t) worstMaxLag + 2, 0.0f);

    for (int order = 4; order < (int) ffts.size(); ++order)
        if ((1 << order) <= worstFft)
            ffts[(size_t) order] = std::make_unique<juce::dsp::FFT> (order);

    setRange (minHz, maxHz);
    reset();
}

void PitchDetector::reset() noexcept
{
    std::fill (decRing.begin(), decRing.end(), 0.0f);
    std::fill (fullRing.begin(), fullRing.end(), 0.0f);
    aaFilter1.reset();
    aaFilter2.reset();
    decWrite = fullWrite = decimationCounter = hopCounter = 0;
    medianCount = voicedRun = unvoicedRun = 0;
    voicedState = false;
    lastFrequency = 0.0f;
    result = {};
}

void PitchDetector::setRange (float newMinHz, float newMaxHz) noexcept
{
    minHz = juce::jmax (lowestDetectableHz, newMinHz);
    maxHz = juce::jmax (minHz * 2.0f, newMaxHz);

    maxLag = juce::jmin ((int) std::ceil (decimatedRate / minHz) + 2, (int) diff.size() - 2);
    minLag = juce::jmax (2, (int) std::floor (decimatedRate / maxHz));
    window = maxLag;

    // Hop: ~2 ms, but never less than an eighth of the window for very low ranges.
    hopDecimated = juce::jmax ((int) std::round (decimatedRate * 0.002), window / 8, 1);
    holdFrames = juce::jmax (2, (int) std::round (0.02 * decimatedRate / hopDecimated));

    const int frameLength = window + maxLag;
    fftOrder = 4;
    while ((1 << fftOrder) < frameLength + 1)
        ++fftOrder;
}

void PitchDetector::setTracking (float tracking) noexcept
{
    const float t = juce::jlimit (0.0f, 100.0f, tracking) / 100.0f;
    // Low tracking = permissive threshold (accepts noisier, breathier input).
    yinThreshold        = juce::jmap (t, 0.40f, 0.06f);
    mpmClarityThreshold = juce::jmap (t, 0.55f, 0.92f);
}

bool PitchDetector::pushSample (float x) noexcept
{
    fullRing[(size_t) fullWrite] = x;
    fullWrite = (fullWrite + 1) & fullMask;

    const float filtered = aaFilter2.process (aaFilter1.process (x));

    if (++decimationCounter < decimation)
        return false;

    decimationCounter = 0;
    decRing[(size_t) decWrite] = filtered;
    decWrite = (decWrite + 1) & decMask;

    if (++hopCounter < hopDecimated)
        return false;

    hopCounter = 0;
    analyse();
    return true;
}

//==============================================================================
void PitchDetector::analyse() noexcept
{
    const int frameLength = window + maxLag;
    const int fftSize = 1 << fftOrder;
    auto* fft = ffts[(size_t) fftOrder].get();

    // Copy the most recent frame (oldest first) and remove DC.
    float mean = 0.0f;
    for (int i = 0; i < frameLength; ++i)
    {
        const float v = decRing[(size_t) ((decWrite - frameLength + i) & decMask)];
        frame[(size_t) i] = v;
        mean += v;
    }
    mean /= (float) frameLength;

    prefixEnergy[0] = 0.0f;
    for (int i = 0; i < frameLength; ++i)
    {
        frame[(size_t) i] -= mean;
        prefixEnergy[(size_t) i + 1] = prefixEnergy[(size_t) i] + frame[(size_t) i] * frame[(size_t) i];
    }

    // RMS over the most recent `window` samples (what the listener hears "now").
    const float recentEnergy = prefixEnergy[(size_t) frameLength] - prefixEnergy[(size_t) maxLag];
    const float rms = std::sqrt (juce::jmax (0.0f, recentEnergy) / (float) window);
    result.rms = rms;

    // A failed frame inside a phrase holds the previous pitch for ~20 ms, so breaths,
    // rough consonants and noisy frames don't knock the tuner out mid-note. Silence
    // ends the note quickly.
    auto declareUnvoiced = [this] (bool silent = false)
    {
        unvoicedRun++;
        voicedRun = 0;
        if (unvoicedRun >= (silent ? 2 : holdFrames))
        {
            voicedState = false;
            medianCount = 0;
        }
        result.voiced = voicedState;
        if (! voicedState)
            result.confidence = 0.0f;
    };

    if (rms < 0.0015f || fft == nullptr)   // about -56 dBFS
    {
        declareUnvoiced (true);
        return;
    }

    // ---- Cross-correlation r(tau) = sum_{j<W} x[j] x[j+tau] via FFT ----------
    std::fill (fftA.begin(), fftA.begin() + fftSize * 2, 0.0f);
    std::fill (fftB.begin(), fftB.begin() + fftSize * 2, 0.0f);
    std::copy (frame.begin(), frame.begin() + window, fftA.begin());
    std::copy (frame.begin(), frame.begin() + frameLength, fftB.begin());

    fft->performRealOnlyForwardTransform (fftA.data());
    fft->performRealOnlyForwardTransform (fftB.data());

    for (int k = 0; k <= fftSize / 2; ++k)
    {
        const float ar = fftA[(size_t) (2 * k)], ai = fftA[(size_t) (2 * k + 1)];
        const float br = fftB[(size_t) (2 * k)], bi = fftB[(size_t) (2 * k + 1)];
        // conj(A) * B
        fftA[(size_t) (2 * k)]     = ar * br + ai * bi;
        fftA[(size_t) (2 * k + 1)] = ar * bi - ai * br;
    }
    fft->performRealOnlyInverseTransform (fftA.data());
    const float* r = fftA.data();

    // ---- YIN difference and MPM NSDF from the same correlation ------------------
    const float e1 = prefixEnergy[(size_t) window];
    float runningSum = 0.0f;
    diff[0] = 0.0f;
    cmndf[0] = 1.0f;
    nsdf[0] = 1.0f;

    for (int tau = 1; tau <= maxLag; ++tau)
    {
        const float e2 = prefixEnergy[(size_t) (tau + window)] - prefixEnergy[(size_t) tau];
        const float d  = juce::jmax (0.0f, e1 + e2 - 2.0f * r[tau]);
        diff[(size_t) tau] = d;
        runningSum += d;
        cmndf[(size_t) tau] = runningSum > 0.0f ? d * (float) tau / runningSum : 1.0f;
        const float m = e1 + e2;
        nsdf[(size_t) tau] = m > 0.0f ? 2.0f * r[tau] / m : 0.0f;
    }

    float tauEstimate = -1.0f;
    float confidence  = 0.0f;

    // ---- YIN: first dip below threshold, then descend to its local minimum --------
    for (int tau = minLag; tau < maxLag; ++tau)
    {
        if (cmndf[(size_t) tau] < yinThreshold)
        {
            while (tau + 1 < maxLag && cmndf[(size_t) tau + 1] < cmndf[(size_t) tau])
                ++tau;

            float shift = 0.0f;
            if (tau > 1 && tau < maxLag)
            {
                const float a = cmndf[(size_t) tau - 1], b = cmndf[(size_t) tau], c = cmndf[(size_t) tau + 1];
                const float denom = a - 2.0f * b + c;
                if (std::abs (denom) > 1.0e-9f)
                    shift = juce::jlimit (-0.5f, 0.5f, 0.5f * (a - c) / denom);
            }
            tauEstimate = (float) tau + shift;
            confidence  = 1.0f - juce::jlimit (0.0f, 1.0f, cmndf[(size_t) tau]);
            break;
        }
    }

    // ---- Continuity: inside a note, accept a weaker dip near the previous period ----
    if (tauEstimate < 0.0f && voicedState && lastFrequency > 0.0f)
    {
        const float prevTau = (float) decimatedRate / lastFrequency;
        const int lo = juce::jmax (minLag, (int) std::floor (prevTau * 0.9f));
        const int hi = juce::jmin (maxLag - 1, (int) std::ceil (prevTau * 1.1f));
        int best = -1;
        float bestVal = juce::jmin (0.6f, yinThreshold * 2.5f);
        for (int tau = lo; tau <= hi; ++tau)
            if (cmndf[(size_t) tau] < bestVal) { bestVal = cmndf[(size_t) tau]; best = tau; }

        if (best > 1 && best < maxLag)
        {
            const float a = cmndf[(size_t) best - 1], b = cmndf[(size_t) best], c = cmndf[(size_t) best + 1];
            const float denom = a - 2.0f * b + c;
            float shift = 0.0f;
            if (std::abs (denom) > 1.0e-9f)
                shift = juce::jlimit (-0.5f, 0.5f, 0.5f * (a - c) / denom);
            tauEstimate = (float) best + shift;
            confidence  = 1.0f - juce::jlimit (0.0f, 1.0f, bestVal);
        }
    }

    // ---- MPM fallback: first key maximum above k * global maximum -------------
    if (tauEstimate < 0.0f && useMpm)
    {
        int bestTau = -1;
        float globalMax = 0.0f;

        // First pass: global maximum of positive lobes after the first zero crossing.
        int tau = 1;
        while (tau < maxLag && nsdf[(size_t) tau] > 0.0f) ++tau;   // skip the zero-lag lobe
        for (int t = tau; t < maxLag; ++t)
            if (t >= minLag)
                globalMax = juce::jmax (globalMax, nsdf[(size_t) t]);

        const float keyThreshold = 0.9f * globalMax;

        while (tau < maxLag)
        {
            while (tau < maxLag && nsdf[(size_t) tau] <= 0.0f) ++tau;
            int lobeBest = -1;
            float lobeMax = 0.0f;
            while (tau < maxLag && nsdf[(size_t) tau] > 0.0f)
            {
                if (nsdf[(size_t) tau] > lobeMax) { lobeMax = nsdf[(size_t) tau]; lobeBest = tau; }
                ++tau;
            }
            if (lobeBest >= minLag && lobeMax >= keyThreshold)
            {
                bestTau = lobeBest;
                break;
            }
        }

        if (bestTau > 1 && bestTau < maxLag && nsdf[(size_t) bestTau] >= mpmClarityThreshold)
        {
            const float a = nsdf[(size_t) bestTau - 1], b = nsdf[(size_t) bestTau], c = nsdf[(size_t) bestTau + 1];
            const float denom = a - 2.0f * b + c;
            float shift = 0.0f;
            if (std::abs (denom) > 1.0e-9f)
                shift = juce::jlimit (-0.5f, 0.5f, 0.5f * (a - c) / denom);
            tauEstimate = (float) bestTau + shift;
            confidence  = nsdf[(size_t) bestTau];
        }
    }

    if (tauEstimate <= 0.0f)
    {
        declareUnvoiced();
        return;
    }

    // ---- Refine at full rate and convert ---------------------------------------
    const float period = refinePeriodAtFullRate (tauEstimate * (float) decimation);
    float frequency = (float) sampleRate / period;

    if (frequency < minHz * 0.97f || frequency > maxHz * 1.03f)
    {
        declareUnvoiced();
        return;
    }

    // ---- 3-frame median in the log domain (kills single-frame octave jumps) ----
    medianHistory[(size_t) (medianCount % 3)] = std::log2 (frequency);
    ++medianCount;
    if (medianCount >= 3)
    {
        auto h = medianHistory;
        std::sort (h.begin(), h.end());
        const float med = std::exp2 (h[1]);
        // Only override if this frame is an outlier (more than ~a fifth away).
        if (std::abs (std::log2 (frequency / med)) > 0.6f)
            frequency = med;
    }

    voicedRun++;
    unvoicedRun = 0;
    if (voicedRun >= 2)
        voicedState = true;

    lastFrequency     = frequency;
    result.voiced     = voicedState;
    result.frequency  = frequency;
    result.period     = (float) sampleRate / frequency;
    result.confidence = confidence;
}

//==============================================================================
float PitchDetector::refinePeriodAtFullRate (float rough) noexcept
{
    const int D = decimation;
    if (D <= 1)
        return rough;   // already at full resolution

    const int centre = (int) std::round (rough);
    const int lo = juce::jmax (2, centre - D);
    const int hi = centre + D;
    const int win = juce::jlimit (32, (int) refineScratch.size() / 3, centre);

    // Copy the newest (win + hi + 2) samples into a linear scratch buffer.
    const int needed = win + hi + 2;
    if (needed > (int) refineScratch.size())
        return rough;
    for (int i = 0; i < needed; ++i)
        refineScratch[(size_t) i] = fullRing[(size_t) ((fullWrite - needed + i) & fullMask)];

    // Coarse scan with step s, then fine scan with step 1 around the best coarse lag.
    auto diffAt = [&] (int lag)
    {
        const int total = win + lag;
        const float* x = refineScratch.data() + (needed - total);
        float sum = 0.0f;
        for (int j = 0; j < win; ++j)
        {
            const float d = x[total - 1 - j] - x[total - 1 - j - lag];
            sum += d * d;
        }
        return sum;
    };

    const int step = juce::jmax (1, D / 4);
    int best = centre;
    float bestVal = std::numeric_limits<float>::max();
    for (int lag = lo; lag <= hi; lag += step)
    {
        const float v = diffAt (lag);
        if (v < bestVal) { bestVal = v; best = lag; }
    }
    for (int lag = juce::jmax (2, best - step + 1); lag <= best + step - 1; ++lag)
    {
        const float v = diffAt (lag);
        if (v < bestVal) { bestVal = v; best = lag; }
    }

    const float a = diffAt (best - 1), b = bestVal, c = diffAt (best + 1);
    const float denom = a - 2.0f * b + c;
    float shift = 0.0f;
    if (denom > 1.0e-12f)
        shift = juce::jlimit (-0.5f, 0.5f, 0.5f * (a - c) / denom);

    return (float) best + shift;
}

} // namespace raygun
