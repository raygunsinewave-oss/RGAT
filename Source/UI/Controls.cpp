#include "Controls.h"
#include "Theme.h"
#include "Fonts.h"

using namespace juce;

//==============================================================================
TextToggle::TextToggle (const String& offText, const String& onText)
    : Button (offText), offLabel (offText), onLabel (onText.isEmpty() ? offText : onText)
{
    setClickingTogglesState (true);
}

void TextToggle::paintButton (Graphics& g, bool highlighted, bool down)
{
    auto r = getLocalBounds().toFloat().reduced (1.5f);
    const float corner = r.getHeight() * 0.5f;
    const bool on = getToggleState();
    const bool enabled = isEnabled();

    Path p;
    p.addRoundedRectangle (r, corner);

    if (on && enabled)
    {
        // soft cyan glow around an active toggle
        for (int i = 3; i >= 1; --i)
        {
            g.setColour (Theme::cyanGlow.withAlpha (0.06f));
            g.strokePath (p, PathStrokeType ((float) i * r.getHeight() * 0.09f));
        }
    }

    g.setColour (down ? Theme::pill.brighter (0.1f) : Theme::pill);
    g.fillPath (p);
    Theme::drawInnerShadow (g, p, r.getHeight() * 0.1f, 0.8f);

    g.setColour (on && enabled ? Theme::cyan : (highlighted ? Theme::dim.brighter (0.3f) : Theme::panelHighlight));
    g.strokePath (p, PathStrokeType (jmax (1.0f, r.getHeight() * (on ? 0.06f : 0.035f))));

    g.setFont (Fonts::label (r.getHeight() * 0.42f));
    g.setColour (! enabled ? Theme::dim.darker (0.3f) : (on ? Theme::cyan : (highlighted ? Theme::label : Theme::dim)));
    g.drawText (on ? onLabel : offLabel, r, Justification::centred, false);
}

//==============================================================================
PillSwitch::PillSwitch (const String& l, const String& r) : Button (l + "/" + r), left (l), right (r)
{
    setClickingTogglesState (true);
}

void PillSwitch::paintButton (Graphics& g, bool highlighted, bool)
{
    auto b = getLocalBounds().toFloat();
    const float h = b.getHeight();
    const auto font = Fonts::label (h * 0.5f);
    const float labelW = jmax (Fonts::textWidth (font, left), Fonts::textWidth (font, right)) + h * 0.4f;
    const bool on = getToggleState();   // false = left (AUTO), true = right (GRAPH)

    auto leftArea = b.removeFromLeft (labelW);
    auto rightArea = b.removeFromRight (labelW);
    auto track = b.reduced (h * 0.1f, h * 0.12f);

    g.setFont (font);
    g.setColour (! on ? Theme::cyan : Theme::dim);
    g.drawText (left, leftArea, Justification::centred, false);
    g.setColour (on ? Theme::cyan : Theme::dim);
    g.drawText (right, rightArea, Justification::centred, false);

    Path p;
    p.addRoundedRectangle (track, track.getHeight() * 0.5f);
    g.setColour (Theme::pill);
    g.fillPath (p);
    Theme::drawInnerShadow (g, p, track.getHeight() * 0.12f, 0.9f);
    g.setColour (highlighted ? Theme::cyan.withAlpha (0.5f) : Theme::panelHighlight.withAlpha (0.7f));
    g.strokePath (p, PathStrokeType (1.0f));

    const float d = track.getHeight() - h * 0.12f;
    const float x = on ? track.getRight() - d - h * 0.06f : track.getX() + h * 0.06f;
    auto thumb = Rectangle<float> (x, track.getCentreY() - d * 0.5f, d, d);
    g.setColour (Theme::cyanGlow.withAlpha (0.25f));
    g.fillEllipse (thumb.expanded (d * 0.18f));
    g.setGradientFill (ColourGradient (Theme::cyanGlow, thumb.getX(), thumb.getY(), Theme::cyan.darker (0.2f), thumb.getRight(), thumb.getBottom(), false));
    g.fillEllipse (thumb);
}

//==============================================================================
VerticalSwitch::VerticalSwitch (AudioProcessorValueTreeState& apvts, const String& paramID,
                                const String& t, const String& topOption, const String& bottomOption)
    : title (t.toUpperCase()), top (topOption.toUpperCase()), bottom (bottomOption.toUpperCase())
{
    auto* param = apvts.getParameter (paramID);
    jassert (param != nullptr);
    attachment = std::make_unique<ParameterAttachment> (*param, [this] (float v)
    {
        index = v >= 0.5f ? 1 : 0;
        repaint();
    });
    attachment->sendInitialUpdate();
    setTooltip (t + ": click to switch between " + topOption + " and " + bottomOption);
}

void VerticalSwitch::mouseUp (const MouseEvent& e)
{
    if (getLocalBounds().contains (e.getPosition()))
        attachment->setValueAsCompleteGesture (index == 0 ? 1.0f : 0.0f);
}

