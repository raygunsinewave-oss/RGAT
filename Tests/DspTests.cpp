/*
    Headless DSP tests for Raygun MK1 AutoTune.

    Builds a synthetic "voice" (band-limited harmonic source shaped by two formant
    resonances, optional vibrato), runs it through the real VocalEngine and checks:
      - detector accuracy across ranges and sample rates
      - transparency (no correction -> output == input delayed by the reported latency)
      - hard-tune correction lands on the scale note
      - transpose, MIDI target and Formant/Throat paths
      - reported latency per input type
      - real-time CPU factor

    Run:  ./RaygunDspTests      (exit code 0 = all passed)
*/

#include "DSP/VocalEngine.h"
#include <cstdio>
#include <vector>
#include <random>

using namespace raygun;

static int failures = 0;

static void check (bool ok, const char* what, double value, const char* unit)
{
    std::printf ("  [%s] %-58s %10.3f %s\n", ok ? "PASS" : "FAIL", what, value, unit);
    if (! ok) ++failures;
}

//==============================================================================
/** Harmonic source with formant weighting; f(t) may include vibrato. */
static std::vector<float> makeVoice (double fs, double seconds, double f0,
                                     double vibratoCents = 0.0, double vibratoHz = 5.5, double level = 0.3,
                                     double formantScale = 1.0)
{
    const int n = (int) (seconds * fs);
    std::vector<float> out ((size_t) n, 0.0f);
    std::mt19937 rng (1234);
    std::uniform_real_distribution<double> phaseDist (0.0, juce::MathConstants<double>::twoPi);

    const int maxHarm = 60;
    std::vector<double> phase ((size_t) maxHarm + 1);
    for (auto& p : phase) p = phaseDist (rng);

    auto formantGain = [formantScale] (double f)
    {
        f /= formantScale;
        auto res = [] (double ff, double fc, double bw) { const double x = (ff - fc) / bw; return 1.0 / (1.0 + x * x); };
        return 0.15 + res (f, 700.0, 130.0) + 0.6 * res (f, 1220.0, 150.0) + 0.25 * res (f, 2600.0, 250.0);
    };

    for (int i = 0; i < n; ++i)
    {
        const double t = i / fs;
        const double cents = vibratoCents * std::sin (juce::MathConstants<double>::twoPi * vibratoHz * t);
        const double f = f0 * std::exp2 (cents / 1200.0);
        double s = 0.0;
        for (int k = 1; k <= maxHarm; ++k)
        {
            const double fk = f * k;
            if (fk > fs * 0.45) break;
            phase[(size_t) k] += juce::MathConstants<double>::twoPi * fk / fs;
            s += std::sin (phase[(size_t) k]) * formantGain (fk) / std::sqrt ((double) k);
        }
        out[(size_t) i] = (float) s;
    }

    // Normalise and apply a 20 ms fade-in
    float peak = 0.0f;
    for (auto v : out) peak = std::max (peak, std::abs (v));
    for (int i = 0; i < n; ++i)
        out[(size_t) i] *= (float) (level / peak * std::min (1.0, i / (0.02 * fs)));
    return out;
}

/** Independent pitch measurement: normalised autocorrelation over a long window. */
static double measurePitch (const std::vector<float>& x, int start, int len, double fs, double minHz, double maxHz)
{
    const int minLag = (int) (fs / maxHz), maxLag = (int) (fs / minHz) + 1;
    double best = -1.0; int bestLag = minLag;
    std::vector<double> nac ((size_t) maxLag + 2, 0.0);
    for (int lag = minLag - 1; lag <= maxLag + 1; ++lag)
    {
        double num = 0, e1 = 0, e2 = 0;
        for (int i = start; i < start + len; ++i)
        {
            num += (double) x[(size_t) i] * x[(size_t) (i + lag)];
            e1  += (double) x[(size_t) i] * x[(size_t) i];
            e2  += (double) x[(size_t) (i + lag)] * x[(size_t) (i + lag)];
        }
        nac[(size_t) lag] = num / std::sqrt (e1 * e2 + 1e-20);
    }
    // First peak above 0.9 * global max (avoids picking sub-harmonics)
    double globalMax = 0;
    for (int lag = minLag; lag <= maxLag; ++lag) globalMax = std::max (globalMax, nac[(size_t) lag]);
    for (int lag = minLag; lag <= maxLag; ++lag)
        if (nac[(size_t) lag] >= 0.9 * globalMax && nac[(size_t) lag] >= nac[(size_t) lag - 1] && nac[(size_t) lag] >= nac[(size_t) lag + 1])
        { bestLag = lag; best = nac[(size_t) lag]; break; }

    const double a = nac[(size_t) bestLag - 1], b = nac[(size_t) bestLag], c = nac[(size_t) bestLag + 1];
    const double denom = a - 2 * b + c;
    const double shift = std::abs (denom) > 1e-12 ? 0.5 * (a - c) / denom : 0.0;
    juce::ignoreUnused (best);
    return fs / (bestLag + shift);
}

