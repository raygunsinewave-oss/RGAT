#include "PluginEditor.h"
#include "UI/Theme.h"
#include "UI/Fonts.h"
#include <algorithm>

using namespace juce;

RaygunAudioProcessorEditor::RaygunAudioProcessorEditor (RaygunAudioProcessor& p)
    : AudioProcessorEditor (p),
      processor (p),
      header (p.apvts, p.presets),
      retuneKnob   (p.apvts, ParamIDs::retuneSpeed,    "Retune Speed",    KnobComponent::Style::large),
      flexKnob     (p.apvts, ParamIDs::flexTune,       "Flex-Tune",       KnobComponent::Style::large),
      vibratoKnob  (p.apvts, ParamIDs::naturalVibrato, "Natural Vibrato", KnobComponent::Style::large, true),
      humanizeKnob (p.apvts, ParamIDs::humanize,       "Humanize",        KnobComponent::Style::large),
      effects (p.apvts),
      tools (p),
      noteTable (p),
      transposeKnob (p.apvts, ParamIDs::transpose, "Transpose", KnobComponent::Style::small, true),
      throatKnob    (p.apvts, ParamIDs::throat,    "Throat",    KnobComponent::Style::small, true),
      keyboardEditSwitch (p.apvts, ParamIDs::keyboardEdit, "Keyboard Edit", "Remove", "Bypass"),
      keyboardModeSwitch (p.apvts, ParamIDs::keyboardMode, "Keyboard Mode", "Latch", "Momentary"),
      settings (p)
{
    setLookAndFeel (&lookAndFeel);
    setOpaque (false);   // the visualiser shows through a hole in the background

    addAndMakeVisible (header);
    for (auto* k : { &retuneKnob, &flexKnob, &vibratoKnob, &humanizeKnob, &transposeKnob, &throatKnob })
        addAndMakeVisible (*k);
    addAndMakeVisible (hud);
    addAndMakeVisible (effects);
    addAndMakeVisible (tools);
    addAndMakeVisible (noteTable);
    addChildComponent (graph);
    addAndMakeVisible (keyboard);
    addAndMakeVisible (keyboardEditSwitch);
    addAndMakeVisible (keyboardModeSwitch);
    addAndMakeVisible (retroOverlay);
    addChildComponent (settings);
    addChildComponent (help);

    header.onViewChanged      = [this] (bool adv) { setAdvancedView (adv); };
    header.onGraphModeChanged = [this] (bool g) { setGraphMode (g); };
    header.onSettingsClicked  = [this] { showOverlay (settings, true); };
    header.onHelpClicked      = [this] { showOverlay (help, true); };
    header.onPresetChanged    = [this] { applyTheme(); };

    auto cycleMode = [this] { setVisualizerMode ((visual.mode + 1) % VisualizerGL::getModeNames().size()); };
    hud.getVisualizer().onClicked = cycleMode;
    hud.onModeButton = cycleMode;

    keyboard.onNoteClicked = [this] (int pc) { processor.handleKeyboardNoteClick (pc); };

    settings.onClose = [this] { showOverlay (settings, false); };
    help.onClose     = [this] { showOverlay (help, false); };
    settings.onVisualizerModeChanged = [this] (int m) { setVisualizerMode (m); };
    settings.onIntensityChanged = [this] (float v)
    {
        processor.apvts.state.setProperty (UIStateIDs::visualizerAmount, v, nullptr);
        visual.intensity = v;
    };

    // THROAT only acts when FORMANT is on.
    formantWatcher = std::make_unique<ParameterAttachment> (*p.apvts.getParameter (ParamIDs::formant),
                                                            [this] (float v) { throatKnob.setEnabled (v > 0.5f); throatKnob.repaint(); });
    formantWatcher->sendInitialUpdate();

    // ---- restore UI state -------------------------------------------------------------------
    auto& state = processor.apvts.state;
    state.addListener (this);
    visual.mode = jlimit (0, 3, (int) state.getProperty (UIStateIDs::visualizerMode, 0));
    visual.intensity = (float) (double) state.getProperty (UIStateIDs::visualizerAmount, 0.8);
    advanced = (bool) state.getProperty (UIStateIDs::advancedView, true);
    graphMode = (bool) state.getProperty (UIStateIDs::graphMode, false);
    header.setAdvancedView (advanced);
    header.setGraphMode (graphMode);
    applyTheme();

    // ---- size: resizable with a fixed aspect ratio --------------------------------------
    setResizable (true, true);
    if (auto* c = getConstrainer())
    {
        c->setFixedAspectRatio (designWidth / designHeight);
        c->setSizeLimits ((int) (designWidth * 0.45f), (int) (designHeight * 0.45f),
                          (int) (designWidth * 1.6f), (int) (designHeight * 1.6f));
    }

    float k = (float) (double) state.getProperty (UIStateIDs::editorScale, 1.0);
    if (auto* display = Desktop::getInstance().getDisplays().getPrimaryDisplay())
        k = jmin (k, (float) display->userArea.getWidth() * 0.95f / designWidth,
                     (float) display->userArea.getHeight() * 0.90f / designHeight);
    k = jmax (0.45f, k);
    setSize (roundToInt (designWidth * k), roundToInt (designHeight * k));

    updateMiddleSection();
    hud.getVisualizer().attachTo (*this);
    startTimerHz (60);
}

