# Raygun AutoTune V2

**Real-time vocal pitch correction by Raygun's Plugins.** VST3 / AU / Standalone, built with JUCE 8 (C++17).

![Raygun AutoTune V2](docs/screenshots/main.png)

| Daft Punk bank (retro theme) | Graph mode | Basic view, retro |
|---|---|---|
| ![](docs/screenshots/daft-punk-theme.png) | ![](docs/screenshots/graph-mode.png) | ![](docs/screenshots/basic-retro.png) |

*(Screenshots show the real editor running on Linux/Mesa OpenGL with a synthetic, deliberately off-pitch voice.)*

## What's new in V2

- **Smoother, more responsive tuning.** Measured on a realistic test singer with slides, drift, vibrato and breath noise, at hard-tune settings:

  | | V1 | V2 |
  |---|---|---|
  | Pitch error (RMS) | 22.7 cents | **4.2 cents** |
  | Worst error | 102 cents (wrong note) | **33 cents** |
  | Frames on the wrong note / glitching | 5.7 % | **1.6 %**, with no semitone flips |

  What changed:
  - Vibrato no longer flips the target to the neighbouring note (*Targeting: ignores vibrato*).
  - Pitch is held through breaths and noisy frames instead of dropping out mid-note.
  - Notes land in tune on the first frame instead of gliding up from the raw pitch.
  - A minimal 6 ms glide removes zipper noise on note changes. Classic keeps the instant step.
  - Upward shifts use longer, smoother PSOLA crossfades.
- **New layout** after the classic hardware tuner:
  - main row of four knobs around the pitch HUD,
  - CREATE VIBRATO and VOCODER row,
  - scale tools,
  - 12-note BYPASS/REMOVE table.
- **Preset browser in the header:** ‹ › arrows and a menu with Save, Save As, Delete, User, Show Preset Folder, Default, and **13 factory banks (65 presets)**.
- **Vocoder:** a polyphonic robot voice. The carrier follows the tuned pitch, or plays held MIDI chords.
- **Daft Punk bank:** selecting any preset in it switches the whole UI to a retro theme:
  - gold and LED pink on purple chrome,
  - pixel-font title,
  - LED dot-matrix note readout,
  - synthwave sun and grid in the visualizer,
  - CRT scanlines.
- **Create Vibrato, Mix, Learn Scale, All Octaves, and Set Major / Set Minor / Set All / Bypass All / Remove All.**

---

## Download (no building needed)

Ready-to-install builds are on the **[Releases page](../../releases/latest)**:

- **Raygun-AutoTune-V2-macOS.zip**: Audio Unit + VST3 for Apple Silicon and Intel Macs. Unzip it, right-click **Install Raygun AutoTune V2.command** and choose **Open**.
- **Raygun-AutoTune-V2-Windows.zip**: 64-bit VST3. Unzip it and double-click **Install Raygun AutoTune V2.bat**.

Then rescan plug-ins in your DAW. GitHub Actions (`.github/workflows/build.yml`) builds these automatically on every push. Each build runs the DSP tests on both systems, and validates the Audio Unit with `auval`.

