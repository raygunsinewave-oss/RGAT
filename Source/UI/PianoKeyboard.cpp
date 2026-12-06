#include "PianoKeyboard.h"
#include "Theme.h"
#include "Fonts.h"

using namespace juce;

namespace
{
    const int whiteSemitones[7] = { 0, 2, 4, 5, 7, 9, 11 };
}

PianoKeyboard::PianoKeyboard()
{
    setTooltip ("Click a key to remove/restore it (KEYBOARD EDIT: REMOVE) or bypass it (BYPASS). Scroll for more octaves.");
}

int PianoKeyboard::whiteIndexToNote (int w)
{
    return lowestNote + (w / 7) * 12 + whiteSemitones[w % 7];
}

bool PianoKeyboard::hasBlackAfter (int w)
{
    const int i = w % 7;
    return i != 2 && i != 6;   // no black key after E and B
}

void PianoKeyboard::setState (uint16_t allowedMask, uint16_t bypassMask, int litNote, const std::array<uint32_t, 4>& midiNotes)
{
    if (allowedMask != allowed || bypassMask != bypassed || litNote != lit || midiNotes != midi)
    {
        allowed = allowedMask;
        bypassed = bypassMask;
        lit = litNote;
        midi = midiNotes;
        repaint();
    }
}

Rectangle<float> PianoKeyboard::scrollArea() const
{
    auto b = getLocalBounds().toFloat();
    return b.removeFromTop (b.getHeight() * 0.075f).reduced (2.0f, 1.0f);
}

Rectangle<float> PianoKeyboard::keyArea() const
{
    auto b = getLocalBounds().toFloat();
    b.removeFromTop (b.getHeight() * 0.075f + 4.0f);
    return b;
}

float PianoKeyboard::whiteWidth() const
{
    return keyArea().getWidth() / (float) visibleWhiteKeys;
}

Rectangle<float> PianoKeyboard::whiteKeyRect (int w) const
{
    const auto area = keyArea();
    const float ww = whiteWidth();
    return { area.getX() + ((float) w - offset) * ww, area.getY(), ww, area.getHeight() };
}

Rectangle<float> PianoKeyboard::blackKeyRect (int w) const
{
    const auto white = whiteKeyRect (w);
    const float bw = white.getWidth() * 0.6f;
    return { white.getRight() - bw * 0.5f, white.getY(), bw, white.getHeight() * 0.6f };
}

int PianoKeyboard::noteAt (Point<float> p) const
{
    if (! keyArea().contains (p))
        return -1;

    for (int w = 0; w < numWhiteKeys; ++w)
        if (hasBlackAfter (w) && blackKeyRect (w).contains (p))
            return whiteIndexToNote (w) + 1;

    for (int w = 0; w < numWhiteKeys; ++w)
        if (whiteKeyRect (w).contains (p))
            return whiteIndexToNote (w);

    return -1;
}

void PianoKeyboard::setOffset (float newOffset)
{
    offset = jlimit (0.0f, (float) (numWhiteKeys - visibleWhiteKeys), newOffset);
    repaint();
}

void PianoKeyboard::mouseDown (const MouseEvent& e)
{
    if (scrollArea().expanded (0.0f, 3.0f).contains (e.position))
    {
        draggingScroll = true;
        dragStartX = e.position.x;
        dragStartOffset = offset;
        return;
    }

    draggingScroll = false;
    const int note = noteAt (e.position);
    if (note >= 0 && onNoteClicked)
        onNoteClicked (note % 12);
}

void PianoKeyboard::mouseDrag (const MouseEvent& e)
{
    if (! draggingScroll)
        return;
    const float keysPerPixel = (float) numWhiteKeys / scrollArea().getWidth();
    setOffset (dragStartOffset + (e.position.x - dragStartX) * keysPerPixel);
}

void PianoKeyboard::mouseWheelMove (const MouseEvent&, const MouseWheelDetails& wheel)
{
    const float delta = std::abs (wheel.deltaX) > std::abs (wheel.deltaY) ? -wheel.deltaX : wheel.deltaY;
    setOffset (offset - delta * 6.0f);
}

