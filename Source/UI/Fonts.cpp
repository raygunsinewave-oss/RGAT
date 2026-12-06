#include "Fonts.h"
#include "BinaryData.h"
#include "Theme.h"

namespace Fonts
{

static juce::Typeface::Ptr load (const char* originalFilename)
{
    for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
    {
        if (juce::String (BinaryData::originalFilenames[i]) == originalFilename)
        {
            int size = 0;
            if (auto* data = BinaryData::getNamedResource (BinaryData::namedResourceList[i], size))
                return juce::Typeface::createSystemTypefaceFor (data, (size_t) size);
        }
    }
    jassertfalse;   // font missing from BinaryData
    return {};
}

juce::Typeface::Ptr typeface (Weight w)
{
    static juce::Typeface::Ptr extraLight = load ("Montserrat-ExtraLight.ttf");
    static juce::Typeface::Ptr light      = load ("Montserrat-Light.ttf");
    static juce::Typeface::Ptr regular    = load ("Montserrat-Regular.ttf");
    static juce::Typeface::Ptr semiBold   = load ("Montserrat-SemiBold.ttf");
    static juce::Typeface::Ptr pixel      = load ("PressStart2P-Regular.ttf");

    switch (w)
    {
        case Weight::extraLight: return extraLight;
        case Weight::light:      return light;
        case Weight::semiBold:   return semiBold;
        case Weight::pixel:      return pixel;
        case Weight::regular:
        default:                 return regular;
    }
}

juce::Font get (Weight w, float height, float kerning)
{
    juce::FontOptions options;
    if (auto tf = typeface (w))
        options = options.withTypeface (tf);
    return juce::Font (options.withHeight (height)).withExtraKerningFactor (kerning);
}

juce::Font title (float h)
{
    return Theme::retro ? get (Weight::pixel, h * 0.78f, 0.12f) : get (Weight::light, h, 0.32f);
}

float textWidth (const juce::Font& f, const juce::String& s)
{
    return juce::GlyphArrangement::getStringWidth (f, s);
}

} // namespace Fonts