## Building it yourself

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release          # fetches JUCE 8.0.4 automatically
cmake --build build --config Release
```

Plug-ins are written to `build/RaygunMK1AutoTune_artefacts/Release/`. See **[docs/BUILDING.md](docs/BUILDING.md)** for:
- Xcode (AU + VST3) and Visual Studio (VST3) builds,
- `auval` and pluginval,
- installing.

**Renaming:** change `RAYGUN_PLUGIN_NAME` at the top of `CMakeLists.txt`.

---

## Controls

### Header

| Control | What it does |
|---|---|
| **VIEW** | BASIC shows Retune Speed, Humanize, the meter and the pitch graph. ADVANCED shows everything. |
| **INPUT TYPE** | Detection range and latency. Soprano and Alto/Tenor run under 10 ms. |
| **KEY / SCALE** | The notes the tuner pulls towards: Chromatic, Major, Minor, Harmonic/Melodic Minor, Pentatonics, Blues, the modes, or Custom. |
| **Preset bar** | ‹ › step through presets. Click the name to open the preset menu (see below). A **\*** means the preset has been edited. |
| **AUTO / GRAPH** | GRAPH replaces the tool panels with a full-width scrolling pitch graph (orange = detected, cyan = corrected). |
| **CLASSIC** | Vintage instant hard-tune steps. Flex-Tune, Humanize and Natural Vibrato are ignored. |
| **FORMANT** | Keeps the voice's formants in place when shifting (no "chipmunk"). Needed for THROAT and the Formant Amt vibrato. |
| **DETUNE** | A4 reference, 410–470 Hz. |
| **TRACKING** | Detector strictness. Low follows breathy input; high rejects doubtful frames. |
| **MIX** | Blend of the processed voice with the dry voice. Use it for parallel layers such as octave stacks. |
| **BYPASS** | Bypass that keeps the latency, so tracks stay aligned. |
| ⚙ / ? | Settings (visualizer mode and intensity, MPM fallback, latency readout) and the built-in help. |

### Main knobs

| Knob | What it does |
|---|---|
| **RETUNE SPEED** (0–400 ms) | Time to reach the note. 0 = hard tune (with a 6 ms anti-zipper glide; CLASSIC is the raw step). |
| **FLEX-TUNE** (0–100 cents) | Pitches this close to the target are left alone, keeping expression. |
| **NATURAL VIBRATO** (±12 dB) | Scales the singer's own vibrato. |
| **HUMANIZE** (0–100) | Slows the retune on sustained notes only. |

Knob handling: drag (hold **Shift** for fine control), **double-click** to reset, use the **wheel**, and hover for the exact value.

### Create Vibrato

Adds a synthetic vibrato after tuning. It restarts on every new note.

| Control | What it does |
|---|---|
| **SHAPE** | None, Sine, Triangle, Square or Sawtooth. |
| **RATE** | 0.1–10 Hz. |
| **ONSET DELAY** | Silence after the note starts, before the vibrato begins. |
| **ONSET RATE** | Fade-in time. |
| **VARIATION** | Random drift of rate and depth. |
| **PITCH AMT** | Depth in cents. |
| **AMPLITUDE AMT** | Tremolo. |
| **FORMANT AMT** | Formant wobble. Needs FORMANT on. |

### Vocoder

| Control | What it does |
|---|---|
| **ON** | Turns the robot voice on. |
| **CARRIER** | Saw, Square, Pulse, Talk Box or Super Saw. The carrier follows the tuned pitch. While you **hold MIDI notes** it plays them as chords, up to four voices. |
| **MIX** | Vocoder vs the tuned voice. |
| **BANDS** | 8–32 bands. |
| **RESPONSE** | How fast the bands follow the voice. |
| **SIBILANCE** | Lets consonants through. |
| **FORMANT** | Shifts the robot's vowels. |

### Scale tools and note table

- **SET MAJOR / SET MINOR:** major or natural-minor scale in the current key, with all notes restored.
- **SET ALL:** chromatic, with no bypasses.
- **BYPASS ALL:** bypasses every note. Click again to clear.
- **REMOVE ALL:** removes every note, so you can then add notes back.
- **MIDI: TARGET NOTES:** MIDI notes set the target.
- **MIDI: LEARN SCALE:** the notes you play build a Custom scale.
- **MIDI: ALL OCTAVES:** a MIDI note targets that pitch in whichever octave is nearest the voice.
- **TARGETING: IGNORES VIBRATO:** on by default. A neighbouring note only takes over once the voice is clearly past the midpoint (0.3 st beyond it), or stays nearer to it for most of a vibrato cycle. Real note changes still switch immediately.
- **Note table:** shows the 12 notes from the key's root, with their cents.
  - **BYPASS** (orange) lets a note through uncorrected.
  - **REMOVE** takes a note out of the scale (the scale becomes Custom).
  - ◀ ▶ change the key.
- **PITCH box:** TRANSPOSE (±24 st) and THROAT (formant shift, needs FORMANT).

### Pitch HUD, visualizer and keyboard

- **Meter ring:** shows the correction being applied (orange = flat, cyan = sharp). HOLD freezes it.
- **Visualizer:** the OpenGL inner circle. Click it to cycle Kaleido, Spectral Bloom, Tunnel and Off/Classic.
- **Note readout:** the target note, the key and scale, and the detected note and frequency.
- **Keyboard:**
  - The cyan key is the target, and MIDI notes also light up.
  - Grey keys are outside the scale; orange bars mark bypassed notes.
  - **KEYBOARD EDIT** (REMOVE / BYPASS) sets what clicking a key does.
  - **KEYBOARD MODE**: LATCH keeps the last MIDI note as the target; MOMENTARY uses it only while held.

---

## Presets

Click the preset name to open the menu:
- **Save**: overwrites the current user preset.
- **Save As…**
- **Delete**
- **User ▸**: your presets.
- **Show Preset Folder**
- **Default**
- one submenu per bank.

Factory presets reset every "sound" control and then apply their own settings. Your key, scale, input type, note edits and MIDI settings are never changed. Hosts also see all 65 factory presets as programs, named "Bank: Preset".

| Bank | Presets |
|---|---|
| Raygun Essentials | Natural, Pop Polish, Hard Tune, Robot, Wide Vibrato |
| Hyperpop | Bubblegum +5, Nightcore Chipmunk +12, Glitch Angel, Crystal Trill, Digital Ache, Robo Duet (Octave Layer) |
| EDM | Festival Topline, Future Bass Chop +12, Deep House Natural, Vocal Chop -12, Big Room Vocoder Layer, Trance Gate Shimmer |
| Trap | Trap Hard Tune, Melodic Rap Light, Melodic Rap Heavy, Rage Lead, Ad-Lib Demon -12, Ad-Lib Chipmunk +12 |
| Underground | Plugg Float, Jerk Bounce, Digicore Glitch, Sigil Haze, Lo-Fi Demon -7 |
| Frost Children | Pitched Sibling +4, Speed Run Hard, Hearth Room Soft, Bloghouse Shout, Chipmunk Cover +7 |
| 2hollis | Jello Belt, Rave Scream, Boy Ballad Soft, Octave Stack +12, Glide Melody |
| Underscores | Wallsocket Gloss, Character Voice +5, Fishmonger Glitch, Narrator -5, Pop-Punk Hard |
| Charli XCX | Brat Club, 365 Party Hard, Vroom Vroom +5, Pop 2 Gloss, Sincere Ballad |
| CHE | Rest in Bass Rage, Baby Voice +5, Firework Falsetto, Goth Mania -3 |
| tdf | Hard Pitch, Jerk Chant, Pluggnb Float, Sped-Up Hook +4 |
| FakeMink | Nonchalant Drift, Sugar High +3, Electroclash Snap, London Haze |
| **Daft Punk** (retro theme) | One More Time, Harder Better Faster, Around the World, Digital Love, Something About Us, Instant Crush, Technologic, Television Rules the Nation, Robot Rock, Lose Yourself (Robot Choir), Get Lucky (Robot Backing) |

**How accurate are the artist banks?** No artist publishes their session settings. Each preset is built from what's documented and audible:
- how hard the tuning is,
- pitch and formant shifts (e.g. Charli XCX's deliberately audible Auto-Tune and PC Music-era pitched vocals, CHE's Auto-Tune-aided baby-voice falsetto, Frost Children's pitched-up hard-tuned vocals),
- vibrato behaviour,
- robot layers.

Treat them as authentic starting points, not exact recreations. A preset can't add the delays, reverbs and distortion these artists use, so add those after the plug-in.

**Daft Punk notes:**
- "One More Time": hard, vintage-style Auto-Tune, which matches the most-cited account of the track.
- "Harder Better Faster": vocoder in the style of the DigiTech Talker, with a saw carrier.
- "Around the World", "Digital Love": talk-box style vocoder.
- Play MIDI chords into the plug-in to get the polyphonic robot harmonies.
- The phaser on "One More Time" isn't included; add one after the plug-in.

---

## How it works

```
input ─┬─► PitchDetector ──► PitchCorrector ◄── ScaleQuantizer, MIDI, Create Vibrato
       │   (YIN + MPM,        (vibrato-proof targeting, retune, humanize, flex)
       │    continuity hold)          │ shift + period
       │                              ▼
       └──────────────────────► PitchShifter (PSOLA) ─► Vocoder blend ─► Mix ─► out
                                └─ FormantProcessor (LPC, THROAT)
