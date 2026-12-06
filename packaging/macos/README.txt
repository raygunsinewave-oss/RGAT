RAYGUN AUTOTUNE V2  -  macOS (Apple Silicon + Intel)
=====================================================

INSTALL
1. Right-click "Install Raygun AutoTune V2.command" and choose Open, then Open again.
   (macOS asks because the file was downloaded and is not from the App Store.)
2. When it says "installed", open Ableton Live > Settings > Plug-Ins.
3. Turn on "Use Audio Units" and "Use VST3 Plug-in System Folders", then click Rescan.
4. Find it in the Browser under Plug-Ins > Raygun's Plugins > Raygun AutoTune V2.

MANUAL INSTALL (if the installer won't open)
Copy "Raygun AutoTune V2.component" to  ~/Library/Audio/Plug-Ins/Components/
Copy "Raygun AutoTune V2.vst3"      to  ~/Library/Audio/Plug-Ins/VST3/
Then run this once in Terminal:
  xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/Components/"Raygun AutoTune V2.component" ~/Library/Audio/Plug-Ins/VST3/"Raygun AutoTune V2.vst3"

If you previously built "Raygun MK1 AutoTune" yourself, delete it from those two folders first
(it uses the same plug-in ID).