RaygunAudioProcessorEditor::~RaygunAudioProcessorEditor()
{
    stopTimer();
    processor.apvts.state.removeListener (this);
    hud.getVisualizer().detach();
    setLookAndFeel (nullptr);
}

//==============================================================================
Rectangle<int> RaygunAudioProcessorEditor::scaled (float x, float y, float w, float h) const
{
    const float k = scale();
    return Rectangle<float> (x * k, y * k, w * k, h * k).toNearestInt();
}

void RaygunAudioProcessorEditor::resized()
{
    if (getWidth() <= 0 || getHeight() <= 0)
        return;   // not sized yet (called during construction)

    const float k = scale();
    lookAndFeel.setUiScale (k);

    header.setBounds (scaled (10, 10, 1715, 104));

    // Main row: two knobs per wing around the pitch HUD
    retuneKnob.setBounds   (scaled (50, 140, 250, 308));
    flexKnob.setBounds     (scaled (320, 140, 250, 308));
    vibratoKnob.setBounds  (scaled (1165, 140, 250, 308));
    humanizeKnob.setBounds (scaled (1435, 140, 250, 308));
    hud.setBounds (scaled (692.5f, 122, 350, 350));

    // Middle section
    effects.setBounds   (scaled (20, 484, 1695, 126));
    tools.setBounds     (scaled (20, 618, 1290, 40));
    noteTable.setBounds (scaled (20, 664, 1290, 92));
    transposeKnob.setBounds (scaled (1340, 646, 170, 104));
    throatKnob.setBounds    (scaled (1530, 646, 170, 104));
    graph.setBounds (scaled (20, 484, 1695, 272));

    // Keyboard section
    keyboardEditSwitch.setBounds (scaled (16, 770, 150, 250));
    keyboardModeSwitch.setBounds (scaled (1569, 770, 150, 250));
    keyboard.setBounds (scaled (178, 772, 1379, 248));

    retroOverlay.setBounds (getLocalBounds());
    settings.setBounds (getLocalBounds());
    help.setBounds (getLocalBounds());

    hud.getVisualizer().updateViewport();
    processor.apvts.state.setProperty (UIStateIDs::editorScale, k, nullptr);
}

