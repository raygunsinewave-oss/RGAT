#include "KnobComponent.h"
#include "Theme.h"
#include "Fonts.h"

using namespace juce;

FineSlider::FineSlider()
{
    setSliderStyle (Slider::RotaryVerticalDrag);
    setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    setScrollWheelEnabled (true);
    setPopupMenuEnabled (false);
}

void FineSlider::mouseDown (const MouseEvent& e)
{
    Slider::mouseDown (e);   // starts the host gesture (and handles alt-click reset)
    customDrag = e.mods.isLeftButtonDown() && ! e.mods.isPopupMenu();
    lastY = e.position.y;
    dragProportion = valueToProportionOfLength (getValue());
}

void FineSlider::mouseDrag (const MouseEvent& e)
{
    if (! customDrag || ! isEnabled())
    {
        Slider::mouseDrag (e);
        return;
    }

    // Accumulate an unsnapped proportion so even stepped parameters move smoothly
    // in fine mode.
    const float dy = lastY - e.position.y;
    lastY = e.position.y;
    const double perPixel = e.mods.isShiftDown() ? 0.0008 : 0.0055;
    dragProportion = jlimit (0.0, 1.0, dragProportion + dy * perPixel);
    setValue (proportionOfLengthToValue (dragProportion), sendNotificationSync);
}

void FineSlider::valueChanged()
{
    setTooltip (tooltipName + ": " + getTextFromValue (getValue()));
}

//==============================================================================
KnobComponent::KnobComponent (AudioProcessorValueTreeState& apvts, const String& paramID,
                              const String& displayName, Style s, bool bipolar)
    : name (displayName.toUpperCase()), style (s)
{
    parameter = apvts.getParameter (paramID);
    jassert (parameter != nullptr);

    slider.tooltipName = displayName;
    slider.getProperties().set ("bipolar", bipolar);
    addAndMakeVisible (slider);
    attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (apvts, paramID, slider);

    if (parameter != nullptr)
        slider.setDoubleClickReturnValue (true, parameter->convertFrom0to1 (parameter->getDefaultValue()));

    slider.valueChanged();
    slider.addListener (this);
}

KnobComponent::~KnobComponent()
{
    slider.removeListener (this);
}

String KnobComponent::valueText()
{
    return slider.getTextFromValue (slider.getValue());
}

void KnobComponent::resized()
{
    auto b = getLocalBounds().toFloat();

    if (style == Style::large)
    {
        const float plateH = b.getHeight() * 0.13f;
        const float knobSize = jmin (b.getWidth(), b.getHeight() - plateH * 1.4f);
        slider.setBounds (Rectangle<float> (knobSize, knobSize).withCentre ({ b.getCentreX(), b.getY() + knobSize * 0.5f }).toNearestInt());

        const float plateW = jmin (b.getWidth(), knobSize * 1.12f);
        plate = Rectangle<float> (plateW, plateH).withCentre ({ b.getCentreX(), b.getBottom() - plateH * 0.5f - 1.0f });
    }
    else if (style == Style::compact)
    {
        nameArea = b.removeFromTop (b.getHeight() * 0.22f);
        valueArea = b.removeFromBottom (b.getHeight() * 0.26f);
        const float knobSize = jmin (b.getHeight(), b.getWidth());
        slider.setBounds (b.withSizeKeepingCentre (knobSize, knobSize).toNearestInt());
    }
    else
    {
        const float nameH = b.getHeight() * 0.26f;
        nameArea = b.removeFromTop (nameH);
        const float knobSize = jmin (b.getHeight(), b.getWidth() * 0.5f);
        slider.setBounds (b.removeFromLeft (knobSize).withSizeKeepingCentre (knobSize, knobSize).toNearestInt());
        valueArea = b.reduced (2.0f, 0.0f);
    }
}

void KnobComponent::paint (Graphics& g)
{
    const bool enabled = isEnabled();

    if (style == Style::large)
    {
        // Dark rounded pill plate: NAME (light grey caps) + VALUE (cyan)
        const float corner = plate.getHeight() * 0.5f;
        Path p;
        p.addRoundedRectangle (plate, corner);
        g.setColour (Theme::pill);
        g.fillPath (p);
        Theme::drawInnerShadow (g, p, plate.getHeight() * 0.1f, 0.9f);
        g.setColour (Theme::panelHighlight.withAlpha (0.5f));
        g.strokePath (p, PathStrokeType (jmax (0.8f, plate.getHeight() * 0.025f)));

        const auto nameFont  = Fonts::label (plate.getHeight() * 0.36f);
        const auto valueFont = Fonts::value (plate.getHeight() * 0.44f);
        const auto value = valueText();
        const float gap = plate.getHeight() * 0.45f;
        const float total = Fonts::textWidth (nameFont, name) + gap + Fonts::textWidth (valueFont, value);
        float x = plate.getCentreX() - total * 0.5f;

        g.setFont (nameFont);
        g.setColour (enabled ? Theme::label : Theme::dim);
        const float nameW = Fonts::textWidth (nameFont, name);
        g.drawText (name, Rectangle<float> (x, plate.getY(), nameW + 2.0f, plate.getHeight()), Justification::centredLeft, false);
        x += nameW + gap;

        g.setFont (valueFont);
        g.setColour (enabled ? Theme::cyan : Theme::dim);
        g.drawText (value, Rectangle<float> (x, plate.getY(), plate.getRight() - x, plate.getHeight()), Justification::centredLeft, false);
    }
    else if (style == Style::compact)
    {
        g.setFont (Fonts::label (nameArea.getHeight() * 0.55f));
        g.setColour (enabled ? Theme::label : Theme::dim);
        g.drawFittedText (name, nameArea.toNearestInt(), Justification::centred, 1, 0.7f);

        g.setFont (Fonts::value (valueArea.getHeight() * 0.62f));
        g.setColour (enabled ? Theme::cyan : Theme::dim);
        g.drawFittedText (valueText(), valueArea.toNearestInt(), Justification::centred, 1, 0.8f);
    }
    else
    {
        g.setFont (Fonts::label (nameArea.getHeight() * 0.62f));
        g.setColour (enabled ? Theme::label : Theme::dim);
        g.drawText (name, nameArea, Justification::centred, false);

        g.setFont (Fonts::value (jmin (valueArea.getHeight() * 0.36f, nameArea.getHeight() * 0.8f)));
        g.setColour (enabled ? Theme::cyan : Theme::dim);
        g.drawFittedText (valueText(), valueArea.toNearestInt(), Justification::centred, 1, 0.8f);
    }
}
