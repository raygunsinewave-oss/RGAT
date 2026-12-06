#include "CustomLookAndFeel.h"
#include "Theme.h"
#include "Fonts.h"

using namespace juce;

RaygunLookAndFeel::RaygunLookAndFeel()
{
    refreshColours();
}

void RaygunLookAndFeel::refreshColours()
{
    setColour (ComboBox::textColourId, Theme::cyan);
    setColour (ComboBox::backgroundColourId, Theme::pill);
    setColour (ComboBox::arrowColourId, Theme::cyan);
    setColour (ComboBox::outlineColourId, Colours::transparentBlack);
    setColour (PopupMenu::backgroundColourId, Theme::module.brighter (0.05f));
    setColour (PopupMenu::textColourId, Theme::label);
    setColour (PopupMenu::highlightedBackgroundColourId, Theme::cyan.withAlpha (0.18f));
    setColour (PopupMenu::highlightedTextColourId, Theme::cyanGlow);
    setColour (TooltipWindow::backgroundColourId, Theme::well.withAlpha (0.94f));
    setColour (TooltipWindow::textColourId, Theme::cyan);
    setColour (TooltipWindow::outlineColourId, Theme::cyan.withAlpha (0.4f));
    setColour (Label::textColourId, Theme::label);
    setColour (TextButton::textColourOffId, Theme::cyan);
    setColour (TextButton::textColourOnId, Theme::cyanGlow);
    setColour (TextEditor::backgroundColourId, Theme::pill);
    setColour (TextEditor::textColourId, Theme::label);
    setColour (TextEditor::outlineColourId, Theme::panelHighlight);
    setColour (TextEditor::focusedOutlineColourId, Theme::cyan);
    setColour (TextEditor::highlightColourId, Theme::cyan.withAlpha (0.3f));
    setColour (CaretComponent::caretColourId, Theme::cyan);
    setColour (AlertWindow::backgroundColourId, Theme::panelBottom);
    setColour (AlertWindow::textColourId, Theme::label);
    setColour (AlertWindow::outlineColourId, Theme::cyan.withAlpha (0.5f));
    setColour (ScrollBar::thumbColourId, Theme::cyan.withAlpha (0.5f));
    setColour (Slider::textBoxTextColourId, Theme::cyan);
}

Typeface::Ptr RaygunLookAndFeel::getTypefaceForFont (const Font& f)
{
    if (f.getTypefaceName() == Font::getDefaultSansSerifFontName())
        if (auto tf = Fonts::typeface (Fonts::Weight::regular))
            return tf;
    return LookAndFeel_V4::getTypefaceForFont (f);
}

