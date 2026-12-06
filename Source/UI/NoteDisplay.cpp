#include "NoteDisplay.h"
#include "Theme.h"
#include "Fonts.h"
#include "../DSP/DspCommon.h"

using namespace juce;

NoteDisplay::NoteDisplay()
{
    setInterceptsMouseClicks (false, false);
    setOpaque (false);
}

void NoteDisplay::setReading (bool voiced, int targetNote, float detectedHz, float detectedMidi, bool midiTarget)
{
    String newNote = String::fromUTF8 ("\xe2\x80\x94");   // em dash
    String newReadout;

    if (voiced && targetNote >= 0)
    {
        newNote = raygun::pitchClassName (targetNote);
        const int nearest = (int) std::lround (detectedMidi);
        newReadout = String (raygun::pitchClassName (nearest)) + String (nearest / 12 - 1)
                   + String::fromUTF8 (" \xc2\xb7 ") + String (detectedHz, 1) + " Hz";
    }

    if (newNote != noteText || newReadout != readoutText || midiTarget != midi)
    {
        noteText = newNote;
        readoutText = newReadout;
        midi = midiTarget;
        repaint();
    }
}

void NoteDisplay::setKeyScale (const String& text)
{
    if (text != keyScaleText)
    {
        keyScaleText = text;
        repaint();
    }
}

void NoteDisplay::showModeName (const String& name)
{
    modeText = name.toUpperCase();
    modeAlpha = 1.0f;
    repaint();
}

void NoteDisplay::advance (float dt)
{
    if (modeAlpha > 0.0f)
    {
        modeAlpha = jmax (0.0f, modeAlpha - dt * 0.6f);
        repaint();
    }
}

/** 5 x 7 LED font for the note names (A-G, #, dash). */
static const uint8_t* ledGlyph (juce_wchar ch)
{
    static const uint8_t glyphs[][7] =
    {
        { 0x0e, 0x11, 0x11, 0x1f, 0x11, 0x11, 0x11 },   // A
        { 0x1e, 0x11, 0x11, 0x1e, 0x11, 0x11, 0x1e },   // B
        { 0x0e, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0e },   // C
        { 0x1e, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1e },   // D
        { 0x1f, 0x10, 0x10, 0x1e, 0x10, 0x10, 0x1f },   // E
        { 0x1f, 0x10, 0x10, 0x1e, 0x10, 0x10, 0x10 },   // F
        { 0x0e, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0f },   // G
        { 0x0a, 0x0a, 0x1f, 0x0a, 0x1f, 0x0a, 0x0a },   // #
        { 0x00, 0x00, 0x00, 0x1f, 0x00, 0x00, 0x00 },   // -
    };
    if (ch >= 'A' && ch <= 'G') return glyphs[ch - 'A'];
    if (ch == '#') return glyphs[7];
    return glyphs[8];
}

void NoteDisplay::drawDotMatrix (Graphics& g, const String& text, Point<float> centre, float height)
{
    const int numChars = jmax (1, text.length());
    const float pitch = height / 7.0f;                 // dot spacing
    const float charW = pitch * 6.0f;                  // 5 dots + 1 gap
    const float totalW = charW * (float) numChars - pitch;
    const float x0 = centre.x - totalW * 0.5f, y0 = centre.y - height * 0.5f;
    const float dot = pitch * 0.72f;

    // dark LED display plate behind the dots
    auto plate = Rectangle<float> (x0 - pitch * 0.9f, y0 - pitch * 0.8f, totalW + pitch * 1.8f, height + pitch * 1.4f);
    g.setColour (Colours::black.withAlpha (0.78f));
    g.fillRoundedRectangle (plate, pitch * 0.6f);
    g.setColour (Theme::cyan.withAlpha (0.35f));
    g.drawRoundedRectangle (plate, pitch * 0.6f, jmax (1.0f, pitch * 0.12f));

    for (int ci = 0; ci < numChars; ++ci)
    {
        const auto* rows = ledGlyph (text[ci]);
        for (int row = 0; row < 7; ++row)
            for (int col = 0; col < 5; ++col)
            {
                const bool on = (rows[row] >> (4 - col)) & 1;
                const float x = x0 + (float) ci * charW + (float) col * pitch;
                const float y = y0 + (float) row * pitch;
                auto r = Rectangle<float> (x, y, dot, dot);
                if (on)
                {
                    g.setColour (Theme::cyanGlow.withAlpha (0.22f));
                    g.fillEllipse (r.expanded (dot * 0.45f));
                    g.setColour (Theme::cyan);
                    g.fillEllipse (r);
                    g.setColour (Colours::white.withAlpha (0.35f));
                    g.fillEllipse (r.reduced (dot * 0.3f).translated (-dot * 0.08f, -dot * 0.08f));
                }
                else
                {
                    g.setColour (Theme::cyan.withAlpha (0.07f));
                    g.fillEllipse (r);
                }
            }
    }
}