```

- **PitchDetector**:
  - YIN and MPM run from one FFT correlation on a decimated signal, then the period is refined at full rate (about ±2 cents up to 1 kHz).
  - New in 1.1: inside a note, a weaker dip near the previous period is still accepted, and a failed frame holds the last pitch for about 20 ms, so breaths and noise don't drop the tuning mid-note.
- **PitchCorrector**:
  - Vibrato-proof targeting with dwell time.
  - Onset landing.
  - Retune glide with a 6 ms floor (Classic has none).
  - Humanize, Flex-Tune and Natural Vibrato.
- **PitchShifter**:
  - Low-latency, epoch-anchored TD-PSOLA. With no shift it is sample-exact (about 158 dB reconstruction SNR).
  - Crossfades scale with the period (up to 35 %) using latency headroom that already exists.
- **Vocoder**:
  - 8–32 band channel vocoder with PolyBLEP carriers and up to 4 MIDI voices.
  - Carrier pitch is delayed to line up with the latency.
  - Automatic make-up gain plus a safety limiter.

**Latency** (reported to the host):

| Input type | 44.1/48 kHz |
|---|---|
| Soprano | 8.8 ms |
| Alto/Tenor | 9.5 ms |
| Low Male | ~17 ms |
| Instrument | ~18 ms |
| Bass Instrument | ~36 ms |

**Real-time safety:** no allocations, locks or I/O on the audio thread. All parameters are automatable and saved with the session (including preset and theme). LEARN SCALE edits are applied from the message thread.

---

## Project layout

```
CMakeLists.txt              product name, codes, bundle ID, formats, tests
Source/
  PluginProcessor.*         parameters, MIDI, bypass, state, programs, scale tools
  PluginEditor.*            layout, panels, theme switching, 60 Hz GUI model
  Parameters.*              parameter IDs, ranges, choice lists
  PresetManager.*, FactoryPresets.cpp   banks, user presets, menu actions
  Shared/AnalysisBridge.h   lock-free audio -> GUI hand-off
  DSP/  PitchDetector, PitchCorrector, ScaleQuantizer, PitchShifter, FormantProcessor,
        VibratoGenerator, Vocoder, VocalEngine, DspCommon
  UI/   CustomLookAndFeel, Theme (switchable palettes), Fonts, KnobComponent, Controls,
        HeaderBar, PresetBar, PitchHUD, VisualizerGL + Shaders.h, NoteDisplay,
        EffectsPanel (+ retro overlay), ScalePanel (tools + note table), PianoKeyboard,
        GraphView, Overlays, SpectrumAnalyser
Resources/Fonts/            Montserrat + Press Start 2P (SIL OFL, licences included)
Tests/DspTests.cpp          headless test runner (47 checks + quality metrics)
```

## Tests

```bash
./build/RaygunDspTests_artefacts/Release/RaygunDspTests
```

The runner prints the quality metrics above, then checks:
- detector accuracy at 44.1–192 kHz,
- sample-exact transparency,
- hard-tune accuracy, transpose, MIDI targets and formant/throat behaviour,
- Create Vibrato depth and rate,
- vocoder pitch-following and MIDI chords,
- MIX, LEARN SCALE and click-free INPUT TYPE switching,
- level safety under random automation of every parameter,
- CPU load.

## Licences

- **Code:** yours (Raygun's Plugins). JUCE is used under AGPLv3, or under a commercial JUCE licence for closed-source distribution.
- **Fonts:** Montserrat and Press Start 2P, both under the SIL Open Font License 1.1 (see `Resources/Fonts/`).
- **Names:**
  - "Auto-Tune" is a registered trademark of Antares Audio Technologies. Check the product name before a public release.
  - Artist and song names identify the style a preset aims for. The plug-in isn't affiliated with or endorsed by any of the artists, so consider renaming those presets if you distribute the plug-in commercially.
