#include "ScaleQuantizer.h"

namespace raygun
{

static constexpr uint16_t maskOf (std::initializer_list<int> steps) noexcept
{
    uint16_t m = 0;
    for (auto s : steps)
        m = (uint16_t) (m | (1u << s));
    return m;
}

uint16_t ScaleQuantizer::scaleIntervals (int scaleIndex) noexcept
{
    switch (scaleIndex)
    {
        case 0:  return 0xfff;                                    // Chromatic
        case 1:  return maskOf ({ 0, 2, 4, 5, 7, 9, 11 });        // Major
        case 2:  return maskOf ({ 0, 2, 3, 5, 7, 8, 10 });        // Minor (natural)
        case 3:  return maskOf ({ 0, 2, 3, 5, 7, 8, 11 });        // Harmonic minor
        case 4:  return maskOf ({ 0, 2, 3, 5, 7, 9, 11 });        // Melodic minor (ascending)
        case 5:  return maskOf ({ 0, 2, 4, 7, 9 });               // Pentatonic major
        case 6:  return maskOf ({ 0, 3, 5, 7, 10 });              // Pentatonic minor
        case 7:  return maskOf ({ 0, 3, 5, 6, 7, 10 });           // Blues
        case 8:  return maskOf ({ 0, 2, 3, 5, 7, 9, 10 });        // Dorian
        case 9:  return maskOf ({ 0, 1, 3, 5, 7, 8, 10 });        // Phrygian
        case 10: return maskOf ({ 0, 2, 4, 6, 7, 9, 11 });        // Lydian
        case 11: return maskOf ({ 0, 2, 4, 5, 7, 9, 10 });        // Mixolydian
        case 12: return maskOf ({ 0, 1, 3, 5, 6, 8, 10 });        // Locrian
        default: return 0xfff;                                    // Custom: everything, shaped by removals
    }
}

uint16_t ScaleQuantizer::scaleMask (int k, int scaleIndex) noexcept
{
    const uint16_t rel = scaleIntervals (scaleIndex);
    uint16_t abs = 0;
    for (int i = 0; i < 12; ++i)
        if (rel & (1u << i))
            abs = (uint16_t) (abs | (1u << ((k + i) % 12)));
    return abs;
}

void ScaleQuantizer::setKeyAndScale (int newKey, int newScale) noexcept
{
    key   = ((newKey % 12) + 12) % 12;
    scale = juce::jlimit (0, numScales - 1, newScale);
}

uint16_t ScaleQuantizer::getAllowedMask() const noexcept
{
    return (uint16_t) (scaleMask (key, scale) & ~removed & 0xfff);
}

ScaleQuantizer::Target ScaleQuantizer::quantize (float midi) noexcept
{
    Target t;
    const uint16_t allowed = getAllowedMask();
    if (allowed == 0)
        return t;

    const int centre = (int) std::lround (midi);
    int best = -1;
    float bestDist = 1.0e9f;

    for (int n = centre - 12; n <= centre + 12; ++n)
    {
        if (n < 0 || n > 127)
            continue;
        if ((allowed & (1u << (n % 12))) == 0)
            continue;
        const float d = std::abs (midi - (float) n);
        if (d < bestDist) { bestDist = d; best = n; }
    }

    if (best < 0)
        return t;

    // Hysteresis: keep the previous note unless the new one is clearly closer.
    if (lastNote >= 0 && lastNote != best && (allowed & (1u << (lastNote % 12))) != 0)
    {
        const float lastDist = std::abs (midi - (float) lastNote);
        if (lastDist < bestDist + 0.1f)
            best = lastNote;
    }

    lastNote = best;
    t.valid  = true;
    t.note   = best;
    t.bypass = (bypassed & (1u << (best % 12))) != 0;
    return t;
}

} // namespace raygun