void NoteDisplay::paint (Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    const auto c = b.getCentre();
    const float R = jmin (b.getWidth(), b.getHeight()) * 0.5f;

    // Soft dark radial vignette behind the letter
    {
        ColourGradient vignette (Colours::black.withAlpha (0.72f), c.x, c.y + R * 0.05f,
                                 Colours::transparentBlack, c.x + R * 0.8f, c.y + R * 0.05f, true);
        vignette.addColour (0.55, Colours::black.withAlpha (0.5f));
        g.setGradientFill (vignette);
        g.fillEllipse (Rectangle<float> (R * 1.6f, R * 1.6f).withCentre ({ c.x, c.y + R * 0.05f }));
    }

    // ---- Retro theme: LED dot-matrix readout ------------------------------------------
    if (Theme::retro)
    {
        drawDotMatrix (g, noteText, { c.x, c.y - R * 0.12f }, R * 0.56f);
    }
    else
    {
    // ---- Huge thin glowing letter --------------------------------------------------
    const float letterH = R * 0.78f;
    GlyphArrangement ga;
    ga.addLineOfText (Fonts::note (letterH), noteText, 0.0f, 0.0f);
    Path letter;
    ga.createPath (letter);

    if (! letter.isEmpty())
    {
        const auto lb = letter.getBounds();
        letter.applyTransform (AffineTransform::translation (c.x - lb.getCentreX(), c.y - R * 0.12f - lb.getCentreY()));

        for (int i = 5; i >= 1; --i)   // outer glow
        {
            g.setColour (Theme::cyanGlow.withAlpha (0.045f));
            g.strokePath (letter, PathStrokeType (R * 0.012f * (float) i * 2.0f, PathStrokeType::curved, PathStrokeType::rounded));
        }
        g.setColour (Theme::cyan);
        g.fillPath (letter);
    }
    }

    // ---- Key + scale -----------------------------------------------------------------
    g.setFont (Fonts::label (R * 0.11f));
    g.setColour (Theme::label.withAlpha (0.9f));
    g.drawText (keyScaleText.toUpperCase(), Rectangle<float> (b.getX(), c.y + R * 0.27f, b.getWidth(), R * 0.15f),
                Justification::centred, false);

    // ---- Tiny readout -----------------------------------------------------------------
    g.setFont (Fonts::value (R * 0.095f));
    g.setColour (Theme::label.withAlpha (0.78f));
    auto readout = readoutText.isNotEmpty() ? readoutText : String ("NO PITCH");
    if (midi)
        readout << String::fromUTF8 ("  \xc2\xb7  MIDI");
    g.drawText (readout, Rectangle<float> (b.getX(), c.y + R * 0.44f, b.getWidth(), R * 0.13f),
                Justification::centred, false);

    // ---- Mode name after a change ------------------------------------------------------
    if (modeAlpha > 0.0f)
    {
        g.setFont (Fonts::label (R * 0.07f));
        g.setColour (Theme::cyan.withAlpha (jmin (1.0f, modeAlpha * 1.5f)));
        g.drawText (modeText, Rectangle<float> (b.getX(), c.y - R * 0.68f, b.getWidth(), R * 0.1f), Justification::centred, false);
    }
}
