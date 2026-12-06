#include "VocalEngine.h"

namespace raygun
{

int VocalEngine::computeLatencySamples (double fs, int inputType) noexcept
{
    return PitchShifter::computeLatency (fs, getInputTypeSpec (inputType).minHz);
}

void VocalEngine::prepare (double fs, int /*maxBlockSize*/, int channels)
{
    sampleRate  = fs;
    numChannels = juce::jlimit (1, PitchShifter::maxChannels, channels);

    detector.prepare (fs);
    shifter.prepare (fs, numChannels);
    vocoder.prepare (fs);

    // Carrier-pitch delay line long enough for the worst-case latency.
    const int worstLatency = PitchShifter::computeLatency (fs, lowestDetectableHz);
    carrierDelay.assign ((size_t) nextPowerOfTwo (worstLatency + 2), {});
    carrierMask = (int) carrierDelay.size() - 1;

    // Control-rate smoothers are advanced once per detector frame (~2 ms).
    const double controlRate = 500.0;
    for (auto* s : { &retuneSmoothed, &humanizeSmoothed, &flexSmoothed, &vibratoSmoothed,
                     &transposeSmoothed, &referenceSmoothed, &throatSmoothed, &trackingSmoothed })
        s->reset (controlRate, 0.05);

    bypassMix.reset (fs, 0.02);
    dryWetMix.reset (fs, 0.03);
    vocoderBlend.reset (fs, 0.03);
    switchGain.reset (fs, 0.008);

    fastCoeff = 1.0f - std::exp (-1.0f / (0.005f * (float) fs));
    slowCoeff = 1.0f - std::exp (-1.0f / (0.120f * (float) fs));
    vibratoGainCoeff = 1.0f - std::exp (-1.0f / (0.003f * (float) fs));

    activeInputType = -1;
    applyInputType (params.inputType);
    reset();
}

void VocalEngine::reset() noexcept
{
    detector.reset();
    corrector.reset();
    quantizer.resetHysteresis();
    shifter.reset();
    vocoder.reset();
    vibratoGen.reset();

    retuneSmoothed.setCurrentAndTargetValue (params.retuneMs);
    humanizeSmoothed.setCurrentAndTargetValue (params.humanize);
    flexSmoothed.setCurrentAndTargetValue (params.flexTune);
    vibratoSmoothed.setCurrentAndTargetValue (params.vibratoDb);
    transposeSmoothed.setCurrentAndTargetValue (params.transpose);
    referenceSmoothed.setCurrentAndTargetValue (params.referenceA4);
    throatSmoothed.setCurrentAndTargetValue (params.throat);
    trackingSmoothed.setCurrentAndTargetValue (params.tracking);
    bypassMix.setCurrentAndTargetValue (params.bypass ? 1.0f : 0.0f);
    dryWetMix.setCurrentAndTargetValue (params.mix / 100.0f);
    vocoderBlend.setCurrentAndTargetValue (params.vocoderOn ? params.vocoderMix / 100.0f : 0.0f);
    switchGain.setCurrentAndTargetValue (1.0f);
    inputTypeSwitchPending = false;
    fadeInCountdown = -1;

    for (auto& c : carrierDelay) c.fill (0.0f);
    carrierNow.fill (0.0f);
    carrierWrite = 0;
    lastCarrierHz = 0.0f;
    lastTargetForVibrato = -1;
    lastVoicedForVibrato = false;
    vibratoGain = vibratoGainTarget = 1.0f;

    held.fill (false);
    heldCount = 0;
    latchedNote = -1;
    fastEnv = slowEnv = 0.0f;
    onsetRefractory = 0;
    telemetry = {};
}

void VocalEngine::applyInputType (int type) noexcept
{
    type = juce::jlimit (0, numInputTypes - 1, type);
    if (type == activeInputType)
        return;

    activeInputType = type;
    const auto& spec = getInputTypeSpec (type);
    detector.setRange (spec.minHz, spec.maxHz);
    detector.reset();
    shifter.configure (computeLatencySamples (sampleRate, type), (float) (sampleRate / spec.minHz));
    corrector.reset();
}

void VocalEngine::setParameters (const Parameters& p) noexcept
{
    params = p;

    if (activeInputType < 0)
    {
        applyInputType (p.inputType);   // first call: nothing playing yet
    }
    else if (juce::jlimit (0, numInputTypes - 1, p.inputType) != activeInputType && ! inputTypeSwitchPending)
    {
        inputTypeSwitchPending = true;   // fade out first; processRange() performs the switch
        switchGain.setTargetValue (0.0f);
    }
    quantizer.setKeyAndScale (p.key, p.scale);
    quantizer.setRemovedMask (p.removedMask);
    quantizer.setBypassMask (p.bypassMask);
    detector.setUseMpmFallback (p.mpmFallback);

    retuneSmoothed.setTargetValue (p.retuneMs);
    humanizeSmoothed.setTargetValue (p.humanize);
    flexSmoothed.setTargetValue (p.flexTune);
    vibratoSmoothed.setTargetValue (p.vibratoDb);
    transposeSmoothed.setTargetValue (p.transpose);
    referenceSmoothed.setTargetValue (p.referenceA4);
    throatSmoothed.setTargetValue (p.throat);
    trackingSmoothed.setTargetValue (p.tracking);
    bypassMix.setTargetValue (p.bypass ? 1.0f : 0.0f);
    dryWetMix.setTargetValue (juce::jlimit (0.0f, 1.0f, p.mix / 100.0f));
    vocoderBlend.setTargetValue (p.vocoderOn ? juce::jlimit (0.0f, 1.0f, p.vocoderMix / 100.0f) : 0.0f);

    vocoder.setup (p.vocoderBands, p.vocoderFormant, p.vocoderResponseMs);
    vocoder.setCarrier ((Vocoder::Carrier) juce::jlimit (0, (int) Vocoder::Carrier::numCarriers - 1, p.vocoderCarrier));
    vocoder.setSibilance (p.vocoderSibilance / 100.0f);

    if (wasMomentary != p.momentaryMidi)
    {
        latchedNote = -1;   // switching modes releases any latched note
        wasMomentary = p.momentaryMidi;
    }

    if (p.learnScale && ! wasLearning)
        learnedMask = 0;    // a fresh LEARN SCALE pass starts empty
    wasLearning = p.learnScale;
}

//==============================================================================
void VocalEngine::handleMidiMessage (const juce::MidiMessage& m) noexcept
{
    if (m.isNoteOn())
    {
        const int n = m.getNoteNumber();
        if (! held[(size_t) n] && heldCount < 128)
        {
            held[(size_t) n] = true;
            heldOrder[(size_t) heldCount++] = n;
        }
        latchedNote = n;

        if (params.learnScale)
            learnedMask = (uint16_t) (learnedMask.load() | (1u << (n % 12)));
    }
    else if (m.isNoteOff())
    {
        const int n = m.getNoteNumber();
        if (held[(size_t) n])
        {
            held[(size_t) n] = false;
            int w = 0;
            for (int i = 0; i < heldCount; ++i)
                if (heldOrder[(size_t) i] != n)
                    heldOrder[(size_t) w++] = heldOrder[(size_t) i];
            heldCount = w;
        }
    }
    else if (m.isAllNotesOff() || m.isAllSoundOff())
    {
        held.fill (false);
        heldCount = 0;
        latchedNote = -1;
    }
}

int VocalEngine::currentMidiTarget() const noexcept
{
    if (! params.midiEnabled || params.learnScale)
        return -1;
    if (params.momentaryMidi)
        return heldCount > 0 ? heldOrder[(size_t) heldCount - 1] : -1;   // last-note priority
    return latchedNote;
}

std::array<uint32_t, 4> VocalEngine::getHeldNotesMask() const noexcept
{
    std::array<uint32_t, 4> mask {};
    for (int n = 0; n < 128; ++n)
        if (held[(size_t) n])
            mask[(size_t) (n >> 5)] |= (1u << (n & 31));
    return mask;
}

//==============================================================================
void VocalEngine::onAnalysisFrame() noexcept
{
    const auto& r = detector.getResult();
    const float dt = (float) detector.getHopSeconds();

    // ---- Create Vibrato (restarts on every new note) ---------------------------------------
    const bool newNote = (r.voiced && ! lastVoicedForVibrato) || telemetry.targetNote != lastTargetForVibrato;
    if (newNote)
        vibratoGen.noteStarted();
    lastVoicedForVibrato = r.voiced;
    lastTargetForVibrato = telemetry.targetNote;
    const auto vib = vibratoGen.process (params.vibrato, r.voiced, dt);
    vibratoGainTarget = vib.gain;

    // ---- Correction ----------------------------------------------------------------------------
    PitchCorrector::Params cp;
    cp.retuneMs       = retuneSmoothed.getNextValue();
    cp.humanize       = humanizeSmoothed.getNextValue();
    cp.flexCents      = flexSmoothed.getNextValue();
    cp.vibratoDb      = vibratoSmoothed.getNextValue();
    cp.transpose      = transposeSmoothed.getNextValue();
    cp.referenceA4    = referenceSmoothed.getNextValue();
    cp.classic        = params.classic;
    cp.ignoreVibrato  = params.ignoreVibrato;
    cp.midiNote       = currentMidiTarget();
    cp.midiAllOctaves = params.midiAllOctaves;
    cp.vibratoAddSemitones = vib.pitchSemitones;

    detector.setTracking (trackingSmoothed.getNextValue());

    const auto out = corrector.process (r.voiced, r.frequency, dt, cp, quantizer);

    shifter.setControl (r.voiced ? r.period : 0.0f, out.shiftSemitones);

    // THROAT: +100 = longer throat = formants ~6 semitones lower; -100 = ~6 st higher.
    const float throat = throatSmoothed.getNextValue();
    shifter.setFormantMode (params.formant, std::exp2 (-throat / 100.0f * 0.5f) * vib.formantRatio);

    // ---- Vocoder carrier: held MIDI chord, otherwise the tuned voice -----------------------------
    carrierNow.fill (0.0f);
    if (params.vocoderOn)
    {
        if (params.midiEnabled && heldCount > 0)
        {
            const int voices = juce::jmin (heldCount, Vocoder::maxVoices);
            for (int i = 0; i < voices; ++i)
                carrierNow[(size_t) i] = midiToHz ((float) heldOrder[(size_t) (heldCount - 1 - i)], cp.referenceA4);
        }
        else
        {
            if (out.voiced)
                lastCarrierHz = midiToHz (out.outputMidi, cp.referenceA4);
            carrierNow[0] = lastCarrierHz;   // hold the last pitch through consonants
        }
    }

    telemetry.voiced           = out.voiced;
    telemetry.detectedHz       = r.voiced ? r.frequency : 0.0f;
    telemetry.detectedMidi     = out.inputMidi;
    telemetry.confidence       = r.confidence;
    telemetry.targetNote       = out.targetNote;
    telemetry.deviationCents   = out.deviationCents;
    telemetry.correctionCents  = out.correctionCents;
    telemetry.outputMidi       = out.outputMidi;
    telemetry.midiTargetActive = cp.midiNote >= 0;
}

void VocalEngine::processRange (juce::AudioBuffer<float>& buffer, int start, int numSamples) noexcept
{
    const int chans = juce::jmin (buffer.getNumChannels(), numChannels);
    if (chans <= 0)
        return;
    float in[PitchShifter::maxChannels] {}, out[PitchShifter::maxChannels] {}, dry[PitchShifter::maxChannels] {};
    float* data[PitchShifter::maxChannels] {};
    for (int ch = 0; ch < chans; ++ch)
        data[ch] = buffer.getWritePointer (ch);

    for (int i = start; i < start + numSamples; ++i)
    {
        float mono = 0.0f;
        for (int ch = 0; ch < numChannels; ++ch)
        {
            in[ch] = data[juce::jmin (ch, chans - 1)][i];
            mono += in[ch];
        }
        mono /= (float) numChannels;

        // ---- Onset detection: fast/slow energy ratio with a refractory period ---------
        const float e = mono * mono;
        fastEnv += fastCoeff * (e - fastEnv);
        slowEnv += slowCoeff * (e - slowEnv);
        if (onsetRefractory > 0)
            --onsetRefractory;
        else if (fastEnv > 2.5f * slowEnv && fastEnv > 1.0e-5f)
        {
            ++onsetCount;
            onsetRefractory = (int) (0.08 * sampleRate);
        }

        if (detector.pushSample (mono))
            onAnalysisFrame();

        shifter.processFrame (in, out, dry);

        // ---- Create Vibrato amplitude (smoothed per sample) ----------------------------
        vibratoGain += vibratoGainCoeff * (vibratoGainTarget - vibratoGain);

        // ---- Vocoder (modulator = latency-aligned dry voice) ---------------------------
        carrierDelay[(size_t) carrierWrite] = carrierNow;
        const auto& carrier = carrierDelay[(size_t) ((carrierWrite - shifter.getLatencySamples()) & carrierMask)];
        carrierWrite = (carrierWrite + 1) & carrierMask;

        const float blend = vocoderBlend.getNextValue();
        float vocoded = 0.0f;
        if (blend > 0.0f || params.vocoderOn)
        {
            float dryMono = 0.0f;
            for (int ch = 0; ch < chans; ++ch)
                dryMono += dry[ch];
            dryMono /= (float) chans;
            vocoder.setVoices (carrier.data(), Vocoder::maxVoices);
            vocoded = vocoder.processSample (dryMono);
        }

        const float wetAmount = dryWetMix.getNextValue();
        const float mix = bypassMix.getNextValue();
        const float gain = switchGain.getNextValue();
        for (int ch = 0; ch < chans; ++ch)
        {
            float wet = out[ch] * vibratoGain;
            wet += blend * (vocoded - wet);
            const float processed = dry[ch] + wetAmount * (wet - dry[ch]);
            data[ch][i] = gain * (processed + mix * (dry[ch] - processed));
        }

        // ---- click-free INPUT TYPE switching -------------------------------------------
        if (inputTypeSwitchPending && ! switchGain.isSmoothing())
        {
            inputTypeSwitchPending = false;
            applyInputType (params.inputType);
            fadeInCountdown = shifter.getLatencySamples();
        }
        else if (fadeInCountdown >= 0 && --fadeInCountdown < 0)
        {
            switchGain.setTargetValue (1.0f);
        }
    }
}

void VocalEngine::process (juce::AudioBuffer<float>& buffer, const juce::MidiBuffer& midi) noexcept
{
    const int n = buffer.getNumSamples();
    int position = 0;

    // Split the block at MIDI events so targets change sample-accurately.
    for (const auto meta : midi)
    {
        const int eventPos = juce::jlimit (0, n, meta.samplePosition);
        if (eventPos > position)
        {
            processRange (buffer, position, eventPos - position);
            position = eventPos;
        }
        handleMidiMessage (meta.getMessage());
    }
    if (position < n)
        processRange (buffer, position, n - position);

    // Levels for the GUI
    float sumSq = 0.0f, peak = 0.0f;
    const int chans = juce::jmin (buffer.getNumChannels(), numChannels);
    for (int ch = 0; ch < chans; ++ch)
    {
        const float* d = buffer.getReadPointer (ch);
        for (int i = 0; i < n; ++i)
        {
            sumSq += d[i] * d[i];
            peak = juce::jmax (peak, std::abs (d[i]));
        }
    }
    blockRms  = chans > 0 && n > 0 ? std::sqrt (sumSq / (float) (n * chans)) : 0.0f;
    blockPeak = peak;
}

void VocalEngine::processBypassed (juce::AudioBuffer<float>& buffer) noexcept
{
    // Run the shifter's delay line only, so the host's latency compensation stays valid.
    const int chans = juce::jmin (buffer.getNumChannels(), numChannels);
    if (chans <= 0)
        return;
    float in[PitchShifter::maxChannels] {}, out[PitchShifter::maxChannels] {}, dry[PitchShifter::maxChannels] {};

    shifter.setControl (0.0f, 0.0f);
    for (int i = 0; i < buffer.getNumSamples(); ++i)
    {
        for (int ch = 0; ch < numChannels; ++ch)
            in[ch] = buffer.getSample (juce::jmin (ch, chans - 1), i);
        shifter.processFrame (in, out, dry);
        for (int ch = 0; ch < chans; ++ch)
            buffer.setSample (ch, i, dry[ch]);
    }
    blockRms = blockPeak = 0.0f;
    telemetry.voiced = false;
}

} // namespace raygun
