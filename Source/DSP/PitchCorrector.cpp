#include "PitchCorrector.h"

namespace raygun
{

void PitchCorrector::reset() noexcept
{
    wasVoiced = false;
    previousMidi = 0.0f;
    correction = 0.0f;
    lastTarget = -1;
    noteSeconds = 0.0f;
    hpState = hpPrevInput = lpState = 0.0f;
    stableTarget = pendingTarget = -1;
    pendingSeconds = 0.0f;
    secondsSinceFlip[0] = secondsSinceFlip[1] = 10.0f;
    swingPeak = 0.0f;
    vibratoSign = 1;
    unvoicedSeconds = 1.0f;
}

PitchCorrector::Output PitchCorrector::process (bool voiced, float hz, float dt,
                                                const Params& p, ScaleQuantizer& quantizer) noexcept
{
    Output out;
    dt = juce::jlimit (1.0e-4f, 0.05f, dt);

    if (! voiced || hz <= 0.0f)
    {
        // Unvoiced: the shifter passes audio through. Keep the note state for a short
        // while so a breath or consonant inside a phrase does not restart the note.
        unvoicedSeconds += dt;
        if (unvoicedSeconds > 0.15f)
        {
            wasVoiced = false;
            noteSeconds = 0.0f;
            correction = 0.0f;
            stableTarget = -1;
            quantizer.resetHysteresis();
        }
        out.shiftSemitones = p.transpose;
        return out;
    }

    // A short gap inside a phrase continues the previous note instead of starting over.
    const bool continuesPhrase = ! wasVoiced && unvoicedSeconds <= 0.15f && previousMidi > 0.0f;
    unvoicedSeconds = 0.0f;
    const bool onset = ! wasVoiced && ! continuesPhrase;

    const float midi = hzToMidi (hz, p.referenceA4);

    // ---- Natural vibrato: band-pass the pitch track (3..12 Hz) ---------------------------
    const float twoPi = juce::MathConstants<float>::twoPi;
    const float hpCoeff = 1.0f / (1.0f + twoPi * 3.0f * dt);          // one-pole HP @ 3 Hz
    const float lpCoeff = 1.0f - std::exp (-twoPi * 12.0f * dt);      // one-pole LP @ 12 Hz

    const bool jump = onset || std::abs (midi - previousMidi) > 0.8f;
    if (jump)
    {
        // A new note or a leap: restart the filters so the jump is not read as vibrato.
        hpState = 0.0f;
        hpPrevInput = midi;
        lpState = 0.0f;
    }
    hpState = hpCoeff * (hpState + midi - hpPrevInput);
    hpPrevInput = midi;
    lpState += lpCoeff * (hpState - lpState);
    const float vibrato = lpState;

    // Is the singer actually doing vibrato? Look for the band-passed pitch changing
    // direction repeatedly (a slide or scoop only moves one way).
    secondsSinceFlip[0] += dt;
    secondsSinceFlip[1] += dt;
    swingPeak = juce::jmax (swingPeak, std::abs (vibrato));
    const int sign = vibrato > 0.0f ? 1 : -1;
    if (sign != vibratoSign)
    {
        if (swingPeak > 0.06f)
        {
            secondsSinceFlip[1] = secondsSinceFlip[0];
            secondsSinceFlip[0] = 0.0f;
        }
        vibratoSign = sign;
        swingPeak = 0.0f;
    }
    const bool vibratoPresent = secondsSinceFlip[1] < 0.4f;

    const float vibratoGain = p.classic ? 1.0f : std::pow (10.0f, p.vibratoDb / 20.0f);
    const float vibratoOffset = (vibratoGain - 1.0f) * vibrato;
    const float shapedMidi = midi + vibratoOffset;

    // ---- Target note ----------------------------------------------------------------------
    int target = -1;
    bool bypassNote = false;

    if (p.midiNote >= 0)
    {
        target = p.midiNote;
        if (p.midiAllOctaves)
        {
            // Same pitch class, in the octave closest to what is being sung.
            const int pc = target % 12;
            target = pc + 12 * (int) std::lround ((shapedMidi - (float) pc) / 12.0f);
        }
    }
    else
    {
        const auto t = quantizer.quantize (shapedMidi);
        if (t.valid)
        {
            // "Targeting: ignores vibrato": a new note only takes over once the voice is
            // clearly past the midpoint (0.3 st beyond it), or has stayed nearer to it for
            // longer than most of a vibrato cycle (100 ms). Vibrato wobbling across a midpoint therefore
            // never flips the target, while real note changes still switch immediately.
            int chosen = t.note;
            if (p.ignoreVibrato && ! p.classic && ! onset && stableTarget >= 0 && t.note != stableTarget
                && quantizer.isAllowed (stableTarget))
            {
                if (t.note == pendingTarget) pendingSeconds += dt;
                else { pendingTarget = t.note; pendingSeconds = 0.0f; }

                const float closerBy = std::abs (shapedMidi - (float) stableTarget) - std::abs (shapedMidi - (float) t.note);
                if (pendingSeconds < (vibratoPresent ? 0.1f : 0.025f) && closerBy < 0.6f)
                    chosen = stableTarget;
            }
            if (chosen == t.note)
                pendingTarget = -1;

            stableTarget = chosen;
            target = chosen;
            bypassNote = quantizer.isBypassed (chosen);
        }
        else
        {
            target = (int) std::lround (shapedMidi);
            bypassNote = true;   // nothing allowed -> no correction
        }
    }

    if (target != lastTarget)
    {
        lastTarget = target;
        noteSeconds = 0.0f;
        secondsSinceFlip[0] = secondsSinceFlip[1] = 10.0f;   // vibrato is judged per note
    }
    else
    {
        noteSeconds += dt;
    }

    const float deviation = (float) target - shapedMidi;   // semitones needed to land on target

    // ---- Flex-Tune: leave small deviations alone (soft knee) --------------------------------
    float amount = bypassNote ? 0.0f : 1.0f;
    if (! p.classic && p.flexCents > 0.0f)
    {
        const float cents = std::abs (deviation) * 100.0f;
        const float knee = 6.0f + 0.25f * p.flexCents;
        amount *= juce::jlimit (0.0f, 1.0f, (cents - p.flexCents) / knee);
    }
    const float desired = deviation * amount;

    // ---- Retune time with Humanize -------------------------------------------------------------
    float retuneMs = juce::jmax (0.0f, p.retuneMs);
    if (p.classic)
    {
        retuneMs *= 0.25f;
    }
    else
    {
        if (p.humanize > 0.0f)
        {
            const float h = p.humanize / 100.0f;
            const float sustain = juce::jlimit (0.0f, 1.0f, (noteSeconds - 0.12f) / 0.4f);
            retuneMs = retuneMs * (1.0f + 2.5f * h * sustain) + 150.0f * h * sustain;
        }
        // A few milliseconds of glide even at "0" stops note changes from zippering while
        // still sounding hard-tuned. Classic keeps the true instant step.
        retuneMs = juce::jmax (retuneMs, 6.0f);
    }

    if (onset)
    {
        // Note onset: land on (or close to) the target straight away rather than gliding
        // up from the raw pitch. Slower settings keep a little of the natural scoop.
        correction = desired * juce::jlimit (0.0f, 1.0f, 1.0f - retuneMs / 200.0f);
    }

    if (retuneMs < 0.5f)
        correction = desired;
    else
        correction += (1.0f - std::exp (-dt * 3000.0f / retuneMs)) * (desired - correction);

    wasVoiced = true;
    previousMidi = midi;

    out.voiced          = true;
    out.inputMidi       = midi;
    out.targetNote      = target;
    out.bypassedNote    = bypassNote;
    out.deviationCents  = -deviation * 100.0f;
    out.correctionCents = correction * 100.0f;
    out.shiftSemitones  = juce::jlimit (-36.0f, 36.0f, correction + vibratoOffset + p.transpose + p.vibratoAddSemitones);
    out.outputMidi      = midi + out.shiftSemitones;
    return out;
}

} // namespace raygun
