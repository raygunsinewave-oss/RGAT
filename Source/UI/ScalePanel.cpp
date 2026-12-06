#include "ScalePanel.h"
#include "Theme.h"
#include "Fonts.h"
#include "../PluginProcessor.h"

using namespace juce;

//==============================================================================
ScaleToolsBar::ScaleToolsBar (RaygunAudioProcessor& p) : processor (p)
{
    using Action = RaygunAudioProcessor::ScaleAction;
    setMajor.onClick  = [this] { processor.applyScaleAction (Action::setMajor); };
    setMinor.onClick  = [this] { processor.applyScaleAction (Action::setMinor); };
    setAll.onClick    = [this] { processor.applyScaleAction (Action::setAll); };
    bypassAll.onClick = [this] { processor.applyScaleAction (Action::bypassAll); };
    removeAll.onClick = [this] { processor.applyScaleAction (Action::removeAll); };

    setMajor.setTooltip ("Major scale in the current key, all notes restored");
    setMinor.setTooltip ("Natural minor scale in the current key, all notes restored");
    setAll.setTooltip ("Chromatic: every note enabled, no bypasses");
    bypassAll.setTooltip ("Bypass every note (click again to clear)");
    removeAll.setTooltip ("Remove every note (then add notes back on the keyboard or table)");
    targetNotes.setTooltip ("MIDI notes set the target pitch");
    learnScale.setTooltip ("Play notes on MIDI to build a Custom scale");
    allOctaves.setTooltip ("A MIDI note targets that pitch in any octave (nearest to the voice)");
    ignoreVibrato.setTooltip ("Choose the target from the held note, so vibrato never flips it to a neighbour");

    for (auto* b : { &setMajor, &setMinor, &setAll, &bypassAll, &removeAll })
        addAndMakeVisible (*b);
    for (auto* t : { &targetNotes, &learnScale, &allOctaves, &ignoreVibrato })
        addAndMakeVisible (*t);

    targetAttachment  = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, ParamIDs::midiControl, targetNotes);
    learnAttachment   = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, ParamIDs::learnScale, learnScale);
    octavesAttachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, ParamIDs::midiAllOctaves, allOctaves);
    ignoreAttachment  = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, ParamIDs::ignoreVibrato, ignoreVibrato);
}

void ScaleToolsBar::resized()
{
    auto b = getLocalBounds();
    const float s = (float) getHeight() / 40.0f;
    auto take = [&] (int w) { auto r = b.removeFromLeft (roundToInt (w * s)); b.removeFromLeft (roundToInt (6 * s)); return r; };

    for (auto* btn : { &setMajor, &setMinor, &setAll, &bypassAll, &removeAll })
        btn->setBounds (take (104).reduced (0, roundToInt (4 * s)));

    b.removeFromLeft (roundToInt (14 * s));
    midiLabel = take (44);
    targetNotes.setBounds (take (130).reduced (0, roundToInt (4 * s)));
    learnScale.setBounds (take (124).reduced (0, roundToInt (4 * s)));
    allOctaves.setBounds (take (124).reduced (0, roundToInt (4 * s)));

    b.removeFromLeft (roundToInt (14 * s));
    targetingLabel = take (96);
    ignoreVibrato.setBounds (take (150).reduced (0, roundToInt (4 * s)));
}

void ScaleToolsBar::paint (Graphics& g)
{
    const float s = (float) getHeight() / 40.0f;
    g.setFont (Fonts::label (11.0f * s));
    g.setColour (Theme::label);
    g.drawText ("MIDI", midiLabel, Justification::centredRight, false);
    g.drawText ("TARGETING", targetingLabel, Justification::centredRight, false);
}

//==============================================================================
NoteTable::NoteTable (RaygunAudioProcessor& p) : processor (p)
{
    setTooltip ("BYPASS: let a note through uncorrected. REMOVE: take a note out of the scale. Arrows change the key.");
}

void NoteTable::setState (int newKey, uint16_t allowedMask, uint16_t bypassMask, int litPc)
{
    if (newKey != key || allowedMask != allowed || bypassMask != bypassed || litPc != lit)
    {
        key = newKey;
        allowed = allowedMask;
        bypassed = bypassMask;
        lit = litPc;
        repaint();
    }
}

