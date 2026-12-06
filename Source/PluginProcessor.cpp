#include "PluginProcessor.h"
#include "PluginEditor.h"

RaygunAudioProcessor::RaygunAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "RaygunState", createParameterLayout())
{
    auto raw = [this] (const juce::String& id)
    {
        auto* p = apvts.getRawParameterValue (id);
        jassert (p != nullptr);
        return p;
    };

    retune       = raw (ParamIDs::retuneSpeed);
    humanize     = raw (ParamIDs::humanize);
    flex         = raw (ParamIDs::flexTune);
    vibrato      = raw (ParamIDs::naturalVibrato);
    inputType    = raw (ParamIDs::inputType);
    key          = raw (ParamIDs::key);
    scale        = raw (ParamIDs::scale);
    transpose    = raw (ParamIDs::transpose);
    detune       = raw (ParamIDs::detune);
    tracking     = raw (ParamIDs::tracking);
    throat       = raw (ParamIDs::throat);
    formant      = raw (ParamIDs::formant);
    classic      = raw (ParamIDs::classic);
    keyboardMode = raw (ParamIDs::keyboardMode);
    midiControl  = raw (ParamIDs::midiControl);
    mpmFallback  = raw (ParamIDs::mpmFallback);
    bypass       = raw (ParamIDs::bypass);
    mix              = raw (ParamIDs::mix);
    ignoreVibrato    = raw (ParamIDs::ignoreVibrato);
    midiAllOctaves   = raw (ParamIDs::midiAllOctaves);
    learnScale       = raw (ParamIDs::learnScale);
    vibShape         = raw (ParamIDs::vibShape);
    vibRate          = raw (ParamIDs::vibRate);
    vibOnsetDelay    = raw (ParamIDs::vibOnsetDelay);
    vibOnsetRate     = raw (ParamIDs::vibOnsetRate);
    vibVariation     = raw (ParamIDs::vibVariation);
    vibPitch         = raw (ParamIDs::vibPitch);
    vibAmplitude     = raw (ParamIDs::vibAmplitude);
    vibFormant       = raw (ParamIDs::vibFormant);
    vocoderOn        = raw (ParamIDs::vocoderOn);
    vocoderMix       = raw (ParamIDs::vocoderMix);
    vocoderCarrier   = raw (ParamIDs::vocoderCarrier);
    vocoderBands     = raw (ParamIDs::vocoderBands);
    vocoderResponse  = raw (ParamIDs::vocoderResponse);
    vocoderSibilance = raw (ParamIDs::vocoderSibilance);
    vocoderFormant   = raw (ParamIDs::vocoderFormant);

    for (int pc = 0; pc < 12; ++pc)
    {
        noteRemove[(size_t) pc] = raw (ParamIDs::noteRemove (pc));
        noteBypass[(size_t) pc] = raw (ParamIDs::noteBypass (pc));
    }

    bypassParam = apvts.getParameter (ParamIDs::bypass);

    // Default UI state
    apvts.state.setProperty (UIStateIDs::advancedView, true, nullptr);
    apvts.state.setProperty (UIStateIDs::graphMode, false, nullptr);
    apvts.state.setProperty (UIStateIDs::visualizerMode, 0, nullptr);
    apvts.state.setProperty (UIStateIDs::visualizerAmount, 0.8, nullptr);
    apvts.state.setProperty (UIStateIDs::presetName, "Default", nullptr);
    apvts.state.setProperty (UIStateIDs::theme, "default", nullptr);

    startTimerHz (10);
}

RaygunAudioProcessor::~RaygunAudioProcessor()
{
    stopTimer();
}

//==============================================================================
raygun::VocalEngine::Parameters RaygunAudioProcessor::readParameters() const noexcept
{
    raygun::VocalEngine::Parameters p;
    p.retuneMs      = retune->load();
    p.humanize      = humanize->load();
    p.flexTune      = flex->load();
    p.vibratoDb     = vibrato->load();
    p.inputType     = (int) inputType->load();
    p.key           = (int) key->load();
    p.scale         = (int) scale->load();
    p.transpose     = transpose->load();
    p.referenceA4   = detune->load();
    p.tracking      = tracking->load();
    p.throat        = throat->load();
    p.formant       = formant->load() > 0.5f;
    p.classic       = classic->load() > 0.5f;
    p.momentaryMidi = keyboardMode->load() > 0.5f;
    p.midiEnabled   = midiControl->load() > 0.5f;
    p.mpmFallback   = mpmFallback->load() > 0.5f;
    p.bypass        = bypass->load() > 0.5f;
    p.removedMask   = getRemovedMask();
    p.bypassMask    = getBypassMask();
    p.mix            = mix->load();
    p.ignoreVibrato  = ignoreVibrato->load() > 0.5f;
    p.midiAllOctaves = midiAllOctaves->load() > 0.5f;
    p.learnScale     = learnScale->load() > 0.5f;

    p.vibrato.shape        = (raygun::VibratoGenerator::Shape) juce::jlimit (0, 4, (int) vibShape->load());
    p.vibrato.rateHz       = vibRate->load();
    p.vibrato.onsetDelayMs = vibOnsetDelay->load();
    p.vibrato.onsetRampMs  = vibOnsetRate->load();
    p.vibrato.variation    = vibVariation->load();
    p.vibrato.pitchCents   = vibPitch->load();
    p.vibrato.amplitudePct = vibAmplitude->load();
    p.vibrato.formantPct   = vibFormant->load();

    p.vocoderOn         = vocoderOn->load() > 0.5f;
    p.vocoderMix        = vocoderMix->load();
    p.vocoderCarrier    = (int) vocoderCarrier->load();
    p.vocoderBands      = (int) vocoderBands->load();
    p.vocoderResponseMs = vocoderResponse->load();
    p.vocoderSibilance  = vocoderSibilance->load();
    p.vocoderFormant    = vocoderFormant->load();
    return p;
}