void PianoKeyboard::paint (Graphics& g)
{
    const auto area = keyArea();
    const float s = (float) getHeight() / 214.0f;

    // ---- scroll strip --------------------------------------------------------------
    {
        const auto strip = scrollArea();
        g.setColour (Theme::pill);
        g.fillRoundedRectangle (strip, strip.getHeight() * 0.5f);
        const float x0 = strip.getX() + strip.getWidth() * offset / (float) numWhiteKeys;
        const float w  = strip.getWidth() * (float) visibleWhiteKeys / (float) numWhiteKeys;
        g.setColour (Theme::cyan.withAlpha (0.55f));
        g.fillRoundedRectangle (Rectangle<float> (x0, strip.getY(), w, strip.getHeight()).reduced (1.0f), strip.getHeight() * 0.4f);
    }

    Graphics::ScopedSaveState save (g);
    g.reduceClipRegion (area.toNearestInt());

    auto isMidi = [this] (int note) { return note >= 0 && note < 128 && (midi[(size_t) (note >> 5)] & (1u << (note & 31))) != 0; };

    // ---- white keys --------------------------------------------------------------------
    for (int w = 0; w < numWhiteKeys; ++w)
    {
        auto r = whiteKeyRect (w);
        if (r.getRight() < area.getX() || r.getX() > area.getRight())
            continue;

        const int note = whiteIndexToNote (w);
        const int pc = note % 12;
        const bool inScale = (allowed & (1u << pc)) != 0;
        const bool on = note == lit || isMidi (note);
        auto key = r.reduced (1.0f, 0.0f);

        Path p;
        p.addRoundedRectangle (key.getX(), key.getY(), key.getWidth(), key.getHeight(), 4.0f * s, 4.0f * s, false, false, true, true);

        if (on)
            g.setGradientFill (ColourGradient (Theme::cyanGlow, 0.0f, key.getY(), Theme::cyan, 0.0f, key.getBottom(), false));
        else if (inScale)
            g.setGradientFill (ColourGradient (Colour (0xffeef1f4), 0.0f, key.getY(), Colour (0xffc3cad1), 0.0f, key.getBottom(), false));
        else
            g.setGradientFill (ColourGradient (Colour (0xff7d858d), 0.0f, key.getY(), Colour (0xff5d646b), 0.0f, key.getBottom(), false));
        g.fillPath (p);

        g.setColour (Colours::black.withAlpha (0.55f));
        g.strokePath (p, PathStrokeType (1.0f));

        if ((bypassed & (1u << pc)) != 0)
        {
            g.setColour (Theme::orange);
            g.fillRoundedRectangle (key.withTop (key.getBottom() - 9.0f * s).reduced (4.0f * s, 2.0f * s), 2.0f * s);
        }

        if (pc == 0)
        {
            g.setFont (Fonts::label (11.0f * s));
            g.setColour (on ? Theme::bezel : Colour (0xff4a525a));
            g.drawText ("C" + String (note / 12 - 1), key.withTop (key.getBottom() - 30.0f * s), Justification::centred, false);
        }
    }

    // ---- black keys (glossy) -------------------------------------------------------------
    for (int w = 0; w < numWhiteKeys; ++w)
    {
        if (! hasBlackAfter (w))
            continue;
        auto r = blackKeyRect (w);
        if (r.getRight() < area.getX() || r.getX() > area.getRight())
            continue;

        const int note = whiteIndexToNote (w) + 1;
        const int pc = note % 12;
        const bool inScale = (allowed & (1u << pc)) != 0;
        const bool on = note == lit || isMidi (note);

        DropShadow (Colours::black.withAlpha (0.6f), roundToInt (5.0f * s), { roundToInt (2.0f * s), roundToInt (3.0f * s) })
            .drawForRectangle (g, r.toNearestInt());

        Path p;
        p.addRoundedRectangle (r.getX(), r.getY(), r.getWidth(), r.getHeight(), 3.0f * s, 3.0f * s, false, false, true, true);

        if (on)
            g.setGradientFill (ColourGradient (Theme::cyanGlow, 0.0f, r.getY(), Theme::cyan.darker (0.3f), 0.0f, r.getBottom(), false));
        else if (inScale)
            g.setGradientFill (ColourGradient (Colour (0xff30363d), 0.0f, r.getY(), Colour (0xff0b0d0f), 0.0f, r.getBottom(), false));
        else
            g.setGradientFill (ColourGradient (Colour (0xff6e757c), 0.0f, r.getY(), Colour (0xff535960), 0.0f, r.getBottom(), false));
        g.fillPath (p);

        // gloss
        auto gloss = r.reduced (r.getWidth() * 0.18f, 0.0f).withHeight (r.getHeight() * 0.55f).translated (0.0f, r.getHeight() * 0.05f);
        g.setGradientFill (ColourGradient (Colours::white.withAlpha (on ? 0.35f : 0.18f), 0.0f, gloss.getY(),
                                           Colours::transparentWhite, 0.0f, gloss.getBottom(), false));
        g.fillRoundedRectangle (gloss, 2.0f * s);

        if ((bypassed & (1u << pc)) != 0)
        {
            g.setColour (Theme::orange);
            g.fillRoundedRectangle (r.withTop (r.getBottom() - 8.0f * s).reduced (3.0f * s, 2.0f * s), 2.0f * s);
        }

        g.setColour (Colours::black);
        g.strokePath (p, PathStrokeType (1.0f));
    }

    // shadow under the key-bed lip
    g.setGradientFill (ColourGradient (Colours::black.withAlpha (0.45f), 0.0f, area.getY(), Colours::transparentBlack, 0.0f, area.getY() + 10.0f * s, false));
    g.fillRect (area.withHeight (10.0f * s));
}
