# Building, installing and validating

## Requirements

| Platform | Toolchain | Formats |
|---|---|---|
| macOS 10.13+ | Xcode 14+ and CMake 3.22+ | AU, VST3, Standalone |
| Windows 10/11 | Visual Studio 2022 (Desktop C++ workload) and CMake 3.22+ | VST3, Standalone |
| Linux (optional) | GCC 11+/Clang 14+, CMake, and `libasound2-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libfreetype-dev libfontconfig1-dev libgl1-mesa-dev` | VST3, Standalone |

CMake fetches **JUCE 8.0.4** automatically. To use your own checkout instead, add `-DRAYGUN_JUCE_DIR=/path/to/JUCE`.

Useful options:

| Option | Default | Meaning |
|---|---|---|
| `RAYGUN_COPY_AFTER_BUILD` | `OFF` | Copy the plug-ins into the system plug-in folders after building |
| `RAYGUN_BUILD_TESTS` | `ON` | Build the `RaygunDspTests` runner |
| `RAYGUN_JUCE_DIR` | empty | Use a local JUCE checkout instead of downloading one |

---

## Updating an existing build

To update, unzip the new version over your project folder, or into a new folder, then rebuild:

```bash
cmake --build build --config Release
```

If you build into an existing `build` folder and CMake complains, delete the `build` folder and configure again. Then rescan plug-ins in your DAW, or restart it. Your saved sessions and user presets keep working.

---

## macOS: Xcode (AU + VST3)

1. Generate a universal (Apple Silicon + Intel) Xcode project:

   ```bash
   cmake -B build-xcode -G Xcode -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"
   ```

2. Build from the command line:

   ```bash
   cmake --build build-xcode --config Release
   ```

   Or open `build-xcode/RaygunMK1AutoTune.xcodeproj` and build the `RaygunMK1AutoTune_AU`, `RaygunMK1AutoTune_VST3` or `RaygunMK1AutoTune_Standalone` scheme with the Release configuration.

3. The plug-ins land in `build-xcode/RaygunMK1AutoTune_artefacts/Release/`:
   - `AU/Raygun AutoTune V2.component` → copy to `~/Library/Audio/Plug-Ins/Components/`
   - `VST3/Raygun AutoTune V2.vst3` → copy to `~/Library/Audio/Plug-Ins/VST3/`
   - `Standalone/Raygun AutoTune V2.app`

   You can skip the copying by configuring with `-DRAYGUN_COPY_AFTER_BUILD=ON`.

### Validating the Audio Unit with `auval`

The AU is registered as a **music effect** (`aumf`, an effect that also accepts MIDI) with subtype `Rmk1` and manufacturer `Rygn`.

1. Make macOS rescan its components after installing or rebuilding:

   ```bash
   killall -9 AudioComponentRegistrar
   ```

2. Confirm the plug-in is listed:

   ```bash
   auval -a | grep -i raygun
   ```

3. Run the full validation. It should end with `AU VALIDATION SUCCEEDED`:

   ```bash
   auval -v aumf Rmk1 Rygn
   ```

4. Logic Pro runs the same check through **Settings → Plug-in Manager → Reset & Rescan Selection**.

To distribute outside your own machine, sign and notarise the bundles. Use a "Developer ID Application" certificate:

```bash
codesign --force --deep --options runtime --timestamp -s "Developer ID Application: <Your Name> (<TEAMID>)" "Raygun AutoTune V2.component"
```

Then notarise with `xcrun notarytool submit … --wait` and staple with `xcrun stapler staple`.

---

## Windows: Visual Studio 2022 (VST3)

Run these in a **Developer PowerShell for VS 2022**:

1. Generate the solution:

   ```bash
   cmake -B build-vs -G "Visual Studio 17 2022" -A x64
   ```

2. Build:

   ```bash
   cmake --build build-vs --config Release
   ```

   Or open `build-vs\RaygunMK1AutoTune.sln`, choose **Release | x64**, and build `RaygunMK1AutoTune_VST3` (and `RaygunMK1AutoTune_Standalone` if you want it).

3. Copy `build-vs\RaygunMK1AutoTune_artefacts\Release\VST3\Raygun AutoTune V2.vst3` into `C:\Program Files\Common Files\VST3\`. Copying there needs an administrator prompt; `-DRAYGUN_COPY_AFTER_BUILD=ON` does it for you if Visual Studio is running elevated.

4. Rescan plug-ins in your DAW.

---

## Linux (optional)

```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
```

```bash
cmake --build build
```

Copy `build/RaygunMK1AutoTune_artefacts/Release/VST3/Raygun AutoTune V2.vst3` to `~/.vst3/`.

---

## Testing

### DSP unit tests (all platforms)

Run the headless runner from your build directory. It exits with 0 when everything passes:

```bash
./build/RaygunDspTests_artefacts/Release/RaygunDspTests
```

On Windows the runner is `build-vs\RaygunDspTests_artefacts\Release\RaygunDspTests.exe`.

### pluginval (recommended for every release)

[pluginval](https://github.com/Tracktion/pluginval) from Tracktion stress-tests a plug-in the way hosts do: threading, state, automation and editor.

macOS / Linux:

```bash
pluginval --strictness-level 10 --validate "build/RaygunMK1AutoTune_artefacts/Release/VST3/Raygun AutoTune V2.vst3"
```

Windows:

```bash
pluginval.exe --strictness-level 10 --validate "build-vs\RaygunMK1AutoTune_artefacts\Release\VST3\Raygun AutoTune V2.vst3"
```

On macOS you can also validate the AU by passing the `.component` path.

### Manual checks in a DAW

1. **Latency:** put the plug-in on a vocal track with a duplicate dry track and bypass the plug-in. The two should null (the host compensates the reported latency, and bypass keeps it).
2. **Automation:** automate Retune Speed and Transpose during playback. There should be no zipper noise.
3. **Session recall:** save and reopen the project. All controls, keyboard edits, view, graph mode, visualizer mode and window size should come back.
4. **MIDI:** route a MIDI track to the plug-in (in Logic, put the AU on a MIDI-controlled effect slot). Latch and Momentary should behave as described in the README.
