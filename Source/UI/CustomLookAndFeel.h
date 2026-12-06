#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

/**
    Raygun hardware look: bezelled knobs with a glowing cyan value arc, cyan-on-dark
    pill combo boxes, dark menus and tooltips.

    Rotary sliders read two optional properties from Slider::getProperties():
      "bipolar"  (bool)  - draw the value arc outward from 12 o'clock
*/
class RaygunLookAndFeel : public juce::LookAndFeel_V4
{
public:
    RaygunLookAndFeel();

    /** Re-reads the Theme palette (call after Theme::applyPalette()). */
    void refreshColours();

    /** Global UI scale (editor width / design width); used for popup and tooltip fonts. */
    void setUiScale (float s) noexcept   { uiScale = s; }
    float getUiScale() const noexcept    { return uiScale; }

    juce::Typeface::Ptr getTypefaceForFont (const juce::Font&) override;

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float sliderPos,
                           float startAngle, float endAngle, juce::Slider&) override;

    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float sliderPos,
                           float minPos, float maxPos, juce::Slider::SliderStyle, juce::Slider&) override;

    void drawComboBox (juce::Graphics&, int w, int h, bool isButtonDown, int, int, int, int, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;

    void drawPopupMenuBackground (juce::Graphics&, int w, int h) override;
    void drawPopupMenuItem (juce::Graphics&, const juce::Rectangle<int>& area, bool isSeparator, bool isActive,
                            bool isHighlighted, bool isTicked, bool hasSubMenu, const juce::String& text,
                            const juce::String& shortcutKeyText, const juce::Drawable* icon, const juce::Colour* textColour) override;
    juce::Font getPopupMenuFont() override;

    void drawTooltip (juce::Graphics&, const juce::String& text, int w, int h) override;
    juce::Rectangle<int> getTooltipBounds (const juce::String& text, juce::Point<int> screenPos, juce::Rectangle<int> parentArea) override;

    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool highlighted, bool down) override;

    void drawAlertBox (juce::Graphics&, juce::AlertWindow&, const juce::Rectangle<int>& textArea, juce::TextLayout&) override;

private:
    float uiScale = 1.0f;
};
