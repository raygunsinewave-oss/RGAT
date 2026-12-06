#include "Overlays.h"
#include "Theme.h"
#include "Fonts.h"
#include "VisualizerGL.h"
#include "../PluginProcessor.h"

using namespace juce;

//==============================================================================
OverlayBase::OverlayBase (const String& t) : title (t.toUpperCase())
{
    setInterceptsMouseClicks (true, true);
    closeButton.onClick = [this] { if (onClose) onClose(); };
    addAndMakeVisible (closeButton);
}

Rectangle<int> OverlayBase::panelBounds() const
{
    const float s = scale();
    return Rectangle<float> (panelDesign.getX() * s, panelDesign.getY() * s,
                             panelDesign.getWidth() * s, panelDesign.getHeight() * s).toNearestInt();
}

void OverlayBase::mouseUp (const MouseEvent& e)
{
    if (! panelBounds().contains (e.getPosition()) && onClose)
        onClose();
}

void OverlayBase::paint (Graphics& g)
{
    const float s = scale();
    g.fillAll (Colours::black.withAlpha (0.55f));

    const auto panel = panelBounds().toFloat();
    Path p;
    p.addRoundedRectangle (panel, 16.0f * s);
    DropShadow (Colours::black.withAlpha (0.8f), roundToInt (30.0f * s), {}).drawForPath (g, p);
    Theme::drawRaisedPanel (g, p, s);
    g.setColour (Theme::cyan.withAlpha (0.35f));
    g.strokePath (p, PathStrokeType (1.0f));

    g.setFont (Fonts::title (20.0f * s));
    g.setColour (Theme::cyan);
    g.drawText (title, panel.withHeight (60.0f * s), Justification::centred, false);
}

//==============================================================================
SettingsOverlay::SettingsOverlay (RaygunAudioProcessor& p)
    : OverlayBase ("Settings"), processor (p)
{
    panelDesign = { 560.0f, 200.0f, 615.0f, 470.0f };

    visModeBox.addItemList (VisualizerGL::getModeNames(), 1);
    visModeBox.onChange = [this]
    {
        if (onVisualizerModeChanged && visModeBox.getSelectedId() > 0)
            onVisualizerModeChanged (visModeBox.getSelectedId() - 1);
    };
    addAndMakeVisible (visModeBox);

    intensity.setSliderStyle (Slider::LinearHorizontal);
    intensity.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    intensity.setRange (0.0, 1.0, 0.01);
    intensity.setDoubleClickReturnValue (true, 0.8);
    intensity.onValueChange = [this] { if (onIntensityChanged) onIntensityChanged ((float) intensity.getValue()); };
    addAndMakeVisible (intensity);

    mpmToggle.setTooltip ("Use the McLeod (MPM) detector when YIN is unsure");
    addAndMakeVisible (mpmToggle);
    mpmAttachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (processor.apvts, ParamIDs::mpmFallback, mpmToggle);
}

void SettingsOverlay::refresh (const String& rendererName)
{
    const int mode = (int) processor.apvts.state.getProperty (UIStateIDs::visualizerMode, 0);
    visModeBox.setSelectedId (mode + 1, dontSendNotification);
    intensity.setValue ((double) processor.apvts.state.getProperty (UIStateIDs::visualizerAmount, 0.8), dontSendNotification);

    const int latency = processor.bridge.latencySamples.load();
    const double sr = processor.bridge.sampleRate.load();
    infoText = "Latency " + String (1000.0 * latency / jmax (1.0, sr), 1) + " ms (" + String (latency) + " samples)   "
             + String::fromUTF8 ("\xc2\xb7") + "   Visualiser: " + rendererName;
    repaint();
}

void SettingsOverlay::resized()
{
    const float s = scale();
    const auto panel = panelBounds();
    auto row = [&] (int index)
    {
        return Rectangle<int> (panel.getX() + roundToInt (230 * s), panel.getY() + roundToInt ((90 + index * 74) * s),
                               roundToInt (300 * s), roundToInt (38 * s));
    };

    visModeBox.setBounds (row (0).withWidth (roundToInt (260 * s)));
    intensity.setBounds (row (1));
    mpmToggle.setBounds (row (2).withWidth (roundToInt (110 * s)));

    closeButton.setBounds (Rectangle<int> (roundToInt (140 * s), roundToInt (40 * s))
                               .withCentre ({ panel.getCentreX(), panel.getBottom() - roundToInt (40 * s) }));
}

void SettingsOverlay::paint (Graphics& g)
{
    OverlayBase::paint (g);
    const float s = scale();
    const auto panel = panelBounds();

    const char* labels[] = { "VISUALIZER", "INTENSITY", "MPM FALLBACK" };
    g.setFont (Fonts::label (13.0f * s));
    for (int i = 0; i < 3; ++i)
    {
        g.setColour (Theme::label);
        g.drawText (labels[i], Rectangle<int> (panel.getX() + roundToInt (36 * s), panel.getY() + roundToInt ((90 + i * 74) * s),
                                               roundToInt (180 * s), roundToInt (38 * s)), Justification::centredLeft, false);
    }

    g.setFont (Fonts::value (13.0f * s));
    g.setColour (Theme::dim.brighter (0.3f));
    g.drawText (infoText, Rectangle<int> (panel.getX(), panel.getY() + roundToInt (330 * s), panel.getWidth(), roundToInt (30 * s)),
                Justification::centred, false);
}

