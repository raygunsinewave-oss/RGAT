#include "PitchShifter.h"
#include <algorithm>

namespace raygun
{

int PitchShifter::computeLatency (double fs, float minHz) noexcept
{
    // One full period of the lowest note (+5 % slack for the mark search), the longest
    // crossfade, and a few samples of interpolation guard.
    const double maxPeriodSamples = fs / (double) juce::jmax (lowestDetectableHz, minHz);
    return (int) std::ceil (1.06 * maxPeriodSamples + 0.0005 * fs + guard + 2);
}

void PitchShifter::prepare (double fs, int channels)
{
    sampleRate  = fs;
    numChannels = juce::jlimit (1, maxChannels, channels);

    const float worstPeriod  = (float) (fs / lowestDetectableHz);
    const int   worstLatency = computeLatency (fs, lowestDetectableHz);
    const int   ringSize     = nextPowerOfTwo (worstLatency + (int) (6.0f * worstPeriod) + 4096);

    for (auto& r : inRing)  r.assign ((size_t) ringSize, 0.0f);
    for (auto& r : olaRing) r.assign ((size_t) ringSize, 0.0f);
    markerRing.assign ((size_t) ringSize, 0.0f);
    ringMask = ringSize - 1;

    maxCrossfade = (float) (0.0005 * fs);
    const int grainCapacity = (int) (5.0f * worstPeriod + 4.0f * maxCrossfade) + 64;
    for (auto& g : grain) g.assign ((size_t) grainCapacity, 0.0f);

    analysisMono.assign ((size_t) juce::jmax (64, (int) (0.02 * fs)), 0.0f);

    // Formant correction is only applied to un-resampled grains (<= one period + fades).
    formant.prepare (fs, (int) (1.8f * worstPeriod + 4.0f * maxCrossfade) + 32, (int) analysisMono.size());

    // Marker low-pass: emphasises the fundamental so there is one clear peak per period.
    markerFilter.setLowpass (fs, 1200.0, 0.70710678);
    lpGroupDelay = (int) std::lround (std::sqrt (2.0) / (juce::MathConstants<double>::twoPi * 1200.0) * fs);

    configure (computeLatency (fs, 120.0f), (float) (fs / 120.0));
}

void PitchShifter::configure (int latencySamples, float maxPeriodSamples) noexcept
{
    latency        = juce::jmax (8, latencySamples);
    maxPeriod      = juce::jlimit (8.0f, (float) (sampleRate / lowestDetectableHz), maxPeriodSamples);
    minPeriod      = juce::jmax (4.0f, (float) (sampleRate / 2000.0));
    unvoicedPeriod = (float) std::round (juce::jmin (0.8f * maxPeriod, (float) (0.005 * sampleRate)));
    reset();
}

void PitchShifter::reset() noexcept
{
    for (auto& r : inRing)  std::fill (r.begin(), r.end(), 0.0f);
    for (auto& r : olaRing) std::fill (r.begin(), r.end(), 0.0f);
    std::fill (markerRing.begin(), markerRing.end(), 0.0f);
    markerFilter.reset();
    formant.reset();

    inputCount = 0;
    markHead = markCount = 0;
    lastPeakPos = -1;
    synthStarted = false;
    firstGrainDone = false;
    nextSynthMark = boundaryStart = boundaryWidth = 0.0;
    samplesSinceFormantAnalysis = 1 << 30;
}

void PitchShifter::setControl (float periodSamples, float shiftSemitones) noexcept
{
    currentPeriod = periodSamples > 0.0f ? juce::jlimit (minPeriod, maxPeriod, periodSamples) : 0.0f;
    currentShift  = shiftSemitones;
}

void PitchShifter::setFormantMode (bool preserve, float scale) noexcept
{
    preserveFormants = preserve;
    formantScale = juce::jlimit (0.5f, 2.0f, scale);
}

//==============================================================================
void PitchShifter::processFrame (const float* in, float* out, float* dry) noexcept
{
    const int w = (int) (inputCount & ringMask);
    float mono = 0.0f;
    for (int ch = 0; ch < numChannels; ++ch)
    {
        inRing[(size_t) ch][(size_t) w] = in[ch];
        mono += in[ch];
    }
    mono /= (float) numChannels;
    markerRing[(size_t) w] = markerFilter.process (mono);
    ++inputCount;
    ++samplesSinceFormantAnalysis;

    updateMarks();

    const int64_t o = inputCount - 1 - latency;   // output index produced now
    if (o < 0)
    {
        for (int ch = 0; ch < numChannels; ++ch)
            out[ch] = dry[ch] = 0.0f;
        return;
    }

    if (! synthStarted)
    {
        synthStarted  = true;
        boundaryStart = (double) o;
        boundaryWidth = 0.0;
        nextSynthMark = (double) o + 1.0;
    }

    for (int safety = 0; boundaryStart <= (double) o && safety < 64; ++safety)
        scheduleGrain (o);

    const int r = (int) (o & ringMask);
    for (int ch = 0; ch < numChannels; ++ch)
    {
        auto& ola = olaRing[(size_t) ch];
        out[ch] = ola[(size_t) r];
        ola[(size_t) r] = 0.0f;
        dry[ch] = inRing[(size_t) ch][(size_t) r];
    }
}

//==============================================================================
void PitchShifter::pushMark (const Mark& m) noexcept
{
    if (markCount == markCapacity)
    {
        markHead = (markHead + 1) % markCapacity;
        --markCount;
    }
    marks[(size_t) ((markHead + markCount) % markCapacity)] = m;
    ++markCount;
}

void PitchShifter::updateMarks() noexcept
{
    const int64_t avail = inputCount - 1;

    // Start-up, or recovery after a gap: restart marking one period back.
    if (lastPeakPos < 0 || avail - lastPeakPos > (int64_t) (4.0f * maxPeriod))
    {
        lastPeakPos = avail - (int64_t) maxPeriod;
        pushMark ({ lastPeakPos - lpGroupDelay, unvoicedPeriod, false });
    }

    for (int iteration = 0; iteration < 64; ++iteration)
    {
        const bool voiced = currentPeriod > 0.0f;
        const float T = voiced ? currentPeriod : unvoicedPeriod;
        const double predicted = (double) lastPeakPos + (double) T;
        int64_t peak;

        if (voiced)
        {
            // Search +/- T/4 around the predicted epoch for the strongest positive peak,
            // with a mild bias towards the prediction for stability.
            const int half = juce::jmax (1, (int) (T * 0.25f));
            const int64_t centre = (int64_t) std::llround (predicted);
            if (centre + half > avail)
                break;

            const int64_t lo = juce::jmax (centre - half, lastPeakPos + (int64_t) (T * 0.5f));
            const int64_t hi = centre + half;
            peak = centre;
            float bestScore = -1.0e30f;
            for (int64_t k = lo; k <= hi; ++k)
            {
                const float v = markerRing[(size_t) (k & ringMask)];
                const float dist = (float) ((double) k - predicted) / (float) half;
                const float score = v > 0.0f ? v * (1.0f - 0.25f * dist * dist) : v;
                if (score > bestScore) { bestScore = score; peak = k; }
            }
        }
        else
        {
            peak = (int64_t) std::llround (predicted);
            if (peak > avail)
                break;
        }

        pushMark ({ peak - lpGroupDelay, T, voiced });
        lastPeakPos = peak;
    }

    // Drop marks that can no longer be selected.
    const int64_t oldest = avail - latency - (int64_t) (6.0f * maxPeriod);
    while (markCount > 1 && marks[(size_t) markHead].pos < oldest)
    {
        markHead = (markHead + 1) % markCapacity;
        --markCount;
    }
}

float PitchShifter::readInput (int ch, double position) const noexcept
{
    const double fl = std::floor (position);
    const auto i0 = (int64_t) fl;
    const float frac = (float) (position - fl);
    const auto& r = inRing[(size_t) ch];
    return hermite (frac,
                    r[(size_t) ((i0 - 1) & ringMask)],
                    r[(size_t) (i0 & ringMask)],
                    r[(size_t) ((i0 + 1) & ringMask)],
                    r[(size_t) ((i0 + 2) & ringMask)]);
}

void PitchShifter::scheduleGrain (int64_t o) noexcept
{
    const int64_t avail = inputCount - 1;
    double ts = nextSynthMark;

    // ---- Choose the analysis mark nearest the synthesis mark (grain must be complete) ----
    int bestIndex = -1;
    double bestDist = 1.0e300;
    for (int i = 0; i < markCount; ++i)
    {
        const auto& m = marks[(size_t) ((markHead + i) % markCapacity)];
        if ((double) m.pos + (double) m.period + guard > (double) avail)
            continue;
        const double d = std::abs ((double) m.pos - ts);
        if (d < bestDist)
        {
            bestDist = d;
            bestIndex = i;
        }
        else if ((double) m.pos > ts)
        {
            break;   // positions ascend, so distances only grow from here
        }
    }

    Mark mark;
    float Ta;
    if (bestIndex < 0)
    {
        mark.pos = juce::jmin ((int64_t) std::llround (ts), avail - (int64_t) unvoicedPeriod - guard);
        mark.period = unvoicedPeriod;
        mark.voiced = false;
        Ta = unvoicedPeriod;
    }
    else
    {
        mark = marks[(size_t) ((markHead + bestIndex) % markCapacity)];
        Ta = mark.period;
        if (bestIndex + 1 < markCount)
        {
            // Use the measured distance to the next epoch when it is known.
            const auto& next = marks[(size_t) ((markHead + bestIndex + 1) % markCapacity)];
            const float dist = (float) (next.pos - mark.pos);
            if (next.voiced == mark.voiced && dist > 0.6f * Ta && dist < 1.5f * Ta)
                Ta = dist;
        }
    }

    Ta = juce::jlimit (4.0f, maxPeriod, Ta);
    Ta = juce::jmax (4.0f, juce::jmin (Ta, (float) (avail - mark.pos - guard)));

    // The very first grain starts exactly on an epoch, so with no shift the output is a
    // sample-exact copy of the input delayed by the reported latency.
    if (! firstGrainDone)
    {
        firstGrainDone = true;
        if ((double) mark.pos >= (double) o)
            ts = (double) mark.pos;
    }

    const bool voiced = mark.voiced;
    const double ratio = voiced ? juce::jlimit (0.25, 4.0, std::exp2 ((double) currentShift / 12.0)) : 1.0;
    double Ts = (double) Ta / ratio;

    // With no shift, pull synthesis marks back onto analysis marks (after a period of
    // correction moved them apart) so the delay returns to exactly the reported latency.
    // The last sample of offset is removed in one step so positions become integers again.
    if (std::abs (ratio - 1.0) < 0.003)
    {
        const double offset = ts - (double) mark.pos;
        Ts -= std::abs (offset) <= 1.0 ? offset : juce::jlimit (-0.1 * Ta, 0.1 * Ta, 0.05 * offset);
    }

    const double warp = (voiced && ! preserveFormants) ? ratio : 1.0;   // grain resampling
    const double shortest = juce::jmin ((double) Ta, Ts);
    // Crossfade length: up to 35 % of a period. Notes above the input type's lowest note
    // leave look-ahead to spare (latency is sized for the lowest period), and that slack is
    // spent on longer, smoother splices without adding any latency.
    const double slack = (double) latency - 1.06 * (double) Ta - guard - 2.0;
    // (Downward shifts leave gaps between grains anyway; there the short fade measures cleaner.)
    const double X = Ts <= (double) Ta * 1.001
                         ? juce::jlimit (2.0, juce::jmax (2.0, juce::jmax ((double) maxCrossfade, slack)), 0.35 * shortest)
                         : juce::jlimit (2.0, juce::jmax (2.0, (double) maxCrossfade), 0.25 * shortest);
    const double delta = 0.5 * X + 0.05 * shortest;

    const double riseStart = boundaryStart;
    const double riseWidth = boundaryWidth;
    const double nominalFall = ts + Ts - delta - 0.5 * X;
    // The grain may not read past (epoch + Ta - delta + X/2) in the input (next epoch).
    const double contentFall = ts + ((double) Ta - delta + 0.5 * X) / warp - X;
    const double fallStart = juce::jmax (juce::jmin (nominalFall, contentFall), riseStart + riseWidth);
    const double grainEnd = fallStart + X;

    const int64_t first = juce::jmax ((int64_t) std::ceil (riseStart), o);
    const int64_t last  = (int64_t) std::floor (grainEnd);
    const int length = (int) juce::jlimit ((int64_t) 0, (int64_t) grain[0].size(), last - first + 1);

    if (length > 0)
    {
        float* grainPtrs[maxChannels] = { grain[0].data(), grain[1].data() };

        for (int j = 0; j < length; ++j)
        {
            const double pos = (double) mark.pos + ((double) (first + j) - ts) * warp;
            for (int ch = 0; ch < numChannels; ++ch)
                grainPtrs[ch][j] = readInput (ch, pos);
        }

        if (preserveFormants && voiced && std::abs (formantScale - 1.0f) > 1.0e-3f)
        {
            if (samplesSinceFormantAnalysis >= (int) (0.004 * sampleRate))
            {
                const int A = (int) analysisMono.size();
                for (int i = 0; i < A; ++i)
                {
                    const auto idx = (size_t) ((avail - A + 1 + i) & ringMask);
                    float s = 0.0f;
                    for (int ch = 0; ch < numChannels; ++ch)
                        s += inRing[(size_t) ch][idx];
                    analysisMono[(size_t) i] = s / (float) numChannels;
                }
                formant.analyse (analysisMono.data(), A);
                samplesSinceFormantAnalysis = 0;
            }
            formant.process (grainPtrs, numChannels, length, formantScale);
        }

        const double halfPi = juce::MathConstants<double>::halfPi;
        for (int j = 0; j < length; ++j)
        {
            const double n = (double) (first + j);
            double win = 1.0;
            if (riseWidth > 0.0 && n < riseStart + riseWidth)
            {
                const double s = std::sin (halfPi * juce::jlimit (0.0, 1.0, (n - riseStart) / riseWidth));
                win = s * s;
            }
            if (n >= fallStart)
            {
                const double c = std::cos (halfPi * juce::jlimit (0.0, 1.0, (n - fallStart) / X));
                win *= c * c;
            }

            const auto idx = (size_t) ((first + j) & ringMask);
            for (int ch = 0; ch < numChannels; ++ch)
                olaRing[(size_t) ch][idx] += grainPtrs[ch][j] * (float) win;
        }
    }

    boundaryStart = juce::jmax (nominalFall, riseStart + 1.0);
    boundaryWidth = X;
    nextSynthMark = ts + Ts;
}

} // namespace raygun