uint16_t RaygunAudioProcessor::getRemovedMask() const noexcept
{
    uint16_t m = 0;
    for (int pc = 0; pc < 12; ++pc)
        if (noteRemove[(size_t) pc]->load() > 0.5f)
            m = (uint16_t) (m | (1u << pc));
    return m;
}

uint16_t RaygunAudioProcessor::getBypassMask() const noexcept
{
    uint16_t m = 0;
    for (int pc = 0; pc < 12; ++pc)
        if (noteBypass[(size_t) pc]->load() > 0.5f)
            m = (uint16_t) (m | (1u << pc));
    return m;
}

//==============================================================================
void RaygunAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const int channels = juce::jmax (1, getTotalNumOutputChannels());
    engine.setParameters (readParameters());   // so prepare() applies the current INPUT TYPE directly
    engine.prepare (sampleRate, samplesPerBlock, channels);
    engine.setParameters (readParameters());

    const int latency = engine.getLatencySamples();
    engineLatency = latency;
    bridge.latencySamples = latency;
    bridge.sampleRate = sampleRate;
    setLatencySamples (latency);
}

void RaygunAudioProcessor::releaseResources() {}

bool RaygunAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    const auto in  = layouts.getMainInputChannelSet();

    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;

    return in == out;
}

void RaygunAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    for (int ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());

    engine.setParameters (readParameters());
    engine.process (buffer, midi);

    // ---- Hand analysis data to the GUI (lock-free) ----------------------------------
    const auto& t = engine.getTelemetry();
    bridge.voiced.store (t.voiced, std::memory_order_relaxed);
    bridge.detectedHz.store (t.detectedHz, std::memory_order_relaxed);
    bridge.detectedMidi.store (t.detectedMidi, std::memory_order_relaxed);
    bridge.outputMidi.store (t.outputMidi, std::memory_order_relaxed);
    bridge.confidence.store (t.confidence, std::memory_order_relaxed);
    bridge.targetNote.store (t.targetNote, std::memory_order_relaxed);
    bridge.deviationCents.store (t.deviationCents, std::memory_order_relaxed);
    bridge.correctionCents.store (t.correctionCents, std::memory_order_relaxed);
    bridge.midiTargetActive.store (t.midiTargetActive, std::memory_order_relaxed);
    bridge.rms.store (engine.getBlockRms(), std::memory_order_relaxed);
    bridge.peak.store (engine.getBlockPeak(), std::memory_order_relaxed);
    bridge.onsetCounter.store (engine.getOnsetCount(), std::memory_order_relaxed);

    const auto held = engine.getHeldNotesMask();
    for (size_t i = 0; i < held.size(); ++i)
        bridge.heldMidiNotes[i].store (held[i], std::memory_order_relaxed);

    bridge.pushAudio (buffer.getArrayOfReadPointers(), juce::jmin (2, buffer.getNumChannels()), buffer.getNumSamples());

    const int latency = engine.getLatencySamples();
    engineLatency.store (latency);
    bridge.latencySamples.store (latency, std::memory_order_relaxed);

    midi.clear();   // MIDI is consumed (we are not a MIDI effect)
}

void RaygunAudioProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    // Keep the reported latency while bypassed so tracks stay aligned.
    engine.processBypassed (buffer);
    bridge.voiced = false;
    bridge.rms = 0.0f;
    bridge.peak = 0.0f;
    midi.clear();
}

