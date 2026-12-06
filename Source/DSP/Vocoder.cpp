#include "Vocoder.h"

namespace raygun
{

namespace
{
    /** PolyBLEP residual for band-limited discontinuities. */
    inline float polyBlep (float t, float dt) noexcept
    {
        if (t < dt)        { t /= dt;               return t + t - t * t - 1.0f; }
        if (t > 1.0f - dt) { t = (t - 1.0f) / dt;   return t * t + t + t + 1.0f; }
        return 0.0f;
    }

    inline float blepSaw (float phase, float dt) noexcept
    {
        return 2.0f * phase - 1.0f - polyBlep (phase, dt);
    }

    inline float blepPulse (float phase, float dt, float width) noexcept
    {
        float v = phase < width ? 1.0f : -1.0f;
        v += polyBlep (phase, dt);
        float shifted = phase - width;
        if (shifted < 0.0f) shifted += 1.0f;
        v -= polyBlep (shifted, dt);
        return v;
    }
}

void Vocoder::prepare (double fs)
{
    sampleRate = fs;
    glideCoeff = 1.0f - std::exp (-1.0f / (0.008f * (float) fs));
    rmsCoeff   = 1.0f - std::exp (-1.0f / (0.3f * (float) fs));
    peakRelease = std::exp (-1.0f / (0.2f * (float) fs));
    sibilanceFilter.setHighpass (fs, juce::jmin (5000.0, fs * 0.4), 0.7071);
    mouth1.setLowpass (fs, juce::jmin (4200.0, fs * 0.4), 0.9);
    mouth2.setLowpass (fs, juce::jmin (6500.0, fs * 0.45), 0.6);
    designBands();
    reset();
}

void Vocoder::reset() noexcept
{
    for (auto& b : bank)
    {
        b.mod1.reset(); b.mod2.reset(); b.car1.reset(); b.car2.reset();
        b.env = 0.0f;
    }
    for (auto& v : voices)
        v.freq = v.target = 0.0f;
    sibilanceFilter.reset();
    mouth1.reset();
    mouth2.reset();
    modRms = outRms = modPeak = 0.0f;
    makeup = 1.0f;
}

void Vocoder::setup (int numBands, float formantShiftSemitones, float responseMs) noexcept
{
    numBands = juce::jlimit (4, maxBands, numBands);
    responseMs = juce::jlimit (1.0f, 200.0f, responseMs);

    if (numBands != bands || std::abs (formantShiftSemitones - formantShift) > 0.01f)
    {
        bands = numBands;
        formantShift = formantShiftSemitones;
        designBands();
    }

    if (std::abs (responseMs - response) > 0.01f || attackCoeff == 0.0f)
    {
        response = responseMs;
        attackCoeff  = 1.0f - std::exp (-1.0f / (0.001f * response * (float) sampleRate));
        releaseCoeff = 1.0f - std::exp (-1.0f / (0.003f * response * (float) sampleRate));
    }
}

void Vocoder::designBands() noexcept
{
    const double lo = 100.0, hi = juce::jmin (9000.0, sampleRate * 0.42);
    const double octaves = std::log2 (hi / lo);
    const double octPerBand = octaves / bands;
    // Q for neighbouring bands crossing at about -3 dB
    const double q = 1.0 / (std::exp2 (octPerBand * 0.5) - std::exp2 (-octPerBand * 0.5));
    const double shift = std::exp2 (formantShift / 12.0);

    for (int i = 0; i < bands; ++i)
    {
        const double centre = lo * std::exp2 (octPerBand * (i + 0.5));
        auto& b = bank[(size_t) i];
        b.mod1.setBandpass (sampleRate, centre, q);
        b.mod2.setBandpass (sampleRate, centre, q);
        const double carrierCentre = juce::jlimit (40.0, sampleRate * 0.45, centre * shift);
        b.car1.setBandpass (sampleRate, carrierCentre, q);
        b.car2.setBandpass (sampleRate, carrierCentre, q);
    }
}

void Vocoder::setVoices (const float* frequencies, int numVoices) noexcept
{
    activeVoices = juce::jlimit (0, maxVoices, numVoices);
    for (int i = 0; i < maxVoices; ++i)
    {
        auto& v = voices[(size_t) i];
        const float f = i < activeVoices ? frequencies[i] : 0.0f;
        if (f > 0.0f)
        {
            if (v.freq <= 0.0f)
                v.freq = f;          // a new voice starts on pitch
            v.target = f;
        }
        else
        {
            v.target = 0.0f;
        }
    }
}

float Vocoder::renderCarrier() noexcept
{
    float sum = 0.0f;
    int sounding = 0;
    const float nyquistGuard = (float) sampleRate * 0.45f;

    for (auto& v : voices)
    {
        if (v.target <= 0.0f)
        {
            v.freq = 0.0f;
            continue;
        }
        v.freq += glideCoeff * (v.target - v.freq);
        const float f = juce::jlimit (20.0f, nyquistGuard, v.freq);
        const float dt = f / (float) sampleRate;
        ++sounding;

        auto advance = [] (float& ph, float inc) { ph += inc; if (ph >= 1.0f) ph -= 1.0f; };

        switch (carrier)
        {
            case Carrier::square:
                sum += blepPulse (v.phase[0], dt, 0.5f);
                advance (v.phase[0], dt);
                break;
            case Carrier::pulse:
                sum += blepPulse (v.phase[0], dt, 0.2f) * 1.2f;
                advance (v.phase[0], dt);
                break;
            case Carrier::talkBox:
                sum += 0.65f * blepSaw (v.phase[0], dt) + 0.5f * blepPulse (v.phase[1], dt, 0.25f);
                advance (v.phase[0], dt);
                advance (v.phase[1], dt);
                break;
            case Carrier::superSaw:
            {
                const float detune[3] = { 1.0f, 1.0069f, 0.9931f };   // +/- 12 cents
                for (int k = 0; k < 3; ++k)
                {
                    const float d = dt * detune[k];
                    sum += blepSaw (v.phase[(size_t) k], d) * 0.6f;
                    advance (v.phase[(size_t) k], d);
                }
                break;
            }
            case Carrier::saw:
            case Carrier::numCarriers:
            default:
                sum += blepSaw (v.phase[0], dt);
                advance (v.phase[0], dt);
                break;
        }
    }

    // A breath of noise keeps the bands alive between harmonics.
    noiseState = noiseState * 1664525u + 1013904223u;
    const float noise = ((float) (noiseState >> 9) / 4194304.0f - 1.0f) * 0.03f;

    float out = (sounding > 0 ? sum / std::sqrt ((float) sounding) : 0.0f) + noise;
    if (carrier == Carrier::talkBox)
        out = mouth2.process (mouth1.process (out)) * 1.4f;   // softer, "plastic tube" top end
    return out;
}

float Vocoder::processSample (float modulator) noexcept
{
    const float c = renderCarrier();
    float out = 0.0f;

    for (int i = 0; i < bands; ++i)
    {
        auto& b = bank[(size_t) i];
        const float m = b.mod2.process (b.mod1.process (modulator));
        const float level = std::abs (m);
        b.env += (level > b.env ? attackCoeff : releaseCoeff) * (level - b.env);
        out += b.car2.process (b.car1.process (c)) * b.env;
    }

    // Consonants: the voice's own high end passes through.
    out += sibilanceFilter.process (modulator) * sibilance * 0.8f;

    // Automatic make-up gain: match the vocoder's level to the voice (300 ms average).
    modRms += rmsCoeff * (modulator * modulator - modRms);
    outRms += rmsCoeff * (out * out - outRms);
    if (modRms > 1.0e-7f && outRms > 1.0e-12f)
    {
        const float target = juce::jlimit (0.1f, 60.0f, std::sqrt (modRms / outRms));
        makeup += 0.0005f * (target - makeup);
    }
    // Safety: never louder than ~2x the voice's own recent peak (soft clip), so a jump in
    // make-up gain or a sparse modulator can't produce a level spike.
    const float level = std::abs (modulator);
    modPeak = level > modPeak ? level : modPeak * peakRelease;
    const float limit = 2.0f * modPeak + 1.0e-4f;
    const float y = out * makeup;
    return y / std::sqrt (1.0f + (y / limit) * (y / limit));
}

} // namespace raygun
