#!/bin/bash
# Installs Raygun AutoTune V2 (Audio Unit + VST3) for the current user.
# First time: right-click this file > Open > Open (macOS asks because it was downloaded).
set -e
cd "$(dirname "$0")"

AU_DIR="$HOME/Library/Audio/Plug-Ins/Components"
VST3_DIR="$HOME/Library/Audio/Plug-Ins/VST3"
mkdir -p "$AU_DIR" "$VST3_DIR"

rm -rf "$AU_DIR/Raygun AutoTune V2.component" "$VST3_DIR/Raygun AutoTune V2.vst3"
cp -R "Raygun AutoTune V2.component" "$AU_DIR/"
cp -R "Raygun AutoTune V2.vst3" "$VST3_DIR/"

# Downloaded files are quarantined by macOS; clear that so DAWs can load the plug-in.
xattr -dr com.apple.quarantine "$AU_DIR/Raygun AutoTune V2.component" "$VST3_DIR/Raygun AutoTune V2.vst3" 2>/dev/null || true

# Make macOS re-scan Audio Units.
killall -9 AudioComponentRegistrar 2>/dev/null || true

echo ""
echo "Raygun AutoTune V2 is installed."
echo "Open Ableton > Settings > Plug-Ins, turn on Audio Units and VST3 system folders, then Rescan."
echo ""
read -n 1 -s -r -p "Press any key to close this window."
