#include "FormantProcessor.h"
#include <algorithm>

namespace raygun
{

void FormantProcessor::prepare (double fs, int maxGrainLength, int maxAnalysisLength)
{
    sampleRate = fs;
    lpcOrder = juce::jlimit (12, 40, 2 + (int) (fs / 2000.0));

    analysisScratch.assign ((size_t) juce::jmax (64, maxAnalysisLength), 0.0f);
    autocorr.assign ((size_t) lpcOrder + 1, 0.0f);
    lpc.assign ((size_t) lpcOrder + 1, 0.0f);
    levinsonTmp.assign ((size_t) lpcOrder + 1, 0.0f);

    const int maxN = nextPowerOfTwo (juce::jmax (64, 2 * maxGrainLength));
    maxFftOrder = 6;
    while ((1 << maxFftOrder) < maxN)
        ++maxFftOrder;
    maxFftOrder = juce::jmin (maxFftOrder, (int) ffts.size() - 1);

    for (int order = 6; order <= maxFftOrder; ++order)
        ffts[(size_t) order] = std::make_unique<juce::dsp::FFT> (order);

    const size_t n = (size_t) (1 << maxFftOrder);
    fftBuffer.assign (n * 2, 0.0f);
    envelope.assign (n / 2 + 1, 0.0f);
    correction.assign (n / 2 + 1, 0.0f);
    for (auto& s : channelSpectra)
        s.assign (n * 2, 0.0f);

    hasEnvelope = false;
}

void FormantProcessor::analyse (const float* mono, int length) noexcept
{
    length = juce::jmin (length, (int) analysisScratch.size());
    if (length <= lpcOrder * 2)
        return;

    // Hann-windowed copy
    const float twoPi = juce::MathConstants<float>::twoPi;
    for (int i = 0; i < length; ++i)
    {
        const float w = 0.5f - 0.5f * std::cos (twoPi * (float) i / (float) (length - 1));
        analysisScratch[(size_t) i] = mono[i] * w;
    }

    // Autocorrelation with a Gaussian lag window (smooths the envelope peaks).
    const float* x = analysisScratch.data();
    for (int k = 0; k <= lpcOrder; ++k)
    {
        double sum = 0.0;
        for (int i = k; i < length; ++i)
            sum += (double) x[i] * (double) x[i - k];
        const double lagWindow = std::exp (-0.5 * std::pow (juce::MathConstants<double>::twoPi * 60.0 * k / sampleRate, 2.0));
        autocorr[(size_t) k] = (float) (sum * lagWindow);
    }

    if (autocorr[0] < 1.0e-9f)
        return;   // silence: keep the previous envelope

    autocorr[0] *= 1.0001f;   // white-noise correction (numerical safety)

    // Levinson-Durbin recursion
    std::fill (lpc.begin(), lpc.end(), 0.0f);
    lpc[0] = 1.0f;
    float error = autocorr[0];

    for (int i = 1; i <= lpcOrder; ++i)
    {
        float acc = autocorr[(size_t) i];
        for (int j = 1; j < i; ++j)
            acc += lpc[(size_t) j] * autocorr[(size_t) (i - j)];

        const float k = -acc / error;
        std::copy (lpc.begin(), lpc.begin() + i, levinsonTmp.begin());
        for (int j = 1; j < i; ++j)
            lpc[(size_t) j] = levinsonTmp[(size_t) j] + k * levinsonTmp[(size_t) (i - j)];
        lpc[(size_t) i] = k;

        error *= (1.0f - k * k);
        if (error <= 1.0e-12f)
            break;
    }

    hasEnvelope = true;
}

void FormantProcessor::process (float* const* channels, int numChannels, int length, float scale) noexcept
{
    if (! hasEnvelope || length < 8 || std::abs (scale - 1.0f) < 1.0e-3f)
        return;

    numChannels = juce::jmin (numChannels, (int) channelSpectra.size());

    int order = 6;
    while ((1 << order) < 2 * length && order < maxFftOrder)
        ++order;
    const int N = 1 << order;
    if (N < length)
        return;   // grain longer than prepared for (cannot happen with correct prepare())

    auto* fft = ffts[(size_t) order].get();
    const int bins = N / 2 + 1;

    // ---- |A(f)| from the LPC polynomial -> envelope E = 1/|A| ------------------------
    std::fill (fftBuffer.begin(), fftBuffer.begin() + 2 * N, 0.0f);
    std::copy (lpc.begin(), lpc.end(), fftBuffer.begin());
    fft->performRealOnlyForwardTransform (fftBuffer.data(), true);

    for (int k = 0; k < bins; ++k)
    {
        const float re = fftBuffer[(size_t) (2 * k)], im = fftBuffer[(size_t) (2 * k + 1)];
        envelope[(size_t) k] = 1.0f / juce::jmax (1.0e-4f, std::sqrt (re * re + im * im));
    }

    // ---- Correction curve H(k) = E(k / s) / E(k) ------------------------------------
    for (int k = 0; k < bins; ++k)
    {
        const float src = (float) k / scale;
        float warped;
        if (src >= (float) (bins - 1))
        {
            warped = envelope[(size_t) (bins - 1)];
        }
        else
        {
            const int i0 = (int) src;
            const float frac = src - (float) i0;
            warped = envelope[(size_t) i0] + frac * (envelope[(size_t) i0 + 1] - envelope[(size_t) i0]);
        }
        correction[(size_t) k] = juce::jlimit (0.06f, 16.0f, warped / envelope[(size_t) k]);
    }

    // ---- Forward transform each channel, measure energy for normalisation -------------
    double energyBefore = 0.0, energyAfter = 0.0;
    for (int ch = 0; ch < numChannels; ++ch)
    {
        auto& spec = channelSpectra[(size_t) ch];
        std::fill (spec.begin(), spec.begin() + 2 * N, 0.0f);
        std::copy (channels[ch], channels[ch] + length, spec.begin());
        fft->performRealOnlyForwardTransform (spec.data(), true);

        for (int k = 0; k < bins; ++k)
        {
            const float re = spec[(size_t) (2 * k)], im = spec[(size_t) (2 * k + 1)];
            const double p = (double) re * re + (double) im * im;
            energyBefore += p;
            energyAfter  += p * correction[(size_t) k] * correction[(size_t) k];
        }
    }

    const float gain = energyAfter > 1.0e-20 ? juce::jlimit (0.25f, 4.0f, (float) std::sqrt (energyBefore / energyAfter)) : 1.0f;

    // ---- Apply and transform back --------------------------------------------------------
    for (int ch = 0; ch < numChannels; ++ch)
    {
        auto& spec = channelSpectra[(size_t) ch];
        for (int k = 0; k < bins; ++k)
        {
            const float h = correction[(size_t) k] * gain;
            spec[(size_t) (2 * k)]     *= h;
            spec[(size_t) (2 * k + 1)] *= h;
        }
        fft->performRealOnlyInverseTransform (spec.data());
        std::copy (spec.begin(), spec.begin() + length, channels[ch]);
    }
}

} // namespace raygun