static double centsBetween (double f, double ref) { return 1200.0 * std::log2 (f / ref); }

/** Spectral centroid (Hz) of a segment, averaged over Hann-windowed 4096-point frames. */
static double spectralCentroid (const std::vector<float>& x, int start, int len, double fs)
{
    constexpr int order = 12, n = 1 << order;
    juce::dsp::FFT fft (order);
    std::vector<float> buf ((size_t) n * 2);
    double weighted = 0.0, total = 0.0;
    for (int frame = start; frame + n <= start + len; frame += n / 2)
    {
        std::fill (buf.begin(), buf.end(), 0.0f);
        for (int i = 0; i < n; ++i)
            buf[(size_t) i] = x[(size_t) (frame + i)] * (0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) n));
        fft.performFrequencyOnlyForwardTransform (buf.data(), true);
        for (int k = 1; k < n / 2; ++k)
        {
            const double f = k * fs / n;
            if (f > 8000.0) break;
            weighted += f * buf[(size_t) k];
            total += buf[(size_t) k];
        }
    }
    return weighted / (total + 1e-20);
}


//==============================================================================
//  Quality metrics: a realistic "singer" and frame-wise analysis of the result.
//==============================================================================
struct SungNote { double startSec, endSec, midi; };

/** Notes with legato slides, slow random drift, vibrato that fades in, breath noise. */
static std::vector<float> makeSinger (double fs, const std::vector<SungNote>& notes, double seconds,
                                      double vibratoCents, double noiseDb, unsigned seed = 99)
{
    const int n = (int) (seconds * fs);
    std::vector<float> out ((size_t) n, 0.0f);
    std::mt19937 rng (seed);
    std::normal_distribution<double> gauss (0.0, 1.0);
    std::uniform_real_distribution<double> uni (0.0, juce::MathConstants<double>::twoPi);
    std::vector<double> phase (64);
    for (auto& p : phase) p = uni (rng);

    auto formantGain = [] (double f)
    {
        auto res = [] (double ff, double fc, double bw) { const double x = (ff - fc) / bw; return 1.0 / (1.0 + x * x); };
        return 0.15 + res (f, 650.0, 120.0) + 0.6 * res (f, 1150.0, 140.0) + 0.25 * res (f, 2600.0, 250.0);
    };

    double drift = 0.0, noteTime = 0.0, lastMidi = notes.front().midi;
    for (int i = 0; i < n; ++i)
    {
        const double t = i / fs;
        const SungNote* cur = nullptr;
        for (auto& nt : notes) if (t >= nt.startSec && t < nt.endSec) cur = &nt;

        drift += gauss (rng) * 0.02;            // random walk in cents
        drift *= 0.9995;                        // bounded

        double env = 0.0, midi = lastMidi;
        if (cur != nullptr)
        {
            noteTime = t - cur->startSec;
            const double fromEnd = cur->endSec - t;
            env = std::min (1.0, noteTime / 0.025) * std::min (1.0, fromEnd / 0.03);
            // 70 ms slide from the previous note (legato) plus a little scoop
            const double slide = std::min (1.0, noteTime / 0.07);
            midi = lastMidi + (cur->midi - lastMidi) * (slide * slide * (3 - 2 * slide));
            if (slide >= 1.0) lastMidi = cur->midi;
            const double vibRamp = std::min (1.0, std::max (0.0, (noteTime - 0.25) / 0.3));
            midi += (vibratoCents * vibRamp * std::sin (juce::MathConstants<double>::twoPi * 5.6 * t) + drift) / 100.0;
        }

        const double f = 440.0 * std::exp2 ((midi - 69.0) / 12.0);
        double s = 0.0;
        for (int k = 1; k < 60; ++k)
        {
            const double fk = f * k;
            if (fk > fs * 0.45) break;
            phase[(size_t) k] += juce::MathConstants<double>::twoPi * fk / fs;
            s += std::sin (phase[(size_t) k]) * formantGain (fk) / std::sqrt ((double) k);
        }
        const double noise = gauss (rng) * std::pow (10.0, noiseDb / 20.0) * 1.5;
        out[(size_t) i] = (float) (0.12 * env * (s + noise));
    }
    return out;
}


/** Harmonic-to-noise ratio (dB): power within +/-25 cents of each harmonic of f0 versus
    everything else up to 8 kHz. Shifter artefacts (buzz, splices, roughness) lower it. */
static double harmonicToNoiseDb (const std::vector<float>& x, int start, double fs, double f0)
{
    constexpr int order = 14, n = 1 << order;
    juce::dsp::FFT fft (order);
    std::vector<float> buf ((size_t) n * 2, 0.0f);
    for (int i = 0; i < n; ++i)
        buf[(size_t) i] = x[(size_t) (start + i)] * (0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) n));
    fft.performFrequencyOnlyForwardTransform (buf.data(), true);
    double harm = 0.0, rest = 0.0;
    for (int k = 2; k < n / 2; ++k)
    {
        const double f = k * fs / n;
        if (f > 8000.0) break;
        const double h = f / f0;
        const double cents = 1200.0 * std::abs (std::log2 (h / std::max (1.0, std::round (h))));
        const double p = (double) buf[(size_t) k] * buf[(size_t) k];
        if (cents < 25.0 && h > 0.6) harm += p; else rest += p;
    }
    return 10.0 * std::log10 (harm / (rest + 1e-20));
}

