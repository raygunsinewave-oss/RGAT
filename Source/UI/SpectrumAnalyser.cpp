#include "SpectrumAnalyser.h"

SpectrumAnalyser::SpectrumAnalyser() = default;

void SpectrumAnalyser::update (AnalysisBridge& bridge, double sampleRate)
{
    // Drain everything available, keep the newest fftSize samples.
    int got;
    while ((got = bridge.pullAudio (incoming.data(), (int) incoming.size())) > 0)
    {
        if (got >= fftSize)
        {
            std::copy (incoming.begin() + (got - fftSize), incoming.begin() + got, history.begin());
        }
        else
        {
            std::move (history.begin() + got, history.end(), history.begin());
            std::copy (incoming.begin(), incoming.begin() + got, history.end() - got);
        }
    }

    std::fill (fftData.begin(), fftData.end(), 0.0f);
    std::copy (history.begin(), history.end(), fftData.begin());
    window.multiplyWithWindowingTable (fftData.data(), (size_t) fftSize);
    fft.performFrequencyOnlyForwardTransform (fftData.data(), true);

    const double nyquist = sampleRate * 0.5;
    const double lo = 60.0, hi = juce::jmin (16000.0, nyquist * 0.95);
    const double binHz = sampleRate / fftSize;

    for (int b = 0; b < VisualState::numBands; ++b)
    {
        const double f0 = lo * std::pow (hi / lo, (double) b / VisualState::numBands);
        const double f1 = lo * std::pow (hi / lo, (double) (b + 1) / VisualState::numBands);
        const int k0 = juce::jlimit (1, fftSize / 2 - 1, (int) std::floor (f0 / binHz));
        const int k1 = juce::jlimit (k0 + 1, fftSize / 2, (int) std::ceil (f1 / binHz));

        float mag = 0.0f;
        for (int k = k0; k < k1; ++k)
            mag = juce::jmax (mag, fftData[(size_t) k]);

        // Normalise: Hann gain ~ fftSize/4 for a full-scale sine.
        const float db = juce::Decibels::gainToDecibels (mag / (fftSize * 0.25f), -100.0f);
        const float target = juce::jlimit (0.0f, 1.0f, juce::jmap (db, -72.0f, -12.0f, 0.0f, 1.0f));

        auto& v = bands[(size_t) b];
        v += (target > v ? 0.6f : 0.12f) * (target - v);   // fast attack, slow release
    }
}