//==============================================================================
void RaygunAudioProcessorEditor::paint (Graphics& g)
{
    // Several plug-in instances can be open with different themes; the palette is
    // global, so each editor re-applies its own before it (and its children) paint.
    if (Theme::retro != retroActive)
        Theme::applyPalette (retroActive);

    const float k = scale();
    const auto bounds = getLocalBounds().toFloat();

    // Leave a hole where the OpenGL visualiser renders.
    {
        const auto circle = getLocalArea (&hud.getVisualizer(), hud.getVisualizer().getLocalBounds()).toFloat();
        Path clip;
        clip.addRectangle (bounds);
        clip.addEllipse (circle.reduced (1.0f));
        clip.setUsingNonZeroWinding (false);
        g.reduceClipRegion (clip);
    }

    g.setGradientFill (ColourGradient (Theme::bgTop, 0.0f, 0.0f, Theme::bgBottom, 0.0f, bounds.getBottom(), false));
    g.fillRect (bounds);

    auto pt = [k] (float x, float y) { return Point<float> (x * k, y * k); };
    auto polygon = [&] (std::initializer_list<Point<float>> pts, float radius)
    {
        Path p;
        bool first = true;
        for (auto q : pts)
        {
            if (first) p.startNewSubPath (q); else p.lineTo (q);
            first = false;
        }
        p.closeSubPath();
        return p.createPathWithRoundedCorners (radius * k);
    };

    // ---- main row: angled wings and the recessed centre trapezoid ----------------------------
    const auto leftWing   = polygon ({ pt (10, 120),   pt (600, 120),  pt (640, 474),  pt (10, 474) },   14.0f);
    const auto centreWell = polygon ({ pt (614, 120),  pt (1121, 120), pt (1081, 474), pt (654, 474) },  14.0f);
    const auto rightWing  = polygon ({ pt (1135, 120), pt (1725, 120), pt (1725, 474), pt (1095, 474) }, 14.0f);
    Theme::drawRaisedPanel (g, leftWing, k);
    Theme::drawRaisedPanel (g, rightWing, k);
    Theme::drawRecessedWell (g, centreWell, k);

    for (auto [x0, x1] : { std::pair<float, float> { 607.0f, 647.0f }, std::pair<float, float> { 1128.0f, 1088.0f } })
    {
        g.setColour (Colours::black.withAlpha (0.7f));
        g.drawLine (Line<float> (pt (x0, 122), pt (x1, 472)), 3.0f * k);
        g.setColour (Theme::panelHighlight.withAlpha (0.35f));
        g.drawLine (Line<float> (pt (x0 + 2.0f, 122), pt (x1 + 2.0f, 472)), 1.0f * k);
    }

    auto screw = [&] (Point<float> c)
    {
        const float r = 5.5f * k;
        g.setGradientFill (ColourGradient (Theme::panelHighlight, c.x - r, c.y - r, Theme::bezel, c.x + r, c.y + r, false));
        g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
        g.setColour (Colours::black.withAlpha (0.7f));
        g.drawLine (c.x - r * 0.6f, c.y + r * 0.6f, c.x + r * 0.6f, c.y - r * 0.6f, 1.4f * k);
    };
    for (auto c : { pt (28, 138), pt (28, 456), pt (1707, 138), pt (1707, 456) })
        screw (c);

    // ---- middle section and keyboard section ---------------------------------------------------
    Path middle;
    middle.addRoundedRectangle (Rectangle<float> (10.0f * k, 478.0f * k, 1715.0f * k, 282.0f * k), 14.0f * k);
    Theme::drawRaisedPanel (g, middle, k);

    if (advanced && ! graphMode)
    {
        auto pitchBox = Rectangle<float> (1320.0f * k, 618.0f * k, 395.0f * k, 138.0f * k);
        Theme::drawModule (g, pitchBox, 10.0f * k, k);
        g.setFont (Fonts::label (12.0f * k));
        g.setColour (Theme::label);
        g.drawText ("PITCH", pitchBox.withHeight (28.0f * k), Justification::centred, false);
    }

    Path keySection;
    keySection.addRoundedRectangle (Rectangle<float> (10.0f * k, 764.0f * k, 1715.0f * k, 262.0f * k), 14.0f * k);
    Theme::drawRaisedPanel (g, keySection, k);

    Path keyBed;
    keyBed.addRoundedRectangle (Rectangle<float> (172.0f * k, 768.0f * k, 1391.0f * k, 254.0f * k), 8.0f * k);
    Theme::drawRecessedWell (g, keyBed, k);
}

