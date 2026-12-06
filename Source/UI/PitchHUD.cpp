#include "PitchHUD.h"
#include "Theme.h"
#include "Fonts.h"

using namespace juce;

namespace
{
    constexpr float innerRadius  = 200.0f;
    constexpr float trackRadius  = 252.0f;
    constexpr float trackWidth   = 22.0f;
    constexpr float sweep        = MathConstants<float>::pi * 0.75f;   // 135 degrees each side

    float centsToAngle (float cents) { return jlimit (-1.0f, 1.0f, cents / 100.0f) * sweep; }
}

PitchHUD::PitchHUD()
{
    addAndMakeVisible (visualizer);
    visualizer.addAndMakeVisible (noteDisplay);

    holdButton.setTooltip ("Freeze the correction meter");
    addAndMakeVisible (holdButton);

    modeButton.setTooltip ("Visualiser mode (or click the circle)");
    modeButton.onClick = [this] { if (onModeButton) onModeButton(); };
    addAndMakeVisible (modeButton);
}

Rectangle<float> PitchHUD::getInnerCircle() const
{
    const float k = s();
    return Rectangle<float> ((design * 0.5f - innerRadius) * k, (design * 0.5f - innerRadius) * k,
                             innerRadius * 2.0f * k, innerRadius * 2.0f * k);
}

void PitchHUD::resized()
{
    const float k = s();
    visualizer.setBounds (getInnerCircle().toNearestInt());
    noteDisplay.setBounds (visualizer.getLocalBounds());
    holdButton.setBounds (Rectangle<float> (262.0f * k, 560.0f * k, 116.0f * k, 38.0f * k).toNearestInt());
    modeButton.setBounds (Rectangle<float> (392.0f * k, 560.0f * k, 38.0f * k, 38.0f * k).toNearestInt());
}

void PitchHUD::setMeter (float cents, float dt)
{
    if (holdButton.getToggleState())
        return;

    cents = jlimit (-100.0f, 100.0f, cents);
    const bool attack = std::abs (cents) > std::abs (meter) || (cents * meter < 0.0f);
    const float tau = attack ? 0.02f : 0.15f;
    meter += (cents - meter) * (1.0f - std::exp (-dt / tau));

    trail[(size_t) trailPos] = meter;
    trailPos = (trailPos + 1) % (int) trail.size();
    repaint();
}