struct QualityReport
{
    double rmsCents = 0, maxCents = 0, glitchPct = 0, clarityRatio = 0, landingMs = 0;
};

/** Frame-wise analysis of `out` against the intended target notes (latency compensated). */
static QualityReport analyseQuality (const std::vector<float>& in, const std::vector<float>& out, int latency,
                                     double fs, const std::vector<SungNote>& notes, const std::vector<int>& targets)
{
    QualityReport q;
    const int win = (int) (0.025 * fs), hop = (int) (0.005 * fs);
    double sumSq = 0, n = 0, glitches = 0, clarityOut = 0, clarityIn = 0, landSum = 0, landN = 0;

    auto clarityAt = [&] (const std::vector<float>& x, int start, double f0)
    {
        const int lag = (int) std::lround (fs / f0);
        double num = 0, e1 = 0, e2 = 0;
        for (int i = start; i < start + win; ++i)
        {
            num += (double) x[(size_t) i] * x[(size_t) (i + lag)];
            e1 += (double) x[(size_t) i] * x[(size_t) i];
            e2 += (double) x[(size_t) (i + lag)] * x[(size_t) (i + lag)];
        }
        return num / std::sqrt (e1 * e2 + 1e-20);
    };

    for (size_t k = 0; k < notes.size(); ++k)
    {
        const auto& nt = notes[k];
        const double target = 440.0 * std::exp2 ((targets[k] - 69.0) / 12.0);
        bool landed = false;
        for (double t = nt.startSec + 0.01; t + 0.04 < nt.endSec; t += hop / fs)
        {
            const int s = (int) (t * fs) + latency;
            if (s + win + 2000 >= (int) out.size()) break;
            const double f = measurePitch (out, s, win, fs, target * 0.7, target * 1.4);
            const double c = centsBetween (f, target);
            if (! landed)
            {
                if (std::abs (c) < 10.0) { landed = true; landSum += (t - nt.startSec) * 1000.0; ++landN; }
                continue;   // the landing period is measured, not scored
            }
            if (t < nt.startSec + 0.12) continue;
            sumSq += c * c; ++n;
            q.maxCents = std::max (q.maxCents, std::abs (c));
            if (std::abs (c) > 25.0) ++glitches;
            clarityOut += clarityAt (out, s, target);
            const double fin = 440.0 * std::exp2 ((nt.midi - 69.0) / 12.0);
            clarityIn += clarityAt (in, (int) (t * fs), fin);
        }
    }
    q.rmsCents = std::sqrt (sumSq / std::max (1.0, n));
    q.glitchPct = 100.0 * glitches / std::max (1.0, n);
    q.clarityRatio = clarityOut / std::max (1e-9, clarityIn);
    q.landingMs = landN > 0 ? landSum / landN : 999.0;
    return q;
}

struct RunResult
{
    std::vector<float> output;
    VocalEngine::Telemetry telemetry;
    int latency = 0;
    double voicedFraction = 0.0;
};

static RunResult runEngine (const std::vector<float>& input, double fs, VocalEngine::Parameters p,
                            int numChannels = 1, int block = 256, const juce::MidiBuffer* midiAtStart = nullptr)
{
    VocalEngine engine;
    engine.setParameters (p);
    engine.prepare (fs, block, numChannels);
    engine.setParameters (p);

    RunResult r;
    r.latency = engine.getLatencySamples();
    r.output.resize (input.size());

    juce::AudioBuffer<float> buf (numChannels, block);
    juce::MidiBuffer empty;
    for (size_t pos = 0; pos < input.size(); pos += (size_t) block)
    {
        const int n = (int) std::min ((size_t) block, input.size() - pos);
        buf.setSize (numChannels, n, false, false, true);
        for (int ch = 0; ch < numChannels; ++ch)
            for (int i = 0; i < n; ++i)
                buf.setSample (ch, i, input[pos + (size_t) i]);
        engine.setParameters (p);
        engine.process (buf, (pos == 0 && midiAtStart != nullptr) ? *midiAtStart : empty);
        for (int i = 0; i < n; ++i)
            r.output[pos + (size_t) i] = buf.getSample (0, i);
        r.voicedFraction += engine.getTelemetry().voiced ? (double) n / (double) input.size() : 0.0;
    }
    r.telemetry = engine.getTelemetry();
    return r;
}

static bool allFinite (const std::vector<float>& x)
{
    for (auto v : x) if (! std::isfinite (v)) return false;
    return true;
}