void VerticalSwitch::paint (Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    const float s = b.getWidth() / 150.0f;
    Theme::drawModule (g, b.reduced (2.0f), 10.0f * s, s);

    auto inner = b.reduced (12.0f * s, 10.0f * s);
    auto titleArea = inner.removeFromTop (38.0f * s);
    g.setFont (Fonts::label (12.0f * s));
    g.setColour (Theme::label);
    g.drawFittedText (title, titleArea.toNearestInt(), Justification::centred, 2, 0.9f);

    inner.removeFromTop (6.0f * s);
    auto slot = inner.removeFromLeft (30.0f * s).withSizeKeepingCentre (22.0f * s, jmin (inner.getHeight(), 120.0f * s));

    // recessed slot with a metal thumb
    Path p;
    p.addRoundedRectangle (slot, slot.getWidth() * 0.5f);
    g.setColour (Theme::pill);
    g.fillPath (p);
    Theme::drawInnerShadow (g, p, 3.0f * s, 0.9f);
    g.setColour (Theme::panelHighlight.withAlpha (0.6f));
    g.strokePath (p, PathStrokeType (1.0f));

    const float th = slot.getHeight() * 0.46f;
    auto thumb = Rectangle<float> (slot.getX() + 2.5f * s, index == 0 ? slot.getY() + 2.5f * s : slot.getBottom() - th - 2.5f * s,
                                   slot.getWidth() - 5.0f * s, th);
    g.setGradientFill (ColourGradient (Theme::panelTop.brighter (0.25f), thumb.getX(), thumb.getY(),
                                       Theme::panelBottom, thumb.getX(), thumb.getBottom(), false));
    g.fillRoundedRectangle (thumb, thumb.getWidth() * 0.45f);
    g.setColour (Theme::cyan.withAlpha (0.8f));
    g.fillRoundedRectangle (thumb.withSizeKeepingCentre (thumb.getWidth() * 0.5f, 2.0f * s), 1.0f * s);

    // options with LED dots
    auto opts = inner.withTrimmedLeft (8.0f * s);
    auto topArea = Rectangle<float> (opts.getX(), slot.getY(), opts.getWidth(), slot.getHeight() * 0.5f);
    auto botArea = Rectangle<float> (opts.getX(), slot.getCentreY(), opts.getWidth(), slot.getHeight() * 0.5f);

    auto drawOption = [&] (Rectangle<float> area, const String& text, bool active)
    {
        const float led = 7.0f * s;
        auto ledR = Rectangle<float> (area.getX(), area.getCentreY() - led * 0.5f, led, led);
        if (active)
        {
            g.setColour (Theme::cyanGlow.withAlpha (0.3f));
            g.fillEllipse (ledR.expanded (led * 0.6f));
            g.setColour (Theme::cyan);
        }
        else
        {
            g.setColour (Theme::bezel);
        }
        g.fillEllipse (ledR);
        g.setColour (Colours::black.withAlpha (0.6f));
        g.drawEllipse (ledR, 0.8f);

        g.setFont (Fonts::label (11.0f * s));
        g.setColour (active ? Theme::cyan : Theme::dim);
        g.drawFittedText (text, area.withTrimmedLeft (led + 6.0f * s).toNearestInt(), Justification::centredLeft, 1, 0.75f);
    };

    drawOption (topArea, top, index == 0);
    drawOption (botArea, bottom, index == 1);
}

//==============================================================================
IconButton::IconButton (Icon i) : Button ("icon"), icon (i) {}

void IconButton::paintButton (Graphics& g, bool highlighted, bool down)
{
    auto b = getLocalBounds().toFloat().reduced (2.0f);
    const float d = jmin (b.getWidth(), b.getHeight());
    auto c = b.withSizeKeepingCentre (d, d);
    const auto colour = down ? Theme::cyanGlow : (highlighted ? Theme::cyanGlow : Theme::cyan);
    const float stroke = jmax (1.2f, d * 0.07f);

    if (highlighted)
    {
        g.setColour (Theme::cyanGlow.withAlpha (0.15f));
        g.fillEllipse (c);
    }

    g.setColour (colour);
    g.drawEllipse (c.reduced (stroke * 0.5f), stroke);

    const auto centre = c.getCentre();
    const float r = d * 0.5f;

    if (icon == Icon::gear)
    {
        Path gear;
        const int teeth = 8;
        for (int i = 0; i < teeth * 2; ++i)
        {
            const float a0 = MathConstants<float>::twoPi * (float) i / (float) (teeth * 2);
            const float a1 = MathConstants<float>::twoPi * (float) (i + 1) / (float) (teeth * 2);
            const float rad = (i % 2 == 0) ? r * 0.56f : r * 0.42f;
            const auto p0 = centre.getPointOnCircumference (rad, a0);
            const auto p1 = centre.getPointOnCircumference (rad, a1);
            if (i == 0) gear.startNewSubPath (p0); else gear.lineTo (p0);
            gear.lineTo (p1);
        }
        gear.closeSubPath();
        g.strokePath (gear, PathStrokeType (stroke * 0.8f, PathStrokeType::mitered));
        g.drawEllipse (Rectangle<float> (r * 0.36f, r * 0.36f).withCentre (centre), stroke * 0.8f);
    }
    else if (icon == Icon::help)
    {
        g.setFont (Fonts::get (Fonts::Weight::semiBold, d * 0.62f));
        g.drawText ("?", c.translated (0.0f, d * 0.02f), Justification::centred, false);
    }
    else
    {
        // visualiser: three concentric arcs (a stylised ripple)
        for (int i = 1; i <= 3; ++i)
        {
            Path arc;
            const float rr = r * 0.18f * (float) i;
            arc.addCentredArc (centre.x, centre.y, rr, rr, 0.0f, -2.2f, 2.2f, true);
            g.strokePath (arc, PathStrokeType (stroke * 0.8f, PathStrokeType::curved, PathStrokeType::rounded));
        }
    }
}