void PitchHUD::paint (Graphics& g)
{
    const float k = s();
    const Point<float> c (design * 0.5f * k, design * 0.5f * k);
    const float tr = trackRadius * k, tw = trackWidth * k;

    // ---- bezel ring hugging the visualiser --------------------------------------------
    {
        Path bezel;
        bezel.addCentredArc (c.x, c.y, (innerRadius + 7.0f) * k, (innerRadius + 7.0f) * k, 0.0f, 0.0f, MathConstants<float>::twoPi, true);
        g.setColour (Theme::bezel);
        g.strokePath (bezel, PathStrokeType (14.0f * k));
        Path rim;
        rim.addCentredArc (c.x, c.y, (innerRadius + 14.0f) * k, (innerRadius + 14.0f) * k, 0.0f, 0.0f, MathConstants<float>::twoPi, true);
        g.setColour (Theme::panelHighlight.withAlpha (0.5f));
        g.strokePath (rim, PathStrokeType (1.0f * k));
        Path lip;
        lip.addCentredArc (c.x, c.y, (innerRadius + 1.0f) * k, (innerRadius + 1.0f) * k, 0.0f, 0.0f, MathConstants<float>::twoPi, true);
        g.setColour (Theme::cyan.withAlpha (0.25f));
        g.strokePath (lip, PathStrokeType (1.2f * k));
    }

    // ---- thick outer track --------------------------------------------------------------
    Path track;
    track.addCentredArc (c.x, c.y, tr, tr, 0.0f, -sweep, sweep, true);
    g.setColour (Colour (0xff0a0d10));
    g.strokePath (track, PathStrokeType (tw, PathStrokeType::curved, PathStrokeType::butt));
    g.setColour (Colours::black.withAlpha (0.6f));
    {
        Path innerEdge, outerEdge;
        innerEdge.addCentredArc (c.x, c.y, tr - tw * 0.5f, tr - tw * 0.5f, 0.0f, -sweep, sweep, true);
        outerEdge.addCentredArc (c.x, c.y, tr + tw * 0.5f, tr + tw * 0.5f, 0.0f, -sweep, sweep, true);
        g.strokePath (outerEdge, PathStrokeType (1.5f * k));
        g.setColour (Theme::panelHighlight.withAlpha (0.45f));
        g.strokePath (innerEdge, PathStrokeType (1.0f * k));
    }

    // ---- ticks ---------------------------------------------------------------------------
    for (int cents = -100; cents <= 100; cents += 10)
    {
        const bool major = cents % 50 == 0;
        const float a = centsToAngle ((float) cents);
        const auto p1 = c.getPointOnCircumference (tr + tw * 0.5f + 2.0f * k, a);
        const auto p2 = c.getPointOnCircumference (tr + tw * 0.5f + (major ? 9.0f : 5.0f) * k, a);
        g.setColour (major ? Theme::label.withAlpha (0.7f) : Theme::dim.withAlpha (0.6f));
        g.drawLine ({ p1, p2 }, (major ? 1.6f : 1.0f) * k);
    }

    // ---- labels ----------------------------------------------------------------------------
    g.setFont (Fonts::value (21.0f * k));
    for (int cents : { -100, -50, 50, 100 })
    {
        const auto p = c.getPointOnCircumference (tr + 30.0f * k, centsToAngle ((float) cents));
        g.setColour (Theme::dim.brighter (0.3f));
        g.drawText (String (std::abs (cents)), Rectangle<float> (56.0f * k, 26.0f * k).withCentre (p), Justification::centred, false);
    }
    g.setColour (Theme::label);
    g.drawText ("0", Rectangle<float> (56.0f * k, 26.0f * k).withCentre (c.getPointOnCircumference (tr + 42.0f * k, 0.0f)),
                Justification::centred, false);

    g.setFont (Fonts::get (Fonts::Weight::regular, 32.0f * k));
    g.setColour (Theme::orange.withAlpha (0.9f));
    g.drawText (String::fromUTF8 ("\xe2\x88\x92"), Rectangle<float> (30.0f * k, 26.0f * k).withCentre (c.getPointOnCircumference (tr, -sweep - 0.13f)),
                Justification::centred, false);
    g.setColour (Theme::cyan);
    g.drawText ("+", Rectangle<float> (30.0f * k, 26.0f * k).withCentre (c.getPointOnCircumference (tr, sweep + 0.13f)),
                Justification::centred, false);

    // ---- correction arcs: trail, glow, body ------------------------------------------------
    auto arcFor = [&] (float value)
    {
        Path p;
        const float a = centsToAngle (value);
        p.addCentredArc (c.x, c.y, tr, tr, 0.0f, jmin (0.0f, a), jmax (0.0f, a), true);
        return p;
    };

    auto gradientFor = [&] (float value)
    {
        const auto end = c.getPointOnCircumference (tr, centsToAngle (value));
        const auto top = c.getPointOnCircumference (tr, 0.0f);
        return value < 0.0f ? ColourGradient (Theme::orange, top.x, top.y, Theme::orangeDeep, end.x, end.y, false)
                            : ColourGradient (Theme::cyan, top.x, top.y, Theme::teal, end.x, end.y, false);
    };

    for (size_t i = 0; i < trail.size(); ++i)
    {
        const int age = ((int) trail.size() + trailPos - 1 - (int) i) % (int) trail.size();
        const float v = trail[(size_t) age];
        if (std::abs (v) < 0.5f) continue;
        const float alpha = 0.05f * (1.0f - (float) i / (float) trail.size());
        g.setColour ((v < 0.0f ? Theme::orange : Theme::cyanGlow).withAlpha (alpha));
        g.strokePath (arcFor (v), PathStrokeType (tw * 1.6f, PathStrokeType::curved, PathStrokeType::butt));
    }

    if (std::abs (meter) > 0.3f)
    {
        const auto arc = arcFor (meter);
        const auto glowColour = meter < 0.0f ? Theme::orange : Theme::cyanGlow;
        for (int i = 3; i >= 1; --i)
        {
            g.setColour (glowColour.withAlpha (0.08f));
            g.strokePath (arc, PathStrokeType (tw + (float) i * 7.0f * k, PathStrokeType::curved, PathStrokeType::butt));
        }
        g.setGradientFill (gradientFor (meter));
        g.strokePath (arc, PathStrokeType (tw * 0.82f, PathStrokeType::curved, PathStrokeType::butt));
    }

    // ---- 0 marker: small cyan downward triangle at 12 o'clock ---------------------------------
    {
        const float tipY = c.y - tr - tw * 0.5f - 2.0f * k;
        Path tri;
        tri.addTriangle (c.x - 8.0f * k, tipY - 13.0f * k, c.x + 8.0f * k, tipY - 13.0f * k, c.x, tipY);
        g.setColour (Theme::cyanGlow.withAlpha (0.3f));
        g.strokePath (tri, PathStrokeType (3.0f * k));
        g.setColour (Theme::cyan);
        g.fillPath (tri);
    }
}
