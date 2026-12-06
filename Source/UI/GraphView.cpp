#include "GraphView.h"
#include "Theme.h"
#include "Fonts.h"
#include "../DSP/DspCommon.h"
#include <cmath>

using namespace juce;

GraphView::GraphView()
    : input ((size_t) historySize, noPitch),
      output ((size_t) historySize, noPitch)
{
    setOpaque (true);
}

void GraphView::push (bool voiced, float inputMidi, float outputMidi)
{
    input[(size_t) writePos]  = voiced ? inputMidi : noPitch;
    output[(size_t) writePos] = voiced ? outputMidi : noPitch;
    writePos = (writePos + 1) % historySize;

    // Follow the recent average pitch slowly.
    float sum = 0.0f;
    int n = 0;
    for (int i = 0; i < 90; ++i)
    {
        const float v = output[(size_t) ((writePos - 1 - i + historySize) % historySize)];
        if (v > noPitch) { sum += v; ++n; }
    }
    if (n > 10)
        centre += (sum / (float) n - centre) * 0.04f;

    if (isVisible())
        repaint();
}

void GraphView::setScale (uint16_t allowedMask, uint16_t bypassMask)
{
    allowed = allowedMask;
    bypassed = bypassMask;
}

void GraphView::paint (Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    const float s = jmin (bounds.getWidth() / 725.0f, bounds.getHeight() / 300.0f);

    Path frame;
    frame.addRoundedRectangle (bounds, 14.0f * s);
    g.setColour (Theme::well);
    g.fillPath (frame);

    Graphics::ScopedSaveState save (g);
    g.reduceClipRegion (frame);

    auto plot = bounds.reduced (10.0f * s);
    auto header = plot.removeFromTop (28.0f * s);
    auto labels = plot.removeFromLeft (52.0f * s);

    g.setFont (Fonts::label (12.0f * s));
    g.setColour (Theme::label);
    g.drawText ("PITCH GRAPH", header.withTrimmedLeft (6.0f * s), Justification::centredLeft, false);

    {   // legend
        auto legend = header.removeFromRight (260.0f * s);
        auto item = [&] (Colour colour, const String& text, Rectangle<float> r)
        {
            g.setColour (colour);
            g.fillRoundedRectangle (r.removeFromLeft (18.0f * s).withSizeKeepingCentre (18.0f * s, 3.0f * s), 1.5f * s);
            g.setColour (Theme::label);
            g.drawText (text, r.withTrimmedLeft (6.0f * s), Justification::centredLeft, false);
        };
        item (Theme::orange, "DETECTED", legend.removeFromLeft (120.0f * s));
        item (Theme::cyan, "CORRECTED", legend);
    }

    // ---- note lanes (clipped to the plot + label column, below the header) ---------------
    Graphics::ScopedSaveState plotClip (g);
    g.reduceClipRegion (plot.getUnion (labels).toNearestInt());

    const float semitones = 14.0f;
    const float top = centre + semitones * 0.5f;
    const float laneH = plot.getHeight() / semitones;
    auto yFor = [&] (float midi) { return plot.getY() + (top - midi) * laneH; };

    for (int n = (int) std::floor (top - semitones) - 1; n <= (int) std::ceil (top) + 1; ++n)
    {
        const float y = yFor ((float) n + 0.5f);
        const auto lane = Rectangle<float> (plot.getX(), y, plot.getWidth(), laneH);
        const int pc = ((n % 12) + 12) % 12;
        const bool inScale = (allowed & (1u << pc)) != 0;
        const bool isBlack = pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;

        g.setColour (inScale ? Colour (isBlack ? 0xff151a20 : 0xff1a2027) : Colour (0xff0c0f12));
        g.fillRect (lane.reduced (0.0f, 0.5f));

        if (inScale || pc == 0)
        {
            g.setFont (Fonts::value (jmin (13.0f * s, laneH * 0.8f)));
            g.setColour ((bypassed & (1u << pc)) != 0 ? Theme::orange : (inScale ? Theme::label : Theme::dim));
            g.drawText (String (raygun::pitchClassName (pc)) + String (n / 12 - 1),
                        Rectangle<float> (labels.getX(), y, labels.getWidth() - 6.0f * s, laneH), Justification::centredRight, false);
        }
    }

    // time grid: one line per second
    g.setColour (Theme::panelHighlight.withAlpha (0.25f));
    for (int sec = 1; sec < 8; ++sec)
    {
        const float x = plot.getRight() - plot.getWidth() * (float) sec * 60.0f / (float) historySize;
        g.drawVerticalLine (roundToInt (x), plot.getY(), plot.getBottom());
    }

    // ---- curves --------------------------------------------------------------------------------
    auto buildPath = [&] (const std::vector<float>& data)
    {
        Path p;
        bool drawing = false;
        for (int i = 0; i < historySize; ++i)
        {
            const float v = data[(size_t) ((writePos + i) % historySize)];
            const float x = plot.getX() + plot.getWidth() * (float) i / (float) (historySize - 1);
            if (v <= noPitch) { drawing = false; continue; }
            const float y = jlimit (plot.getY() - 20.0f, plot.getBottom() + 20.0f, yFor (v));
            if (! drawing) { p.startNewSubPath (x, y); drawing = true; }
            else           p.lineTo (x, y);
        }
        return p;
    };

    const auto detected = buildPath (input);
    const auto corrected = buildPath (output);

    g.setColour (Theme::orange.withAlpha (0.85f));
    g.strokePath (detected, PathStrokeType (2.0f * s, PathStrokeType::curved, PathStrokeType::rounded));

    g.setColour (Theme::cyanGlow.withAlpha (0.18f));
    g.strokePath (corrected, PathStrokeType (7.0f * s, PathStrokeType::curved, PathStrokeType::rounded));
    g.setColour (Theme::cyan);
    g.strokePath (corrected, PathStrokeType (2.6f * s, PathStrokeType::curved, PathStrokeType::rounded));

    Theme::drawInnerShadow (g, frame, 6.0f * s, 0.9f);
}
