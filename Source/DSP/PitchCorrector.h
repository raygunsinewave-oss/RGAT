#pragma once

#include "ScaleQuantizer.h"

namespace raygun
{

/**
    Control-rate correction logic: turns a detected pitch into a pitch-shift amount.

    Runs once per detector frame (~2 ms):
      - natural vibrato is isolated with a 3-12 Hz band-pass on the pitch track and
        scaled by NATURAL VIBRATO (-12..+12 dB) before correction,
      - the target is the nearest allowed scale note (or the MIDI note, when given),
      - FLEX-TUNE leaves the pitch alone while it is within N cents of the target
        (with a soft knee so the hand-over is smooth),
      - RETUNE SPEED is the time to reach ~95 % of the correction (0 = instant),
      - HUMANIZE lengthens the retune time on sustained notes only,
      - CLASSIC reproduces the vintage hard-tune: 4x faster retune, no flex/humanize/vibrato.
*/
class PitchCorrector
{
public:
    struct Params
    {
        float retuneMs   = 20.0f;
        float humanize   = 0.0f;    // 0..100
        float flexCents  = 0.0f;    // 0..100
        float vibratoDb  = 0.0f;    // -12..+12
        float transpose  = 0.0f;    // semitones
        float referenceA4 = 440.0f;
        bool  classic    = false;
        bool  ignoreVibrato = true; // choose the target from the vibrato-free pitch centre
        int   midiNote   = -1;      // >= 0 overrides the scale target
        bool  midiAllOctaves = false; // MIDI target pitch class in the octave nearest the singer
        float vibratoAddSemitones = 0.0f; // synthetic vibrato added after correction (Create Vibrato)
    };

    struct Output
    {
        bool  voiced          = false;
        float inputMidi       = 0.0f;  // detected pitch
        int   targetNote      = -1;    // note being tuned to (before transpose)
        float deviationCents  = 0.0f;  // input (after vibrato scaling) minus target
        float correctionCents = 0.0f;  // correction currently applied (excl. transpose and vibrato)
        float shiftSemitones  = 0.0f;  // total shift for the pitch shifter
        float outputMidi      = 0.0f;  // inputMidi + shiftSemitones
        bool  bypassedNote    = false;
    };

    void reset() noexcept;

    /** dtSeconds = time since the previous call (the detector hop). */
    Output process (bool voiced, float frequencyHz, float dtSeconds,
                    const Params& params, ScaleQuantizer& quantizer) noexcept;

private:
    bool  wasVoiced = false;
    float previousMidi = 0.0f;
    float correction = 0.0f;
    int   lastTarget = -1;
    float noteSeconds = 0.0f;

    // Vibrato band-pass state (one-pole high-pass followed by one-pole low-pass)
    float hpState = 0.0f, hpPrevInput = 0.0f, lpState = 0.0f;

    // Vibrato-proof targeting (dwell time before switching to a nearby note)
    int stableTarget = -1, pendingTarget = -1;
    float pendingSeconds = 0.0f;
    float secondsSinceFlip[2] { 10.0f, 10.0f };
    float swingPeak = 0.0f;
    int vibratoSign = 1;
    float unvoicedSeconds = 1.0f;
};

} // namespace raygun