//==============================================================================
void LogoComponent::drawGlyph (Graphics& g, Rectangle<float> a)
{
    // Ray-gun silhouette (body, finned barrel, grip) with an energy beam and rings,
    // filled with a cyan -> teal gradient. Designed on a 100 x 60 grid.
    const float sx = a.getWidth() / 100.0f, sy = a.getHeight() / 60.0f;
    const auto t = AffineTransform::scale (sx, sy).translated (a.getX(), a.getY());

    Path gun;
    // body
    gun.addRoundedRectangle (8.0f, 14.0f, 40.0f, 18.0f, 9.0f);
    // barrel
    gun.addRoundedRectangle (40.0f, 18.0f, 22.0f, 10.0f, 3.0f);
    // fins
    for (int i = 0; i < 3; ++i)
        gun.addRoundedRectangle (16.0f + (float) i * 9.0f, 9.0f, 4.0f, 28.0f, 2.0f);
    // emitter dish
    gun.addEllipse (60.0f, 15.0f, 6.0f, 16.0f);
    // grip
    Path grip;
    grip.startNewSubPath (16.0f, 30.0f);
    grip.lineTo (28.0f, 30.0f);
    grip.lineTo (24.0f, 52.0f);
    grip.quadraticTo (18.0f, 55.0f, 12.0f, 50.0f);
    grip.closeSubPath();
    gun.addPath (grip);
    gun.applyTransform (t);

    const auto grad = ColourGradient (Theme::cyanGlow, a.getX(), a.getY(), Theme::teal.darker (0.2f), a.getX(), a.getBottom(), false);

    // glow
    g.setColour (Theme::cyanGlow.withAlpha (0.18f));
    g.strokePath (gun, PathStrokeType (3.0f * sx));
    g.setGradientFill (grad);
    g.fillPath (gun);

    // window on the body
    g.setColour (Theme::bezel.withAlpha (0.8f));
    g.fillEllipse (Rectangle<float> (10.0f, 18.0f, 8.0f, 8.0f).transformedBy (t));

    // energy beam + rings
    Path beam;
    beam.startNewSubPath (Point<float> (67.0f, 23.0f).transformedBy (t));
    beam.lineTo (Point<float> (98.0f, 23.0f).transformedBy (t));
    g.setColour (Theme::cyanGlow.withAlpha (0.35f));
    g.strokePath (beam, PathStrokeType (5.0f * sy, PathStrokeType::curved, PathStrokeType::rounded));
    g.setColour (Theme::cyanGlow);
    g.strokePath (beam, PathStrokeType (1.6f * sy, PathStrokeType::curved, PathStrokeType::rounded));

    for (int i = 0; i < 3; ++i)
    {
        const float x = 74.0f + (float) i * 8.0f, h = 14.0f - (float) i * 3.0f;
        g.setColour (Theme::cyan.withAlpha (0.85f - (float) i * 0.22f));
        g.drawEllipse (Rectangle<float> (x, 23.0f - h * 0.5f, 3.0f, h).transformedBy (t), 1.2f * sx);
    }
}

void LogoComponent::paint (Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    const float h = b.getHeight();
    auto glyphArea = b.removeFromLeft (h * 1.15f).reduced (h * 0.05f, h * 0.24f);
    drawGlyph (g, glyphArea);

    b.removeFromLeft (h * 0.08f);
    auto top = b.removeFromTop (b.getHeight() * 0.56f);
    g.setFont (Fonts::get (Fonts::Weight::semiBold, h * 0.25f, 0.0f));
    g.setColour (Theme::label);
    g.drawFittedText ("Raygun's", top.toNearestInt(), Justification::bottomLeft, 1, 0.6f);
    g.setFont (Fonts::get (Fonts::Weight::regular, h * 0.25f, 0.02f));
    g.setColour (Theme::cyan);
    g.drawFittedText ("Plugins", b.toNearestInt(), Justification::topLeft, 1, 0.8f);
}