//==============================================================================
int main()
{
    std::printf ("Raygun MK1 AutoTune - DSP tests\n\n");

    // ---- 0. Correction quality on a realistic singer ------------------------------------------
    {
        std::printf ("\nCorrection quality (realistic singer: slides, drift, vibrato, breath noise)\n");
        const double fs = 48000.0;
        const std::vector<SungNote> notes = { { 0.10, 0.80, 57.35 }, { 0.80, 1.45, 59.7 }, { 1.45, 2.20, 61.8 },
                                              { 2.35, 3.05, 64.4 }, { 3.05, 3.80, 62.25 }, { 3.95, 4.80, 59.4 } };
        const std::vector<int> cMajorTargets = { 57, 60, 62, 64, 62, 59 };   // A3 C4 D4 E4 D4 B3 in C major
        struct Setting { const char* name; float retune, humanize; double vib, noise; };
        for (auto s : { Setting { "hard tune, clean", 0.0f, 0.0f, 25.0, -40.0 },
                        Setting { "hard tune, breathy (-18 dB noise)", 0.0f, 0.0f, 25.0, -18.0 },
                        Setting { "retune 20, humanize 20", 20.0f, 20.0f, 0.0, -30.0 } })
        {
            auto x = makeSinger (fs, notes, 5.0, s.vib, s.noise);
            VocalEngine::Parameters p;
            p.retuneMs = s.retune;
            p.humanize = s.humanize;
            p.scale = 1;   // C major
            auto r = runEngine (x, fs, p);
            const auto q = analyseQuality (x, r.output, r.latency, fs, notes, cMajorTargets);
            std::printf ("  %-36s rms %6.2f c | max %6.1f c | glitches %5.1f %% | clarity %5.3f | lands in %5.1f ms\n",
                         s.name, q.rmsCents, q.maxCents, q.glitchPct, q.clarityRatio, q.landingMs);
        }
        // Shifter cleanliness on a steady voice (vibrato-free so harmonics stay sharp)
        {
            const double f0 = 196.0;
            auto x = makeVoice (fs, 1.5, f0);
            const double hnrIn = harmonicToNoiseDb (x, (int) (0.6 * fs), fs, f0);
            std::printf ("  shifter HNR (input %.1f dB):", hnrIn);
            for (float shift : { 0.4f, 3.0f, 7.0f, -5.0f, -12.0f })
            {
                VocalEngine::Parameters p;
                p.bypassMask = 0xfff;          // no scale correction, transpose only
                p.transpose = shift;
                p.formant = true;
                auto r = runEngine (x, fs, p);
                std::printf ("  %+.1f st %5.1f dB |", shift, harmonicToNoiseDb (r.output, (int) (0.6 * fs), fs, f0 * std::exp2 (shift / 12.0)));
            }
            std::printf ("\n");
        }
    }

    // ---- 1. Latency per input type -------------------------------------------------
    std::printf ("Latency\n");
    for (double fs : { 44100.0, 48000.0 })
        for (int type = 0; type < numInputTypes; ++type)
        {
            const int L = VocalEngine::computeLatencySamples (fs, type);
            const double ms = 1000.0 * L / fs;
            char label[128];
            std::snprintf (label, sizeof (label), "%s @ %.1f kHz (%d samples)", getInputTypeSpec (type).name, fs / 1000.0, L);
            check (type > 1 || ms < 10.0, label, ms, "ms");
        }

    // ---- 2. Detector accuracy --------------------------------------------------------
    std::printf ("\nDetector accuracy (reported vs true)\n");
    struct Case { double fs, f0; int type; };
    for (auto c : { Case { 44100, 146.83, 1 }, Case { 48000, 220.0, 1 }, Case { 48000, 452.0, 1 },
                    Case { 48000, 987.77, 0 }, Case { 44100, 82.41, 2 }, Case { 96000, 330.0, 1 },
                    Case { 192000, 261.63, 1 }, Case { 48000, 41.2, 4 } })
    {
        auto x = makeVoice (c.fs, 1.0, c.f0);
        VocalEngine::Parameters p;
        p.inputType = c.type;
        p.bypassMask = 0xfff;   // detect only, no correction
        auto r = runEngine (x, c.fs, p);
        const double err = r.telemetry.voiced ? centsBetween (r.telemetry.detectedHz, c.f0) : 999.0;
        char label[128];
        std::snprintf (label, sizeof (label), "%.2f Hz @ %.0f Hz fs (%s)", c.f0, c.fs, getInputTypeSpec (c.type).name);
        check (std::abs (err) < 3.0, label, err, "cents");
    }

    // ---- 3. Transparency: no correction -> delayed copy of the input ----------------
    std::printf ("\nTransparency (all notes bypassed -> output = input delayed by latency)\n");
    for (double f0 : { 196.0, 311.1 })
    {
        const double fs = 48000.0;
        auto x = makeVoice (fs, 1.5, f0, 30.0);
        VocalEngine::Parameters p;
        p.bypassMask = 0xfff;
        auto r = runEngine (x, fs, p);
        double sig = 0, err = 0;
        for (size_t i = (size_t) (0.5 * fs); i < x.size(); ++i)
        {
            const double ref = x[i - (size_t) r.latency];
            sig += ref * ref;
            err += (r.output[i] - ref) * (r.output[i] - ref);
        }
        const double snr = 10.0 * std::log10 (sig / (err + 1e-20));
        char label[128];
        std::snprintf (label, sizeof (label), "%.1f Hz with 30-cent vibrato: reconstruction SNR", f0);
        check (snr > 30.0, label, snr, "dB");
    }
    {
        const double fs = 44100.0;
        std::vector<float> noise ((size_t) fs);
        std::mt19937 rng (7);
        std::normal_distribution<float> nd (0.0f, 0.1f);
        for (auto& v : noise) v = nd (rng);
        VocalEngine::Parameters p;
        p.bypassMask = 0xfff;
        auto r = runEngine (noise, fs, p);
        double sig = 0, err = 0;
        for (size_t i = (size_t) (0.3 * fs); i < noise.size(); ++i)
        {
            const double ref = noise[i - (size_t) r.latency];
            sig += ref * ref;
            err += (r.output[i] - ref) * (r.output[i] - ref);
        }
        std::printf ("  (noise frames detected as voiced: %.1f %%)\n", 100.0 * r.voicedFraction);
        check (10.0 * std::log10 (sig / (err + 1e-20)) > 30.0, "White noise (unvoiced path) reconstruction SNR",
               10.0 * std::log10 (sig / (err + 1e-20)), "dB");
    }

    // ---- 4. Hard-tune correction --------------------------------------------------------
    std::printf ("\nCorrection (output pitch vs target)\n");
    struct Corr { double fs, f0, expect; int key, scale; double vib; const char* name; };
    for (auto c : { Corr { 48000, 452.0, 440.0,   0, 0, 0.0,  "452 Hz -> A4 (chromatic, retune 0)" },
                    Corr { 44100, 285.0, 293.66,  0, 1, 0.0,  "285 Hz -> D4 (C major, retune 0)" },
                    Corr { 48000, 175.0, 174.61,  0, 1, 40.0, "175 Hz + 40c vibrato -> F3 (flattened)" },
                    Corr { 96000, 240.0, 246.94,  0, 1, 0.0,  "240 Hz -> B3 @ 96 kHz" } })
    {
        auto x = makeVoice (c.fs, 1.5, c.f0, c.vib);
        VocalEngine::Parameters p;
        p.retuneMs = 0.0f;
        p.key = c.key;
        p.scale = c.scale;
        auto r = runEngine (x, c.fs, p);
        const double measured = measurePitch (r.output, (int) (0.8 * c.fs), (int) (0.4 * c.fs), c.fs, 60, 1200);
        check (allFinite (r.output) && std::abs (centsBetween (measured, c.expect)) < 5.0, c.name, centsBetween (measured, c.expect), "cents");
    }

    // ---- 5. Transpose, MIDI, formant, throat ------------------------------------------
    std::printf ("\nTranspose / MIDI / Formant / Throat\n");
    {
        const double fs = 48000.0;
        auto x = makeVoice (fs, 1.5, 220.0);
        VocalEngine::Parameters p;
        p.retuneMs = 0.0f;
        p.transpose = 7.0f;
        auto r = runEngine (x, fs, p);
        const double m = measurePitch (r.output, (int) (0.8 * fs), (int) (0.4 * fs), fs, 60, 1200);
        check (std::abs (centsBetween (m, 329.63)) < 5.0, "220 Hz transposed +7 st -> E4", centsBetween (m, 329.63), "cents");

        p.transpose = -12.0f;
        p.formant = true;
        r = runEngine (x, fs, p);
        const double m2 = measurePitch (r.output, (int) (0.8 * fs), (int) (0.4 * fs), fs, 60, 1200);
        check (std::abs (centsBetween (m2, 110.0)) < 5.0, "220 Hz -12 st with FORMANT on -> A2", centsBetween (m2, 110.0), "cents");

        p.transpose = 0.0f;
        p.formant = true;
        p.throat = 80.0f;
        r = runEngine (x, fs, p);
        const double m3 = measurePitch (r.output, (int) (0.8 * fs), (int) (0.4 * fs), fs, 60, 1200);
        check (allFinite (r.output) && std::abs (centsBetween (m3, 220.0)) < 5.0, "THROAT +80 keeps pitch (A3)", centsBetween (m3, 220.0), "cents");

        // Formant direction checks (spectral centroid of the corrected output)
        {
            VocalEngine::Parameters q;
            q.retuneMs = 0.0f;
            q.formant = true;
            const auto seg0 = (int) (0.6 * fs), segLen = (int) (0.8 * fs);
            const double c0    = spectralCentroid (runEngine (x, fs, q).output, seg0, segLen, fs);
            q.throat = 80.0f;
            const double cLong = spectralCentroid (runEngine (x, fs, q).output, seg0, segLen, fs);
            q.throat = -80.0f;
            const double cShort = spectralCentroid (runEngine (x, fs, q).output, seg0, segLen, fs);
            // Reference: the same voice synthesised with its formants actually moved.
            auto ideal = [&] (double formantScale, double pitch)
            {
                VocalEngine::Parameters bypassAll;
                bypassAll.bypassMask = 0xfff;
                return spectralCentroid (runEngine (makeVoice (fs, 1.5, pitch, 0.0, 5.5, 0.3, formantScale), fs, bypassAll).output, seg0, segLen, fs);
            };
            const double i0 = ideal (1.0, 220.0);
            const double idealLong  = ideal (std::exp2 (-0.4), 220.0) / i0;
            const double idealShort = ideal (std::exp2 (0.4), 220.0) / i0;
            std::printf ("  (ideal centroid ratios: throat +80 -> %.3f, throat -80 -> %.3f)\n", idealLong, idealShort);
            check ((1.0 - cLong / c0) > 0.6 * (1.0 - idealLong), "THROAT +80 lowers formants (>= 60% of ideal shift)", cLong / c0, "x");
            check ((cShort / c0 - 1.0) > 0.6 * (idealShort - 1.0), "THROAT -80 raises formants (>= 60% of ideal shift)", cShort / c0, "x");

            q.throat = 0.0f;
            q.transpose = 7.0f;
            const double cOn  = spectralCentroid (runEngine (x, fs, q).output, seg0, segLen, fs);
            q.formant = false;
            const double cOff = spectralCentroid (runEngine (x, fs, q).output, seg0, segLen, fs);
            const double idealOff = ideal (std::exp2 (7.0 / 12.0), 329.63) / ideal (1.0, 329.63);
            std::printf ("  (ideal centroid ratio for formants following +7 st: %.3f)\n", idealOff);
            check ((cOff / cOn - 1.0) > 0.6 * (idealOff - 1.0), "+7 st: FORMANT off moves formants with pitch (>= 60% of ideal)", cOff / cOn, "x");
            check (std::abs (cOn / c0 - 1.0) < 0.12, "+7 st: FORMANT on keeps the envelope (centroid vs unshifted)", cOn / c0, "x");
        }

        juce::MidiBuffer midi;
        midi.addEvent (juce::MidiMessage::noteOn (1, 64, (juce::uint8) 100), 0);
        p = {};
        p.retuneMs = 0.0f;
        p.momentaryMidi = false;   // latch so the note persists
        r = runEngine (x, fs, p, 1, 256, &midi);
        const double m4 = measurePitch (r.output, (int) (0.8 * fs), (int) (0.4 * fs), fs, 60, 1200);
        check (std::abs (centsBetween (m4, 329.63)) < 5.0, "MIDI note E4 overrides the scale target", centsBetween (m4, 329.63), "cents");
    }

    // ---- 6. Stereo and robustness --------------------------------------------------------
    std::printf ("\nStereo / robustness / CPU\n");
    {
        const double fs = 48000.0;
        auto x = makeVoice (fs, 2.0, 300.0, 50.0);
        VocalEngine::Parameters p;
        p.retuneMs = 10.0f;
        p.humanize = 50.0f;
        p.flexTune = 20.0f;
        p.vibratoDb = 6.0f;
        p.formant = true;
        p.throat = -40.0f;

        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        auto r = runEngine (x, fs, p, 2, 128);
        const auto t1 = juce::Time::getMillisecondCounterHiRes();
        check (allFinite (r.output), "Stereo, all features on: output finite", 1.0, "");
        const double rtf = (t1 - t0) / (1000.0 * 2.0);
        check (rtf < 0.25, "CPU time / audio time (stereo, 48 kHz, all features)", rtf, "x");

        auto big = makeVoice (192000.0, 1.0, 110.0, 20.0);
        p.inputType = 2;
        auto r2 = runEngine (big, 192000.0, p, 2, 512);
        check (allFinite (r2.output), "192 kHz Low Male stereo: output finite", 1.0, "");

        std::vector<float> silence ((size_t) fs, 0.0f);
        auto r3 = runEngine (silence, fs, p);
        double e = 0; for (auto v : r3.output) e += v * v;
        check (e < 1.0e-20, "Silence in -> silence out", e, "");
    }

    // ---- 7. Click-free INPUT TYPE change mid-stream ------------------------------------
    {
        const double fs = 48000.0;
        auto x = makeVoice (fs, 1.5, 220.0);
        VocalEngine engine;
        VocalEngine::Parameters p;
        p.bypassMask = 0xfff;
        engine.setParameters (p);
        engine.prepare (fs, 256, 1);
        engine.setParameters (p);

        juce::AudioBuffer<float> buf (1, 256);
        juce::MidiBuffer midi;
        float maxStep = 0.0f, maxInputStep = 0.0f, previous = 0.0f;
        int latencyAfter = 0;
        for (size_t pos = 0; pos + 256 <= x.size(); pos += 256)
        {
            if (pos >= (size_t) (0.6 * fs))
                p.inputType = 3;   // Instrument: different range and latency
            for (int i = 0; i < 256; ++i)
                buf.setSample (0, i, x[pos + (size_t) i]);
            engine.setParameters (p);
            engine.process (buf, midi);
            for (int i = 0; i < 256; ++i)
            {
                const float s = buf.getSample (0, i);
                if (pos > (size_t) (0.1 * fs))
                {
                    maxStep = std::max (maxStep, std::abs (s - previous));
                    maxInputStep = std::max (maxInputStep, std::abs (x[pos + (size_t) i] - x[pos + (size_t) i - 1]));
                }
                previous = s;
            }
            latencyAfter = engine.getLatencySamples();
        }
        check (maxStep <= maxInputStep * 1.05f, "INPUT TYPE change mid-stream is click-free (max step / input max step)",
               maxStep / maxInputStep, "x");
        check (latencyAfter == VocalEngine::computeLatencySamples (fs, 3), "Latency follows the new INPUT TYPE (samples)", latencyAfter, "");
    }

    // ---- 8. Create Vibrato, vocoder, mix, learn scale ------------------------------------
    std::printf ("\nCreate Vibrato / Vocoder / Mix / MIDI tools\n");
    {
        const double fs = 48000.0;
        auto x = makeVoice (fs, 2.0, 220.0);

        // Create Vibrato: 50 cents at 6 Hz, measured from the output pitch track.
        VocalEngine::Parameters p;
        p.retuneMs = 0.0f;
        p.vibrato.shape = VibratoGenerator::Shape::sine;
        p.vibrato.rateHz = 6.0f;
        p.vibrato.pitchCents = 50.0f;
        p.vibrato.onsetDelayMs = 0.0f;
        p.vibrato.onsetRampMs = 50.0f;
        auto r = runEngine (x, fs, p);
        double lo = 1e9, hi = -1e9;
        int crossings = 0;
        double prevC = 0.0;
        const int win = (int) (0.02 * fs), hop = (int) (0.004 * fs);
        for (int s = (int) (0.8 * fs); s + win + 1000 < (int) (1.8 * fs); s += hop)
        {
            const double c = centsBetween (measurePitch (r.output, s, win, fs, 150, 330), 220.0);
            lo = std::min (lo, c); hi = std::max (hi, c);
            if ((c > 0) != (prevC > 0)) ++crossings;
            prevC = c;
        }
        const double rateHz = crossings / 2.0;   // over one second
        check (hi - lo > 70.0 && hi - lo < 115.0, "Create Vibrato 50 c: peak-to-peak depth (cents)", hi - lo, "c");
        check (std::abs (rateHz - 6.0) <= 1.0, "Create Vibrato 6 Hz: measured rate", rateHz, "Hz");

        // Vocoder: robot voice follows the tuned pitch (452 Hz sung -> A4 carrier)
        auto x2 = makeVoice (fs, 1.5, 452.0);
        VocalEngine::Parameters v;
        v.retuneMs = 0.0f;
        v.vocoderOn = true;
        v.vocoderMix = 100.0f;
        v.vocoderSibilance = 0.0f;
        auto rv = runEngine (x2, fs, v);
        const double mv = measurePitch (rv.output, (int) (0.8 * fs), (int) (0.4 * fs), fs, 200, 900);
        double e = 0; for (size_t i = (size_t) (0.8 * fs); i < (size_t) (1.2 * fs); ++i) e += rv.output[i] * rv.output[i];
        check (allFinite (rv.output) && std::abs (centsBetween (mv, 440.0)) < 10.0, "Vocoder carrier follows the tuned pitch (A4)", centsBetween (mv, 440.0), "cents");
        check (e > 1.0, "Vocoder output level is audible (energy)", e, "");

        // Vocoder with a MIDI chord (C major triad): spectrum has C, E and G
        juce::MidiBuffer chord;
        for (int note : { 60, 64, 67 })
            chord.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) 100), 0);
        v.momentaryMidi = true;
        auto rc = runEngine (x2, fs, v, 1, 256, &chord);
        auto bandEnergy = [&] (double f)
        {
            constexpr int order = 14, n = 1 << order;
            juce::dsp::FFT fft (order);
            std::vector<float> buf ((size_t) n * 2, 0.0f);
            for (int i = 0; i < n; ++i) buf[(size_t) i] = rc.output[(size_t) ((int) (0.6 * fs) + i)];
            fft.performFrequencyOnlyForwardTransform (buf.data(), true);
            const int k = (int) std::lround (f * n / fs);
            return (double) std::max ({ buf[(size_t) k - 1], buf[(size_t) k], buf[(size_t) k + 1] });
        };
        const double cE = bandEnergy (261.63), eE = bandEnergy (329.63), gE = bandEnergy (392.0), offE = bandEnergy (293.66);
        check (cE > 4 * offE && eE > 4 * offE && gE > 4 * offE, "Vocoder plays a held MIDI chord (C, E, G vs D level)",
               std::min ({ cE, eE, gE }) / std::max (offE, 1e-9), "x");

        // Mix 0 = dry (delayed) signal only
        VocalEngine::Parameters m;
        m.retuneMs = 0.0f;
        m.mix = 0.0f;
        auto rm = runEngine (x2, fs, m);
        double err = 0, sig = 0;
        for (size_t i = (size_t) (0.5 * fs); i < x2.size(); ++i)
        {
            const double ref = x2[i - (size_t) rm.latency];
            err += (rm.output[i] - ref) * (rm.output[i] - ref); sig += ref * ref;
        }
        check (10 * std::log10 (sig / (err + 1e-20)) > 60.0, "MIX 0 % returns the dry voice (SNR)", 10 * std::log10 (sig / (err + 1e-20)), "dB");

        // Learn scale: notes played on MIDI are collected
        VocalEngine engine;
        VocalEngine::Parameters l;
        l.learnScale = true;
        engine.setParameters (l);
        engine.prepare (fs, 256, 1);
        engine.setParameters (l);
        juce::AudioBuffer<float> buf (1, 256);
        buf.clear();
        juce::MidiBuffer notes;
        for (int note : { 62, 66, 69 })   // D, F#, A
            notes.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) 100), 5);
        engine.process (buf, notes);
        check (engine.getLearnedMask() == ((1u << 2) | (1u << 6) | (1u << 9)), "LEARN SCALE collects played pitch classes (D F# A)",
               engine.getLearnedMask(), "");
    }

    // ---- 9. Random automation never blows up the level ------------------------------------
    {
        const double fs = 48000.0;
        auto x = makeVoice (fs, 6.0, 210.0, 30.0);
        std::mt19937 rng (5);
        std::uniform_real_distribution<float> u (0.0f, 1.0f);
        VocalEngine engine;
        VocalEngine::Parameters p;
        engine.setParameters (p);
        engine.prepare (fs, 256, 2);
        juce::AudioBuffer<float> buf (2, 256);
        juce::MidiBuffer none;
        float worst = 0.0f;
        std::string worstSetting;
        for (size_t pos = 0; pos + 256 <= x.size(); pos += 256)
        {
            if ((pos / 256) % 40 == 0)
            {
                p = {};
                p.retuneMs = u (rng) * 400.0f;  p.humanize = u (rng) * 100.0f;  p.flexTune = u (rng) * 100.0f;
                p.vibratoDb = u (rng) * 24.0f - 12.0f;  p.transpose = std::round (u (rng) * 48.0f - 24.0f);
                p.throat = u (rng) * 200.0f - 100.0f;  p.formant = u (rng) > 0.5f;  p.classic = u (rng) > 0.5f;
                p.mix = u (rng) * 100.0f;
                p.vibrato.shape = (VibratoGenerator::Shape) (int) (u (rng) * 4.99f);
                p.vibrato.pitchCents = u (rng) * 100.0f;  p.vibrato.amplitudePct = u (rng) * 100.0f;
                p.vibrato.formantPct = u (rng) * 100.0f;  p.vibrato.rateHz = 0.1f + u (rng) * 9.9f;
                p.vocoderOn = u (rng) > 0.5f;  p.vocoderMix = u (rng) * 100.0f;
                p.vocoderCarrier = (int) (u (rng) * 4.99f);  p.vocoderBands = 8 + (int) (u (rng) * 24.0f);
                p.vocoderResponseMs = 2.0f + u (rng) * 98.0f;  p.vocoderSibilance = u (rng) * 100.0f;
                p.vocoderFormant = u (rng) * 24.0f - 12.0f;
            }
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < 256; ++i)
                    buf.setSample (ch, i, x[pos + (size_t) i]);
            engine.setParameters (p);
            engine.process (buf, none);
            const float peak = buf.getMagnitude (0, 256);
            if (peak > worst)
            {
                worst = peak;
                char d[256];
                std::snprintf (d, sizeof (d), "voc %d (mix %.0f, carrier %d, bands %d) transpose %.0f formant %d throat %.0f vibAmp %.0f",
                               (int) p.vocoderOn, p.vocoderMix, p.vocoderCarrier, p.vocoderBands, p.transpose, (int) p.formant, p.throat, p.vibrato.amplitudePct);
                worstSetting = d;
            }
        }
        std::printf ("  (loudest block: %s)\n", worstSetting.c_str());
        check (worst < 0.3f * 2.5f, "Random automation of every parameter: peak stays < +8 dB over input", 20.0 * std::log10 (worst / 0.3), "dB");
    }

    std::printf ("\n%s (%d failure%s)\n", failures == 0 ? "ALL TESTS PASSED" : "TESTS FAILED", failures, failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}
