#include "HeaderBar.h"
#include "Theme.h"
#include "Fonts.h"
#include "../Parameters.h"
#include "../PresetManager.h"

using namespace juce;

namespace
{
    enum ModuleIndex { mLogo, mView, mInput, mKey, mScale, mTitle, mToggles, mDetune, mTracking, mMix, mBypass, mIcons, numModules };
    constexpr float moduleTop = 8.0f, moduleHeight = 88.0f;
}

HeaderBar::HeaderBar (AudioProcessorValueTreeState& state, PresetManager& presets)
    : apvts (state),
      presetBar (presets),
      detune   (state, ParamIDs::detune,   "Detune",   KnobComponent::Style::small, true),
      tracking (state, ParamIDs::tracking, "Tracking", KnobComponent::Style::small),
      mix      (state, ParamIDs::mix,      "Mix",      KnobComponent::Style::small)
{
    const float widths[numModules] = { 178, 92, 140, 74, 140, 388, 170, 120, 96, 96, 80, 50 };
    const char* labels[numModules] = { "", "VIEW", "INPUT TYPE", "KEY", "SCALE", "", "", "", "", "", "", "" };
    float x = 7.0f;
    for (int i = 0; i < numModules; ++i)
    {
        modules.push_back ({ { x, moduleTop, widths[i], moduleHeight }, labels[i], i == mDetune || i == mTracking });
        x += widths[i] + 7.0f;
    }

    addAndMakeVisible (logo);

    viewToggle.setTooltip ("Switch between the BASIC and ADVANCED views");
    viewToggle.setToggleState (true, dontSendNotification);
    viewToggle.onClick = [this] { if (onViewChanged) onViewChanged (viewToggle.getToggleState()); };
    addAndMakeVisible (viewToggle);

    inputTypeBox.addItemList (getInputTypeNames(), 1);
    keyBox.addItemList (getKeyNames(), 1);
    scaleBox.addItemList (getScaleNames(), 1);
    inputTypeBox.setTooltip ("Input type: sets the detection range and latency");
    keyBox.setTooltip ("Key (root note of the scale)");
    scaleBox.setTooltip ("Scale. Editing notes on the keyboard or note table creates a Custom scale");
    for (auto* box : { &inputTypeBox, &keyBox, &scaleBox })
        addAndMakeVisible (*box);

    inputTypeAttachment = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, ParamIDs::inputType, inputTypeBox);
    keyAttachment       = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, ParamIDs::key, keyBox);
    scaleAttachment     = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, ParamIDs::scale, scaleBox);

    presetBar.onPresetChanged = [this] { if (onPresetChanged) onPresetChanged(); };
    addAndMakeVisible (presetBar);

    autoGraph.setTooltip ("AUTO: pitch meter and visualiser. GRAPH: scrolling pitch graph below");
    autoGraph.onClick = [this] { if (onGraphModeChanged) onGraphModeChanged (autoGraph.getToggleState()); };
    addAndMakeVisible (autoGraph);

    classicToggle.setTooltip ("Classic mode: vintage, instant hard-tune steps");
    formantToggle.setTooltip ("Formant preservation (enables THROAT)");
    bypassToggle.setTooltip ("Bypass (keeps the latency so tracks stay aligned)");
    for (auto* t : { &classicToggle, &formantToggle, &bypassToggle })
        addAndMakeVisible (*t);
    classicAttachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (apvts, ParamIDs::classic, classicToggle);
    formantAttachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (apvts, ParamIDs::formant, formantToggle);
    bypassAttachment  = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (apvts, ParamIDs::bypass, bypassToggle);

    for (auto* k : { &detune, &tracking, &mix })
        addAndMakeVisible (*k);

    settingsButton.setTooltip ("Settings");
    helpButton.setTooltip ("Help");
    settingsButton.onClick = [this] { if (onSettingsClicked) onSettingsClicked(); };
    helpButton.onClick     = [this] { if (onHelpClicked) onHelpClicked(); };
    addAndMakeVisible (settingsButton);
    addAndMakeVisible (helpButton);
}

Rectangle<int> HeaderBar::scaled (Rectangle<float> d) const
{
    const float s = scale();
    return Rectangle<float> (d.getX() * s, d.getY() * s, d.getWidth() * s, d.getHeight() * s).toNearestInt();
}

void HeaderBar::setAdvancedView (bool shouldBeAdvanced)
{
    advanced = shouldBeAdvanced;
    viewToggle.setToggleState (advanced, dontSendNotification);
    detune.setVisible (advanced);
    tracking.setVisible (advanced);
    repaint();
}

