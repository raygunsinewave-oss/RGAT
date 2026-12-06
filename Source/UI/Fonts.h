#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

/** Embedded Montserrat and Press Start 2P (both SIL Open Font License, see Resources/Fonts). */
namespace Fonts
{
    enum class Weight { extraLight, light, regular, semiBold, pixel };

    juce::Typeface::Ptr typeface (Weight);

    /** kerning is the extra letter spacing as a fraction of the font height. */
    juce::Font get (Weight, float height, float kerning = 0.0f);

    inline juce::Font label (float h)   { return get (Weight::semiBold, h, 0.09f); }   // UPPERCASE labels, ~1 px tracking
    inline juce::Font value (float h)   { return get (Weight::regular, h, 0.02f); }
    /** Wide-tracked header title; the pixel font in the retro theme. */
    juce::Font title (float h);
    inline juce::Font note (float h)    { return get (Weight::extraLight, h, 0.0f); }  // huge note letter

    float textWidth (const juce::Font&, const juce::String&);
}
