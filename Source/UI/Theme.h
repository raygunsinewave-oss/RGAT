#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

/**
    Colour palette and shared drawing helpers.

    The palette is switchable at run time: the default slate / gunmetal look with cyan
    accents, or the retro "Daft Punk" look (deep purple chrome, gold primary accent,
    hot-pink LED secondary accent) selected automatically by the Daft Punk preset bank.
    Every paint routine reads these values when it paints, so applyPalette() followed by
    a repaint re-skins the whole editor. Names describe the role in the default theme
    (e.g. `cyan` = primary accent, `orange` = secondary / flat accent).
*/
namespace Theme
{
    using juce::Colour;

    inline Colour bgTop          { 0xff14181d };
    inline Colour bgBottom       { 0xff1e242b };
    inline Colour panelTop       { 0xff262c33 };
    inline Colour panelBottom    { 0xff1b2026 };
    inline Colour panelHighlight { 0xff3a424b };
    inline Colour well           { 0xff101317 };
    inline Colour module         { 0xff171b20 };
    inline Colour cyan           { 0xff1eb8f0 };
    inline Colour cyanGlow       { 0xff4fd4ff };
    inline Colour teal           { 0xff14a3a8 };
    inline Colour orange         { 0xfff28c38 };
    inline Colour orangeDeep     { 0xffd9682a };
    inline Colour label          { 0xffd6dce2 };
    inline Colour dim            { 0xff6b747e };
    inline Colour bezel          { 0xff0e1114 };
    inline Colour knobTop        { 0xff22272d };
    inline Colour knobBottom     { 0xff16191d };
    inline Colour pill           { 0xff0d1013 };
    inline Colour visCentre      { 0xff0e3a55 };
    inline Colour visEdge        { 0xff0a1f2e };

    /** True while the retro (Daft Punk) theme is active. */
    inline bool retro = false;

    inline void applyPalette (bool useRetro)
    {
        retro = useRetro;
        if (useRetro)
        {
            bgTop          = Colour (0xff0b0710);  bgBottom    = Colour (0xff1a0f1f);
            panelTop       = Colour (0xff2b1a30);  panelBottom = Colour (0xff150c19);
            panelHighlight = Colour (0xff7a5532);  well        = Colour (0xff07040a);
            module         = Colour (0xff120a16);
            cyan           = Colour (0xfff2c14e);  cyanGlow    = Colour (0xffffe08a);   // gold
            teal           = Colour (0xffe0902a);
            orange         = Colour (0xffff2e63);  orangeDeep  = Colour (0xffc2185b);   // LED pink / red
            label          = Colour (0xfff3e9dc);  dim         = Colour (0xff86707c);
            bezel          = Colour (0xff0a060c);  knobTop     = Colour (0xff302233);
            knobBottom     = Colour (0xff140b17);  pill        = Colour (0xff0a060c);
            visCentre      = Colour (0xff3a0f4a);  visEdge     = Colour (0xff120618);
        }
        else
        {
            bgTop          = Colour (0xff14181d);  bgBottom    = Colour (0xff1e242b);
            panelTop       = Colour (0xff262c33);  panelBottom = Colour (0xff1b2026);
            panelHighlight = Colour (0xff3a424b);  well        = Colour (0xff101317);
            module         = Colour (0xff171b20);
            cyan           = Colour (0xff1eb8f0);  cyanGlow    = Colour (0xff4fd4ff);
            teal           = Colour (0xff14a3a8);
            orange         = Colour (0xfff28c38);  orangeDeep  = Colour (0xffd9682a);
            label          = Colour (0xffd6dce2);  dim         = Colour (0xff6b747e);
            bezel          = Colour (0xff0e1114);  knobTop     = Colour (0xff22272d);
            knobBottom     = Colour (0xff16191d);  pill        = Colour (0xff0d1013);
            visCentre      = Colour (0xff0e3a55);  visEdge     = Colour (0xff0a1f2e);
        }
    }

    /** Soft inner shadow inside an arbitrary shape. */
    inline void drawInnerShadow (juce::Graphics& g, const juce::Path& shape, float size, float alpha = 0.5f)
    {
        juce::Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (shape);
        for (int i = 4; i >= 1; --i)
        {
            g.setColour (juce::Colours::black.withAlpha (alpha * 0.16f));
            g.strokePath (shape, juce::PathStrokeType (size * (float) i * 0.5f));
        }
    }

    /** Raised metallic panel: vertical gradient, top-lit sheen, 1 px top highlight, inner shadow. */
    inline void drawRaisedPanel (juce::Graphics& g, const juce::Path& shape, float scale)
    {
        const auto b = shape.getBounds();
        g.setGradientFill (juce::ColourGradient (panelTop, 0.0f, b.getY(), panelBottom, 0.0f, b.getBottom(), false));
        g.fillPath (shape);

        {   // top-lit sheen
            juce::Graphics::ScopedSaveState s (g);
            g.reduceClipRegion (shape);
            g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.06f), 0.0f, b.getY(),
                                                     juce::Colours::transparentWhite, 0.0f, b.getY() + b.getHeight() * 0.35f, false));
            g.fillRect (b);
        }

        drawInnerShadow (g, shape, 3.0f * scale, 0.35f);

        {   // 1 px top highlight
            juce::Graphics::ScopedSaveState s (g);
            g.reduceClipRegion (b.withHeight (juce::jmax (2.0f, 6.0f * scale)).toNearestInt());
            g.setColour (panelHighlight);
            g.strokePath (shape, juce::PathStrokeType (juce::jmax (1.0f, 1.2f * scale)));
        }

        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.strokePath (shape, juce::PathStrokeType (juce::jmax (1.0f, 1.0f * scale)));
    }

    /** Recessed well / inset. */
    inline void drawRecessedWell (juce::Graphics& g, const juce::Path& shape, float scale)
    {
        const auto b = shape.getBounds();
        g.setGradientFill (juce::ColourGradient (well, 0.0f, b.getY(), well.brighter (0.08f), 0.0f, b.getBottom(), false));
        g.fillPath (shape);
        drawInnerShadow (g, shape, 5.0f * scale, 0.9f);

        // light catching the lower lip of the recess
        juce::Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (b.withTop (b.getBottom() - juce::jmax (2.0f, 4.0f * scale)).toNearestInt());
        g.setColour (panelHighlight.withAlpha (0.7f));
        g.strokePath (shape, juce::PathStrokeType (juce::jmax (1.0f, scale)));
    }

    /** Dark recessed rounded "module" used in the header and for pill plates. */
    inline void drawModule (juce::Graphics& g, juce::Rectangle<float> r, float corner, float scale)
    {
        juce::Path p;
        p.addRoundedRectangle (r, corner);
        g.setColour (module);
        g.fillPath (p);
        drawInnerShadow (g, p, 2.5f * scale, 0.7f);
        g.setColour (panelHighlight.withAlpha (0.35f));
        g.drawRoundedRectangle (r.reduced (0.5f), corner, juce::jmax (0.8f, 0.8f * scale));
    }
}
