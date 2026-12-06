#include "EffectsPanel.h"
#include "Theme.h"
#include "Fonts.h"
#include "../Parameters.h"

using namespace juce;

namespace
{
    constexpr float vibratoStartX = 150.0f;       // after the section title
    constexpr float vocoderX = 1110.0f;           // where the vocoder section starts
}

EffectsPanel::EffectsPanel (AudioProcessorValueTreeState& apvts)
    : rate         (apvts, ParamIDs::vibRate,       "Rate",          KnobComponent::Style::compact),
      onsetDelay   (apvts, ParamIDs::vibOnsetDelay, "Onset Delay",   KnobComponent::Style::compact),
      onsetRate    (apvts, ParamIDs::vibOnsetRate,  "Onset Rate",    KnobComponent::Style::compact),
      variation    (apvts, ParamIDs::vibVariation,  "Variation",     KnobComponent::Style::compact),
      pitchAmt     (apvts, ParamIDs::vibPitch,      "Pitch Amt",     KnobComponent::Style::compact),
      amplitudeAmt (apvts, ParamIDs::vibAmplitude,  "Amplitude Amt", KnobComponent::Style::compact),
      formantAmt   (apvts, ParamIDs::vibFormant,    "Formant Amt",   KnobComponent::Style::compact),
      vocMix       (apvts, ParamIDs::vocoderMix,       "Mix",       KnobComponent::Style::compact),
      vocBands     (apvts, ParamIDs::vocoderBands,     "Bands",     KnobComponent::Style::compact),
      vocResponse  (apvts, ParamIDs::vocoderResponse,  "Response",  KnobComponent::Style::compact),
      vocSibilance (apvts, ParamIDs::vocoderSibilance, "Sibilance", KnobComponent::Style::compact),
      vocFormant   (apvts, ParamIDs::vocoderFormant,   "Formant",   KnobComponent::Style::compact, true)
{
    shapeBox.addItemList (getVibratoShapeNames(), 1);
    carrierBox.addItemList (getVocoderCarrierNames(), 1);
    shapeBox.setTooltip ("Create Vibrato: LFO shape (None turns it off)");
    carrierBox.setTooltip ("Vocoder carrier synth. Hold MIDI notes to play chords");
    vocoderToggle.setTooltip ("Vocoder on/off (robot voice)");
    addAndMakeVisible (shapeBox);
    addAndMakeVisible (carrierBox);
    addAndMakeVisible (vocoderToggle);

    shapeAttachment   = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, ParamIDs::vibShape, shapeBox);
    carrierAttachment = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, ParamIDs::vocoderCarrier, carrierBox);
    vocoderAttachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (apvts, ParamIDs::vocoderOn, vocoderToggle);

    for (auto* k : { &rate, &onsetDelay, &onsetRate, &variation, &pitchAmt, &amplitudeAmt, &formantAmt,
                     &vocMix, &vocBands, &vocResponse, &vocSibilance, &vocFormant })
        addAndMakeVisible (*k);
}

Rectangle<int> EffectsPanel::scaled (float x, float y, float w, float h) const
{
    const float s = (float) getWidth() / designWidth;
    return Rectangle<float> (x * s, y * s, w * s, h * s).toNearestInt();
}

void EffectsPanel::resized()
{
    // Create Vibrato: shape selector + 7 knobs
    shapeBox.setBounds (scaled (vibratoStartX + 4, 58, 132, 32));
    float x = vibratoStartX + 148;
    for (auto* k : { &rate, &onsetDelay, &onsetRate, &variation, &pitchAmt, &amplitudeAmt, &formantAmt })
    {
        k->setBounds (scaled (x, 22, 92, 92));
        x += 94;
    }

    // Vocoder: on/off + carrier + 5 knobs
    vocoderToggle.setBounds (scaled (vocoderX + 104, 30, 80, 26));
    carrierBox.setBounds (scaled (vocoderX + 104, 66, 112, 30));
    x = vocoderX + 226;
    for (auto* k : { &vocMix, &vocBands, &vocResponse, &vocSibilance, &vocFormant })
    {
        k->setBounds (scaled (x, 22, 72, 92));
        x += 72;
    }
}

void EffectsPanel::paint (Graphics& g)
{
    const float s = (float) getWidth() / designWidth;

    auto section = [&] (float x0, float x1, const String& title)
    {
        auto r = Rectangle<float> (x0 * s, 6.0f * s, (x1 - x0) * s, (designHeight - 10.0f) * s);
        Theme::drawModule (g, r, 10.0f * s, s);
        g.setFont (Fonts::label (13.0f * s));
        g.setColour (Theme::label);
        g.drawFittedText (title, Rectangle<float> (r.getX() + 12.0f * s, r.getY(), 120.0f * s, r.getHeight()).toNearestInt(),
                          Justification::centredLeft, 2, 0.8f);
        g.setColour (Theme::cyan.withAlpha (0.6f));
        g.fillRect (Rectangle<float> (r.getX() + 12.0f * s, r.getCentreY() + 22.0f * s, 40.0f * s, 2.0f * s));
    };

    section (0.0f, vocoderX - 8.0f, "CREATE\nVIBRATO");
    section (vocoderX, designWidth, "VOCODER");

    g.setFont (Fonts::label (11.0f * s));
    g.setColour (Theme::label);
    g.drawText ("SHAPE", scaled (vibratoStartX + 4, 26, 132, 22), Justification::centred, false);
}

//==============================================================================
void RetroOverlay::paint (Graphics& g)
{
    if (! Theme::retro)
        return;

    const auto b = getLocalBounds().toFloat();
    const float step = jmax (2.0f, (float) getHeight() / 340.0f);

    // CRT scanlines
    g.setColour (Colours::black.withAlpha (0.16f));
    for (float y = 0.0f; y < b.getHeight(); y += step * 2.0f)
        g.fillRect (0.0f, y, b.getWidth(), step * 0.8f);

    // warm glow from the top and dark CRT corners
    g.setGradientFill (ColourGradient (Theme::orange.withAlpha (0.06f), b.getCentreX(), 0.0f,
                                       Colours::transparentBlack, b.getCentreX(), b.getHeight() * 0.4f, false));
    g.fillRect (b);
    g.setGradientFill (ColourGradient (Colours::transparentBlack, b.getCentreX(), b.getCentreY(),
                                       Colours::black.withAlpha (0.4f), 0.0f, 0.0f, true));
    g.fillRect (b);
}