void HeaderBar::setGraphMode (bool graph)
{
    autoGraph.setToggleState (graph, dontSendNotification);
}

void HeaderBar::resized()
{
    auto inner = [this] (int index, float padX, float top, float height)
    {
        const auto& m = modules[(size_t) index].design;
        return scaled ({ m.getX() + padX, top, m.getWidth() - padX * 2.0f, height });
    };

    logo.setBounds (inner (mLogo, 8.0f, 16.0f, 72.0f));
    viewToggle.setBounds (inner (mView, 8.0f, 40.0f, 32.0f));
    inputTypeBox.setBounds (inner (mInput, 8.0f, 40.0f, 32.0f));
    keyBox.setBounds (inner (mKey, 7.0f, 40.0f, 32.0f));
    scaleBox.setBounds (inner (mScale, 8.0f, 40.0f, 32.0f));
    presetBar.setBounds (inner (mTitle, 16.0f, 52.0f, 34.0f));

    autoGraph.setBounds (inner (mToggles, 6.0f, 14.0f, 26.0f));
    {
        const auto& m = modules[mToggles].design;
        const float half = (m.getWidth() - 18.0f) * 0.5f;
        classicToggle.setBounds (scaled ({ m.getX() + 6.0f, 54.0f, half, 30.0f }));
        formantToggle.setBounds (scaled ({ m.getX() + 12.0f + half, 54.0f, half, 30.0f }));
    }

    detune.setBounds   (inner (mDetune,   5.0f, 12.0f, 80.0f));
    tracking.setBounds (inner (mTracking, 5.0f, 12.0f, 80.0f));
    mix.setBounds      (inner (mMix,      5.0f, 12.0f, 80.0f));
    bypassToggle.setBounds (inner (mBypass, 8.0f, 36.0f, 34.0f));

    {
        const auto& m = modules[mIcons].design;
        settingsButton.setBounds (scaled ({ m.getCentreX() - 17.0f, 14.0f, 34.0f, 34.0f }));
        helpButton.setBounds     (scaled ({ m.getCentreX() - 17.0f, 56.0f, 34.0f, 34.0f }));
    }
}

void HeaderBar::paint (Graphics& g)
{
    const float s = scale();
    auto bounds = getLocalBounds().toFloat();

    Path strip;
    strip.addRoundedRectangle (bounds.reduced (1.0f), 12.0f * s);
    Theme::drawRecessedWell (g, strip, s);

    for (size_t i = 0; i < modules.size(); ++i)
    {
        const auto& m = modules[i];
        if (m.advancedOnly && ! advanced)
            continue;

        Theme::drawModule (g, scaled (m.design).toFloat(), 9.0f * s, s);

        if (m.label.isNotEmpty())
        {
            g.setFont (Fonts::label (12.0f * s));
            g.setColour (Theme::label);
            g.drawText (m.label, scaled ({ m.design.getX(), 14.0f, m.design.getWidth(), 20.0f }), Justification::centred, false);
        }
    }

    // ---- Title: wide-tracked capitals, second word in the accent colour ------------------
    const auto& t = modules[mTitle].design;
    auto titleArea = scaled ({ t.getX() + 10.0f, 12.0f, t.getWidth() - 20.0f, 36.0f }).toFloat();
    const auto words = StringArray::fromTokens (RaygunConfig::pluginName.toUpperCase(), " ", "");

    float fontH = 21.0f * s;
    auto font = Fonts::title (fontH);
    auto totalWidth = [&] (const Font& f)
    {
        const float spaceW = Fonts::textWidth (f, " ") * 1.4f;
        float w = 0.0f;
        for (auto& word : words) w += Fonts::textWidth (f, word);
        return w + spaceW * (float) juce::jmax (0, words.size() - 1);
    };
    while (totalWidth (font) > titleArea.getWidth() && fontH > 8.0f)
    {
        fontH -= 0.5f;
        font = Fonts::title (fontH);
    }

    const float spaceW = Fonts::textWidth (font, " ") * 1.4f;
    float x = titleArea.getCentreX() - totalWidth (font) * 0.5f;
    g.setFont (font);
    for (int i = 0; i < words.size(); ++i)
    {
        const float w = Fonts::textWidth (font, words[i]);
        g.setColour (i == 1 ? Theme::cyan : Theme::label);
        g.drawText (words[i], Rectangle<float> (x, titleArea.getY(), w + 4.0f, titleArea.getHeight()), Justification::centredLeft, false);
        x += w + spaceW;
    }
}