//==============================================================================
void RaygunAudioProcessorEditor::setAdvancedView (bool adv)
{
    advanced = adv;
    header.setAdvancedView (adv);
    processor.apvts.state.setProperty (UIStateIDs::advancedView, adv, nullptr);
    updateMiddleSection();
}

void RaygunAudioProcessorEditor::setGraphMode (bool g)
{
    graphMode = g;
    header.setGraphMode (g);
    processor.apvts.state.setProperty (UIStateIDs::graphMode, g, nullptr);
    updateMiddleSection();
}

void RaygunAudioProcessorEditor::updateMiddleSection()
{
    // BASIC: essentials + pitch graph. ADVANCED: every tool, or the graph in GRAPH mode.
    const bool showGraph = graphMode || ! advanced;
    graph.setVisible (showGraph);
    for (Component* c : { (Component*) &effects, (Component*) &tools, (Component*) &noteTable,
                          (Component*) &transposeKnob, (Component*) &throatKnob })
        c->setVisible (! showGraph);

    flexKnob.setVisible (advanced);
    vibratoKnob.setVisible (advanced);
    repaint();
}

void RaygunAudioProcessorEditor::setVisualizerMode (int mode)
{
    visual.mode = jlimit (0, 3, mode);
    processor.apvts.state.setProperty (UIStateIDs::visualizerMode, visual.mode, nullptr);
    hud.getNoteDisplay().showModeName (VisualizerGL::getModeNames()[visual.mode]);
}

void RaygunAudioProcessorEditor::showOverlay (OverlayBase& overlay, bool shouldShow)
{
    if (shouldShow)
    {
        settings.setVisible (false);
        help.setVisible (false);
        if (&overlay == &settings)
            settings.refresh (hud.getVisualizer().isUsingGPU() ? "OpenGL" : "CPU");
        overlay.setVisible (true);
        overlay.toFront (true);
    }
    else
    {
        overlay.setVisible (false);
    }
}

//==============================================================================
void RaygunAudioProcessorEditor::valueTreePropertyChanged (ValueTree&, const Identifier& id)
{
    if (id == UIStateIDs::theme)
        applyTheme();
}

void RaygunAudioProcessorEditor::applyTheme()
{
    const bool retro = processor.apvts.state.getProperty (UIStateIDs::theme, "default").toString() == "retro";
    if (retro == retroActive && retro == Theme::retro)
        return;

    retroActive = retro;
    Theme::applyPalette (retro);
    lookAndFeel.refreshColours();
    sendLookAndFeelChange();   // combo boxes etc. pick up the new colours

    auto rgb = [] (Colour c) { return std::array<float, 3> { c.getFloatRed(), c.getFloatGreen(), c.getFloatBlue() }; };
    visual.retro = retro ? 1.0f : 0.0f;
    visual.baseCentre = rgb (Theme::visCentre);
    visual.baseEdge   = rgb (Theme::visEdge);
    visual.accent     = rgb (Theme::cyan);
    visual.accent2    = rgb (Theme::orange);

    repaint();
}

uint16_t RaygunAudioProcessorEditor::currentAllowedMask() const
{
    const int key = (int) processor.apvts.getRawParameterValue (ParamIDs::key)->load();
    const int scaleIndex = (int) processor.apvts.getRawParameterValue (ParamIDs::scale)->load();
    return (uint16_t) (raygun::ScaleQuantizer::scaleMask (key, scaleIndex) & ~processor.getRemovedMask() & 0xfff);
}

String RaygunAudioProcessorEditor::keyScaleText() const
{
    const int key = (int) processor.apvts.getRawParameterValue (ParamIDs::key)->load();
    const int scaleIndex = (int) processor.apvts.getRawParameterValue (ParamIDs::scale)->load();
    return getKeyNames()[key] + " " + getScaleNames()[scaleIndex].toUpperCase();
}

