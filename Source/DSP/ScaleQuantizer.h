#pragma once

#include "DspCommon.h"

namespace raygun
{

/**
    Maps a continuous MIDI pitch onto the nearest allowed note of KEY + SCALE.

    Notes can additionally be:
      - removed  (excluded from the scale; set from the keyboard in REMOVE edit mode)
      - bypassed (still targeted, but the pitch passes through uncorrected; BYPASS mode)

    The "Custom" scale starts with all twelve notes and is shaped by removing notes.
    Masks are 12-bit, bit n = absolute pitch class n (C = 0).
*/
class ScaleQuantizer
{
public:
    static constexpr int numScales = 14;
    static constexpr int customScale = 13;

    /** Scale intervals relative to the root, as a 12-bit mask (bit 0 = root). */
    static uint16_t scaleIntervals (int scaleIndex) noexcept;

    /** Notes of KEY + SCALE as absolute pitch classes (before removals). */
    static uint16_t scaleMask (int key, int scaleIndex) noexcept;

    void setKeyAndScale (int key, int scaleIndex) noexcept;
    void setRemovedMask (uint16_t mask) noexcept   { removed = (uint16_t) (mask & 0xfff); }
    void setBypassMask  (uint16_t mask) noexcept   { bypassed = (uint16_t) (mask & 0xfff); }

    /** Absolute pitch classes that can currently be targeted. */
    uint16_t getAllowedMask() const noexcept;

    struct Target
    {
        bool valid  = false;  // false when no note at all is allowed
        int  note   = 60;     // MIDI note number
        bool bypass = false;  // true when the target's pitch class is bypassed
    };

    /** Finds the nearest allowed note, with a little hysteresis so a pitch sitting
        half-way between two notes does not flicker between them. */
    Target quantize (float midiPitch) noexcept;

    void resetHysteresis() noexcept   { lastNote = -1; }

    bool isAllowed (int note) const noexcept   { return note >= 0 && (getAllowedMask() & (1u << (note % 12))) != 0; }
    bool isBypassed (int note) const noexcept  { return note >= 0 && (bypassed & (1u << (note % 12))) != 0; }

private:
    int key = 0, scale = 0;
    uint16_t removed = 0, bypassed = 0;
    int lastNote = -1;
};

} // namespace raygun