Rectangle<float> NoteTable::cell (int row, int column) const
{
    const auto b = getLocalBounds().toFloat();
    const float labelW = b.getWidth() * 0.075f;
    const float colW = (b.getWidth() - labelW) / 12.0f;
    const float rowH = b.getHeight() / 4.0f;
    if (column < 0)
        return { b.getX(), b.getY() + row * rowH, labelW, rowH };
    return { b.getX() + labelW + column * colW, b.getY() + row * rowH, colW, rowH };
}

Rectangle<float> NoteTable::arrowArea (bool right) const
{
    auto c = cell (0, -1);
    return right ? c.removeFromRight (c.getWidth() * 0.5f) : c.removeFromLeft (c.getWidth() * 0.5f);
}

void NoteTable::mouseUp (const MouseEvent& e)
{
    if (arrowArea (false).contains (e.position) || arrowArea (true).contains (e.position))
    {
        const int delta = arrowArea (true).contains (e.position) ? 1 : -1;
        processor.setParameterValue (ParamIDs::key, (float) (((key + delta) % 12 + 12) % 12));
        return;
    }

    for (int col = 0; col < 12; ++col)
    {
        const int pc = (key + col) % 12;
        if (cell (2, col).contains (e.position)) { processor.toggleNoteBypass (pc); return; }
        if (cell (3, col).contains (e.position)) { processor.toggleNoteRemove (pc); return; }
    }
}

void NoteTable::paint (Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    const float rowH = b.getHeight() / 4.0f;
    const float s = rowH / 24.0f;

    Path frame;
    frame.addRoundedRectangle (b, 8.0f * s);
    g.setColour (Theme::well);
    g.fillPath (frame);
    Theme::drawInnerShadow (g, frame, 4.0f * s, 0.8f);

    // arrows
    for (bool right : { false, true })
    {
        const auto a = arrowArea (right).reduced (6.0f * s, 5.0f * s);
        const float t = jmin (a.getWidth(), a.getHeight()) * 0.4f;
        const auto c = a.getCentre();
        Path tri;
        if (right) tri.addTriangle (c.x - t * 0.6f, c.y - t, c.x - t * 0.6f, c.y + t, c.x + t, c.y);
        else       tri.addTriangle (c.x + t * 0.6f, c.y - t, c.x + t * 0.6f, c.y + t, c.x - t, c.y);
        g.setColour (Theme::label);
        g.fillPath (tri);
    }

    // row labels
    g.setFont (Fonts::label (10.5f * s));
    const char* labels[] = { "", "CENTS", "BYPASS", "REMOVE" };
    for (int row = 1; row < 4; ++row)
    {
        g.setColour (row == 2 ? Theme::orange : Theme::label);
        g.drawText (labels[row], cell (row, -1).reduced (8.0f * s, 0.0f), Justification::centredRight, false);
    }

    for (int col = 0; col < 12; ++col)
    {
        const int pc = (key + col) % 12;
        const bool inScale = (allowed & (1u << pc)) != 0;
        const bool isBypassed = (bypassed & (1u << pc)) != 0;

        // note name
        g.setFont (Fonts::label (13.0f * s));
        g.setColour (pc == lit ? Theme::cyan : (inScale ? Theme::label : Theme::dim));
        g.drawText (getKeyNames()[pc], cell (0, col), Justification::centred, false);

        // cents from the root
        g.setFont (Fonts::value (11.5f * s));
        g.setColour (Theme::dim.brighter (0.4f));
        g.drawText (String (col * 100), cell (1, col), Justification::centred, false);

        auto drawButton = [&] (Rectangle<float> r, bool on, Colour onColour)
        {
            r = r.reduced (r.getWidth() * 0.14f, r.getHeight() * 0.2f);
            g.setColour (on ? onColour : Theme::pill.brighter (0.06f));
            g.fillRoundedRectangle (r, 2.5f * s);
            if (on)
            {
                g.setColour (onColour.brighter (0.4f).withAlpha (0.5f));
                g.fillRoundedRectangle (r.withHeight (r.getHeight() * 0.35f), 2.5f * s);
            }
            g.setColour (Colours::black.withAlpha (0.6f));
            g.drawRoundedRectangle (r, 2.5f * s, 1.0f);
        };
        drawButton (cell (2, col), isBypassed, Theme::orange);
        drawButton (cell (3, col), ! inScale, Theme::label.withAlpha (0.85f));
    }

    // column separators
    g.setColour (Theme::panelHighlight.withAlpha (0.25f));
    for (int col = 0; col <= 12; ++col)
        g.drawVerticalLine (roundToInt (cell (0, col).getX()), b.getY() + 4.0f * s, b.getBottom() - 4.0f * s);
}