//==============================================================================
static const char* helpText()
{
    return
R"(HEADER
VIEW  -  BASIC shows the essentials and the pitch graph; ADVANCED adds Flex-Tune, Natural Vibrato, Detune, Tracking, Create Vibrato, the vocoder and the scale tools.
INPUT TYPE  -  Detection range and latency. Soprano and Alto/Tenor run under 10 ms.
KEY / SCALE  -  The notes the tuner pulls towards. Custom is shaped on the keyboard or the note table.
PRESETS  -  Arrows step through presets. Click the name for Save, Save As, Delete, your User presets, Show Preset Folder, Default and the factory banks. A * means the preset was edited. Daft Punk presets switch the whole interface to the retro theme.
AUTO / GRAPH  -  GRAPH replaces the tool panels with a scrolling pitch graph (orange = detected, cyan = corrected).
CLASSIC  -  Vintage instant hard-tune steps. FORMANT  -  keeps formants in place when shifting (enables THROAT).
DETUNE  -  A4 reference (410-470 Hz). TRACKING  -  detector strictness. MIX  -  blend with the dry voice. BYPASS  -  keeps latency.

KNOBS
RETUNE SPEED  -  Time to reach the note (0-400 ms). Even at 0 a 6 ms glide stops zipper noise; CLASSIC gives the raw instant step.
FLEX-TUNE  -  Pitches within this many cents of the target are left alone.
NATURAL VIBRATO  -  Scales the singer's own vibrato (-12 to +12 dB).
HUMANIZE  -  Slows the retune on sustained notes only.
Knobs: drag, SHIFT for fine control, double-click to reset, mouse wheel, hover for the value.

CREATE VIBRATO
Adds a vibrato after tuning. SHAPE (None/Sine/Triangle/Square/Sawtooth), RATE, ONSET DELAY (wait after each new note), ONSET RATE (fade-in time), VARIATION (random drift), PITCH AMT (depth in cents), AMPLITUDE AMT (tremolo), FORMANT AMT (formant wobble, needs FORMANT on).

VOCODER
Robot voice. The carrier synth (Saw, Square, Pulse, Talk Box, Super Saw) follows the tuned pitch, or plays the MIDI notes you hold (chords). MIX blends vocoder vs tuned voice, BANDS sets the resolution, RESPONSE how fast it follows, SIBILANCE lets consonants through, FORMANT shifts the robot's vowels.

SCALE TOOLS AND NOTE TABLE
SET MAJOR / SET MINOR / SET ALL / BYPASS ALL / REMOVE ALL edit the whole scale. MIDI: TARGET NOTES lets MIDI notes set the target, LEARN SCALE builds a Custom scale from notes you play, ALL OCTAVES uses a MIDI note in whichever octave is nearest the voice. TARGETING: IGNORES VIBRATO keeps the held note when vibrato wobbles towards a neighbour.
The table lists the 12 notes from the key's root: BYPASS (orange) lets a note through, REMOVE takes it out of the scale. The arrows move the key.

KEYBOARD
KEYBOARD EDIT - REMOVE / BYPASS sets what clicking a key does. KEYBOARD MODE - LATCH keeps the last MIDI note as the target, MOMENTARY only while held.
TRANSPOSE (+/-24 st) and THROAT (formant shift) sit next to the note table.)";
}

HelpOverlay::HelpOverlay() : OverlayBase ("Help")
{
    panelDesign = { 360.0f, 110.0f, 1015.0f, 760.0f };
    text.setMultiLine (true, true);
    text.setReadOnly (true);
    text.setScrollbarsShown (true);
    text.setCaretVisible (false);
    text.setColour (TextEditor::backgroundColourId, Theme::well);
    text.setColour (TextEditor::outlineColourId, Colours::transparentBlack);
    text.setColour (TextEditor::textColourId, Theme::label);
    addAndMakeVisible (text);
}

void HelpOverlay::resized()
{
    const float s = scale();
    const auto panel = panelBounds();
    text.setBounds (panel.reduced (roundToInt (30 * s)).withTrimmedTop (roundToInt (40 * s)).withTrimmedBottom (roundToInt (60 * s)));
    text.setFont (Fonts::value (15.0f * s));
    text.setText (helpText(), false);
    closeButton.setBounds (Rectangle<int> (roundToInt (140 * s), roundToInt (40 * s))
                               .withCentre ({ panel.getCentreX(), panel.getBottom() - roundToInt (40 * s) }));
}