//==============================================================================
void RaygunAudioProcessorEditor::timerCallback()
{
    const double now = Time::getMillisecondCounterHiRes() * 0.001;
    const float dt = lastTimerTime > 0.0 ? (float) jlimit (0.001, 0.1, now - lastTimerTime) : 1.0f / 60.0f;
    lastTimerTime = now;

    auto& b = processor.bridge;
    const bool voiced          = b.voiced.load (std::memory_order_relaxed);
    const int  target          = b.targetNote.load (std::memory_order_relaxed);
    const float detectedHz     = b.detectedHz.load (std::memory_order_relaxed);
    const float detectedMidi   = b.detectedMidi.load (std::memory_order_relaxed);
    const float outputMidi     = b.outputMidi.load (std::memory_order_relaxed);
    const float deviation      = b.deviationCents.load (std::memory_order_relaxed);
    const float correction     = b.correctionCents.load (std::memory_order_relaxed);
    const float rms            = b.rms.load (std::memory_order_relaxed);
    const float peak           = b.peak.load (std::memory_order_relaxed);
    const uint32_t onsets      = b.onsetCounter.load (std::memory_order_relaxed);
    const bool midiTarget      = b.midiTargetActive.load (std::memory_order_relaxed);

    std::array<uint32_t, 4> midiNotes {};
    for (size_t i = 0; i < midiNotes.size(); ++i)
        midiNotes[i] = b.heldMidiNotes[i].load (std::memory_order_relaxed);

    // ---- HUD + note readout -----------------------------------------------------------
    hud.setMeter (voiced ? -correction : 0.0f, dt);
    auto& note = hud.getNoteDisplay();
    note.setReading (voiced, target, detectedHz, detectedMidi, midiTarget);
    note.setKeyScale (keyScaleText());
    note.advance (dt);

    // ---- keyboard, note table, graph -----------------------------------------------------
    const auto allowed = currentAllowedMask();
    const auto bypassed = processor.getBypassMask();
    const int key = (int) processor.apvts.getRawParameterValue (ParamIDs::key)->load();
    keyboard.setState (allowed, bypassed, voiced ? target : -1, midiNotes);
    noteTable.setState (key, allowed, bypassed, voiced && target >= 0 ? target % 12 : -1);
    graph.setScale (allowed, bypassed);
    graph.push (voiced, detectedMidi, outputMidi);

    // ---- visualiser state -------------------------------------------------------------------
    spectrum.update (b, b.sampleRate.load());
    visual.bands = spectrum.getBands();

    auto smooth = [] (float& v, float goal, float up, float down) { v += (goal > v ? up : down) * (goal - v); };
    smooth (visual.rms, rms, 0.5f, 0.1f);
    smooth (visual.peak, peak, 0.6f, 0.08f);
    smooth (visual.hasPitch, voiced ? 1.0f : 0.0f, 0.15f, 0.04f);
    smooth (visual.cents, voiced ? jlimit (-1.0f, 1.0f, deviation / 50.0f) : 0.0f, 0.15f, 0.15f);
    smooth (visual.correction, jlimit (0.0f, 1.0f, std::abs (correction) / 60.0f), 0.2f, 0.06f);
    smooth (visual.active, rms > 0.002f ? 1.0f : 0.0f, 0.12f, 0.02f);

    if (voiced && target >= 0)
    {
        // Move the hue along the shortest way round the colour wheel.
        const float targetHue = (float) (target % 12) / 12.0f;
        float diff = targetHue - visual.pitchHue;
        diff -= std::round (diff);
        visual.pitchHue = visual.pitchHue + diff * 0.12f;
        visual.pitchHue -= std::floor (visual.pitchHue);
    }

    for (auto& age : visual.ripples)
        age += dt;
    if (onsets != lastOnsetCount)
    {
        lastOnsetCount = onsets;
        auto oldest = std::max_element (visual.ripples.begin(), visual.ripples.end());
        *oldest = 0.0f;
    }
    visual.time += dt;

    hud.getVisualizer().setState (visual);
}