void RaygunAudioProcessor::timerCallback()
{
    // Latency changes with INPUT TYPE. The audio thread only records it; the host is
    // told from the message thread.
    const int latency = engineLatency.load();
    if (latency > 0 && latency != getLatencySamples())
        setLatencySamples (latency);

    // LEARN SCALE: notes played on MIDI become a Custom scale (applied on this thread,
    // because parameters should not be changed from the audio thread).
    if (learnScale->load() > 0.5f)
    {
        const uint16_t learned = engine.getLearnedMask();
        if (learned != 0 && learned != lastAppliedLearnMask)
        {
            lastAppliedLearnMask = learned;
            setParameterValue (ParamIDs::scale, (float) customScaleIndex);
            for (int pc = 0; pc < 12; ++pc)
                setParameterValue (ParamIDs::noteRemove (pc), (learned & (1u << pc)) == 0 ? 1.0f : 0.0f);
        }
    }
    else
    {
        lastAppliedLearnMask = 0;
    }
}

void RaygunAudioProcessor::setParameterValue (const juce::String& id, float plainValue)
{
    if (auto* p = apvts.getParameter (id))
    {
        const float normalised = p->convertTo0to1 (plainValue);
        if (std::abs (p->getValue() - normalised) < 1.0e-6f)
            return;
        p->beginChangeGesture();
        p->setValueNotifyingHost (normalised);
        p->endChangeGesture();
    }
}

void RaygunAudioProcessor::toggleNoteBypass (int pc)
{
    pc = ((pc % 12) + 12) % 12;
    setParameterValue (ParamIDs::noteBypass (pc), noteBypass[(size_t) pc]->load() > 0.5f ? 0.0f : 1.0f);
}

void RaygunAudioProcessor::toggleNoteRemove (int pc)
{
    pc = ((pc % 12) + 12) % 12;
    const int currentScale = (int) scale->load();
    if (currentScale != customScaleIndex)
    {
        // Convert to a Custom scale that keeps the currently effective notes.
        const uint16_t effective = (uint16_t) (raygun::ScaleQuantizer::scaleMask ((int) key->load(), currentScale) & ~getRemovedMask());
        for (int n = 0; n < 12; ++n)
            setParameterValue (ParamIDs::noteRemove (n), (effective & (1u << n)) == 0 ? 1.0f : 0.0f);
        setParameterValue (ParamIDs::scale, (float) customScaleIndex);
    }
    setParameterValue (ParamIDs::noteRemove (pc), noteRemove[(size_t) pc]->load() > 0.5f ? 0.0f : 1.0f);
}

void RaygunAudioProcessor::applyScaleAction (ScaleAction action)
{
    switch (action)
    {
        case ScaleAction::setMajor:
        case ScaleAction::setMinor:
            setParameterValue (ParamIDs::scale, action == ScaleAction::setMajor ? 1.0f : 2.0f);
            for (int pc = 0; pc < 12; ++pc)
                setParameterValue (ParamIDs::noteRemove (pc), 0.0f);
            break;
        case ScaleAction::setAll:
            setParameterValue (ParamIDs::scale, 0.0f);   // Chromatic
            for (int pc = 0; pc < 12; ++pc)
            {
                setParameterValue (ParamIDs::noteRemove (pc), 0.0f);
                setParameterValue (ParamIDs::noteBypass (pc), 0.0f);
            }
            break;
        case ScaleAction::bypassAll:
        {
            const bool allBypassed = getBypassMask() == 0xfff;
            for (int pc = 0; pc < 12; ++pc)
                setParameterValue (ParamIDs::noteBypass (pc), allBypassed ? 0.0f : 1.0f);
            break;
        }
        case ScaleAction::removeAll:
            setParameterValue (ParamIDs::scale, (float) customScaleIndex);
            for (int pc = 0; pc < 12; ++pc)
                setParameterValue (ParamIDs::noteRemove (pc), 1.0f);
            break;
    }
}

//==============================================================================
void RaygunAudioProcessor::handleKeyboardNoteClick (int pc)
{
    if (apvts.getRawParameterValue (ParamIDs::keyboardEdit)->load() > 0.5f)
        toggleNoteBypass (pc);
    else
        toggleNoteRemove (pc);
}

//==============================================================================
int RaygunAudioProcessor::getNumPrograms()
{
    return (int) PresetManager::getFactoryPresets().size();
}

int RaygunAudioProcessor::getCurrentProgram()
{
    return juce::jmax (0, presets.getCurrentFactoryIndex());
}

void RaygunAudioProcessor::setCurrentProgram (int index)
{
    presets.loadFactoryPreset (index);
}

const juce::String RaygunAudioProcessor::getProgramName (int index)
{
    const auto& p = PresetManager::getFactoryPresets();
    return juce::isPositiveAndBelow (index, (int) p.size()) ? p[(size_t) index].bank + ": " + p[(size_t) index].name : juce::String();
}

void RaygunAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void RaygunAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            presets.syncFromState();
        }
}

//==============================================================================
juce::AudioProcessorEditor* RaygunAudioProcessor::createEditor()
{
    return new RaygunAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new RaygunAudioProcessor();
}