//==============================================================================
void RaygunLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos,
                                          float startAngle, float endAngle, Slider& slider)
{
    const auto bounds = Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    const float size = jmin (bounds.getWidth(), bounds.getHeight());
    const float R = size * 0.5f - size * 0.05f;      // bezel radius, leaving room for the glow
    const auto c = bounds.getCentre();
    const bool bipolar = (bool) slider.getProperties().getWithDefault ("bipolar", false);
    const bool enabled = slider.isEnabled();
    const float valueAngle = startAngle + pos * (endAngle - startAngle);

    // ---- soft drop shadow -------------------------------------------------------------
    {
        Path shadow;
        shadow.addEllipse (c.x - R, c.y - R, R * 2.0f, R * 2.0f);
        DropShadow (Colours::black.withAlpha (0.55f), roundToInt (R * 0.22f), { 0, roundToInt (R * 0.07f) }).drawForPath (g, shadow);
    }

    // ---- outer bezel ring ---------------------------------------------------------------
    g.setColour (Theme::bezel);
    g.fillEllipse (c.x - R, c.y - R, R * 2.0f, R * 2.0f);
    g.setColour (Theme::panelHighlight.withAlpha (0.35f));
    g.drawEllipse (c.x - R, c.y - R, R * 2.0f, R * 2.0f, jmax (0.8f, R * 0.012f));

    // faint ticks at min, max and 12 o'clock
    for (float a : { startAngle, endAngle, MathConstants<float>::twoPi })
    {
        const auto p1 = c.getPointOnCircumference (R * 0.94f, a);
        const auto p2 = c.getPointOnCircumference (R * 0.99f, a);
        g.setColour (Theme::dim.withAlpha (0.6f));
        g.drawLine ({ p1, p2 }, jmax (1.0f, R * 0.025f));
    }

    // ---- arc track and value ------------------------------------------------------------
    const float arcR = R * 0.81f;
    const float arcW = R * 0.11f;
    {
        Path track;
        track.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
        g.setColour (Colour (0xff1a2027));
        g.strokePath (track, PathStrokeType (arcW, PathStrokeType::curved, PathStrokeType::rounded));
    }

    const float fromAngle = bipolar ? (startAngle + endAngle) * 0.5f : startAngle;
    if (std::abs (valueAngle - fromAngle) > 0.005f)
    {
        Path arc;
        arc.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, jmin (fromAngle, valueAngle), jmax (fromAngle, valueAngle), true);
        const auto arcColour = enabled ? Theme::cyan : Theme::dim;

        if (enabled)   // outer glow
            for (int i = 3; i >= 1; --i)
            {
                g.setColour (Theme::cyanGlow.withAlpha (0.07f));
                g.strokePath (arc, PathStrokeType (arcW + (float) i * R * 0.07f, PathStrokeType::curved, PathStrokeType::rounded));
            }

        g.setColour (arcColour);
        g.strokePath (arc, PathStrokeType (arcW, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour (Colours::white.withAlpha (enabled ? 0.25f : 0.08f));
        g.strokePath (arc, PathStrokeType (arcW * 0.25f, PathStrokeType::curved, PathStrokeType::rounded));
    }

    // ---- knob body: matte charcoal disc -------------------------------------------------
    const float kr = R * 0.64f;
    {
        Path body;
        body.addEllipse (c.x - kr, c.y - kr, kr * 2.0f, kr * 2.0f);
        DropShadow (Colours::black.withAlpha (0.8f), roundToInt (kr * 0.25f), { 0, roundToInt (kr * 0.10f) }).drawForPath (g, body);

        g.setGradientFill (ColourGradient (Theme::knobTop.brighter (0.12f), c.x - kr * 0.35f, c.y - kr * 0.45f,
                                           Theme::knobBottom, c.x + kr * 0.55f, c.y + kr * 0.85f, true));
        g.fillPath (body);

        // faint rim highlight at the top-left
        Path rim;
        rim.addCentredArc (c.x, c.y, kr * 0.97f, kr * 0.97f, 0.0f,
                           -MathConstants<float>::pi * 0.62f, -MathConstants<float>::pi * 0.05f, true);
        g.setColour (Colours::white.withAlpha (0.16f));
        g.strokePath (rim, PathStrokeType (jmax (1.0f, kr * 0.04f), PathStrokeType::curved, PathStrokeType::rounded));

        g.setColour (Colours::black.withAlpha (0.7f));
        g.drawEllipse (c.x - kr, c.y - kr, kr * 2.0f, kr * 2.0f, jmax (0.8f, kr * 0.02f));
    }

    // ---- pointer: small cyan triangle near the edge ---------------------------------------
    {
        Path tri;
        tri.addTriangle (0.0f, -kr * 0.84f, -kr * 0.10f, -kr * 0.62f, kr * 0.10f, -kr * 0.62f);
        tri.applyTransform (AffineTransform::rotation (valueAngle).translated (c.x, c.y));
        if (enabled)
        {
            g.setColour (Theme::cyanGlow.withAlpha (0.25f));
            g.strokePath (tri, PathStrokeType (kr * 0.06f, PathStrokeType::curved, PathStrokeType::rounded));
        }
        g.setColour (enabled ? Theme::cyan : Theme::dim);
        g.fillPath (tri);
    }
}

void RaygunLookAndFeel::drawLinearSlider (Graphics& g, int x, int y, int w, int h, float sliderPos,
                                          float, float, Slider::SliderStyle, Slider& slider)
{
    const float cy = (float) y + (float) h * 0.5f;
    const float th = jmax (3.0f, (float) h * 0.18f);
    auto track = Rectangle<float> ((float) x, cy - th * 0.5f, (float) w, th);
    g.setColour (Theme::pill);
    g.fillRoundedRectangle (track, th * 0.5f);
    g.setColour (slider.isEnabled() ? Theme::cyan : Theme::dim);
    g.fillRoundedRectangle (track.withRight (sliderPos), th * 0.5f);

    const float r = jmax (5.0f, (float) h * 0.32f);
    g.setColour (Theme::knobTop);
    g.fillEllipse (sliderPos - r, cy - r, r * 2.0f, r * 2.0f);
    g.setColour (Theme::cyan);
    g.drawEllipse (sliderPos - r, cy - r, r * 2.0f, r * 2.0f, jmax (1.0f, r * 0.2f));
}

//==============================================================================
void RaygunLookAndFeel::drawComboBox (Graphics& g, int w, int h, bool isDown, int, int, int, int, ComboBox& box)
{
    auto r = Rectangle<float> (0.0f, 0.0f, (float) w, (float) h).reduced (1.0f);
    const float corner = r.getHeight() * 0.5f;

    Path p;
    p.addRoundedRectangle (r, corner);
    g.setColour (Theme::pill);
    g.fillPath (p);
    Theme::drawInnerShadow (g, p, r.getHeight() * 0.12f, 0.9f);
    g.setColour ((box.isMouseOver (true) || isDown) ? Theme::cyan.withAlpha (0.45f) : Theme::panelHighlight.withAlpha (0.45f));
    g.drawRoundedRectangle (r, corner, jmax (0.8f, r.getHeight() * 0.03f));

    // cyan ▼ caret
    const float cs = r.getHeight() * 0.22f;
    const float cx = r.getRight() - r.getHeight() * 0.55f;
    const float cy = r.getCentreY() + cs * 0.2f;
    Path caret;
    caret.addTriangle (cx - cs, cy - cs * 0.55f, cx + cs, cy - cs * 0.55f, cx, cy + cs * 0.6f);
    g.setColour (box.isEnabled() ? Theme::cyan : Theme::dim);
    g.fillPath (caret);
}

Font RaygunLookAndFeel::getComboBoxFont (ComboBox& box)
{
    return Fonts::value (jmax (6.0f, (float) box.getHeight() * 0.46f));
}

void RaygunLookAndFeel::positionComboBoxText (ComboBox& box, Label& label)
{
    const int h = box.getHeight();
    label.setBounds ((int) (h * 0.3f), 0, box.getWidth() - (int) (h * 0.3f) - (int) (h * 0.85f), h);
    label.setFont (getComboBoxFont (box));
    label.setJustificationType (Justification::centred);
    label.setMinimumHorizontalScale (0.7f);
    label.setColour (Label::textColourId, box.isEnabled() ? Theme::cyan : Theme::dim);
}

void RaygunLookAndFeel::drawPopupMenuBackground (Graphics& g, int w, int h)
{
    g.fillAll (findColour (PopupMenu::backgroundColourId));
    g.setColour (Theme::cyan.withAlpha (0.35f));
    g.drawRect (0, 0, w, h, 1);
}

void RaygunLookAndFeel::drawPopupMenuItem (Graphics& g, const Rectangle<int>& area, bool isSeparator, bool isActive,
                                           bool isHighlighted, bool isTicked, bool, const String& text,
                                           const String&, const Drawable*, const Colour*)
{
    if (isSeparator)
    {
        g.setColour (Theme::panelHighlight);
        g.fillRect (area.reduced (8, area.getHeight() / 2).withHeight (1));
        return;
    }

    if (isHighlighted && isActive)
    {
        g.setColour (findColour (PopupMenu::highlightedBackgroundColourId));
        g.fillRect (area);
    }

    auto r = area.reduced (roundToInt (12 * uiScale), 0);
    g.setFont (getPopupMenuFont());
    g.setColour (! isActive ? Theme::dim : (isTicked ? Theme::cyan : (isHighlighted ? Theme::cyanGlow : Theme::label)));
    g.drawFittedText (text, r, Justification::centredLeft, 1);

    if (isTicked)
    {
        const float d = (float) area.getHeight() * 0.22f;
        g.setColour (Theme::cyan);
        g.fillEllipse ((float) area.getRight() - d * 3.0f, (float) area.getCentreY() - d * 0.5f, d, d);
    }
}

Font RaygunLookAndFeel::getPopupMenuFont()
{
    return Fonts::value (15.0f * jlimit (0.7f, 1.6f, uiScale));
}

//==============================================================================
void RaygunLookAndFeel::drawTooltip (Graphics& g, const String& text, int w, int h)
{
    auto r = Rectangle<float> (0.0f, 0.0f, (float) w, (float) h);
    g.setColour (findColour (TooltipWindow::backgroundColourId));
    g.fillRoundedRectangle (r, (float) h * 0.3f);
    g.setColour (findColour (TooltipWindow::outlineColourId));
    g.drawRoundedRectangle (r.reduced (0.5f), (float) h * 0.3f, 1.0f);
    g.setColour (Theme::cyan);
    g.setFont (Fonts::value (13.0f * jlimit (0.8f, 1.5f, uiScale)));
    g.drawFittedText (text, r.toNearestInt().reduced (8, 2), Justification::centred, 2);
}

Rectangle<int> RaygunLookAndFeel::getTooltipBounds (const String& text, Point<int> screenPos, Rectangle<int> parentArea)
{
    const auto f = Fonts::value (13.0f * jlimit (0.8f, 1.5f, uiScale));
    const int w = (int) Fonts::textWidth (f, text) + 24;
    const int h = (int) (f.getHeight() * 1.9f);
    return Rectangle<int> (screenPos.x > parentArea.getCentreX() ? screenPos.x - (w + 12) : screenPos.x + 24,
                           screenPos.y > parentArea.getCentreY() ? screenPos.y - (h + 6) : screenPos.y + 6,
                           w, h).constrainedWithin (parentArea);
}

//==============================================================================
void RaygunLookAndFeel::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool highlighted, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const float corner = r.getHeight() * 0.5f;
    g.setColour (down ? Theme::cyan.withAlpha (0.2f) : Theme::pill);
    g.fillRoundedRectangle (r, corner);
    g.setColour (highlighted ? Theme::cyan : Theme::cyan.withAlpha (0.45f));
    g.drawRoundedRectangle (r, corner, jmax (1.0f, r.getHeight() * 0.04f));
}

void RaygunLookAndFeel::drawButtonText (Graphics& g, TextButton& b, bool highlighted, bool)
{
    g.setFont (Fonts::label (jmax (10.0f, (float) b.getHeight() * 0.42f)));
    g.setColour (b.isEnabled() ? (highlighted ? Theme::cyanGlow : Theme::cyan) : Theme::dim);
    g.drawFittedText (b.getButtonText().toUpperCase(), b.getLocalBounds(), Justification::centred, 1);
}

void RaygunLookAndFeel::drawAlertBox (Graphics& g, AlertWindow& alert, const Rectangle<int>& textArea, TextLayout& layout)
{
    g.fillAll (findColour (AlertWindow::backgroundColourId));
    g.setColour (findColour (AlertWindow::outlineColourId));
    g.drawRect (alert.getLocalBounds(), 1);
    layout.draw (g, textArea.toFloat());
}
