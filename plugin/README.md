# Lowrey FM plugin (Audio Unit, VST3) and standalone app

The Lowrey FM firmware (`../main.c`) as an instrument plugin (Audio Unit for Logic, VST3 for other DAWs, on Mac and Windows) and a standalone app: the same
code as on the FM-1, with its screen in the plugin's window.

**Free to use. Venmo: @wingnutmuseum to donate.**

- **The screen:** always shows your bank. Click a card to switch that voice (or beat)
  on or off; hold it as you'd hold the FM-1's button.
- **MODE knob:** steps through the banks: LOWREY, THRIFT, GLITCH, SHAPES, XYLO, POCKET,
  FARFISA, OMNI, HAMMOND, RHYTHM. (No sequencers: sequence it from your DAW.)
- **Knobs:** TEMPO (on FARFISA: its presets; on OMNI: its bank slot), MELLO, and the
  bank's four, laid out as on its screen.
- **FX monitor:** click a tab (REV, ECHO, TAPE, WARM, VIB, CRUSH, ENV) to pick an effect,
  drag its bars to change it, click ON/OFF (or the **FX** button) to switch it.
- **ARP monitor:** drag a value up or down to change it; ON/OFF or the **ARP** button
  switches the arpeggiator.
- **OCT - / OCT +:** move the notes you play by an octave (up to two), as the FM-1's
  keys do. HOLD as on the FM-1.
- **FARFISA:** < VIB / VIB > pick the vibrato, BOOST steps the booster (OFF, MTB, MTB+,
  ALL). **HAMMOND:** < LESLIE / LESLIE > set the Leslie.
- **PLAY** starts or stops the RHYTHM bank's beat; **TAP** taps a tempo. The tempo
  follows your DAW while FOLLOW DAW TEMPO is ticked.
- **Settings:** saved with your project and in your DAW's preset menu. Each copy of
  the plugin has its own. Drag the window's corner to make it bigger or smaller.

## Getting it

Download the zips from the **Releases** page (or, for the newest build: the repository's **Actions** tab, the
latest "Build the Logic plugin" run, **Lowrey-FM-for-Logic** (Mac) or **Lowrey-FM-for-Windows** at the bottom).

| File | What it is |
|---|---|
| `Lowrey-FM-AU.zip` | Mac: the Audio Unit, for Logic (and GarageBand, MainStage) |
| `Lowrey-FM-VST3-Mac.zip` | Mac: the VST3, for Ableton Live, Reaper, Bitwig, Cubase, Studio One… |
| `Lowrey-FM-Standalone.zip` | Mac: the app, no DAW needed |
| `Lowrey-FM-VST3-Windows.zip` | Windows: the VST3 |
| `Lowrey-FM-Windows-App.zip` | Windows: the app (keep the two files together) |

## Installing on a Mac

1. Unzip, then put **Lowrey FM.component** in `~/Library/Audio/Plug-Ins/Components`, and/or
   **Lowrey FM.vst3** in `~/Library/Audio/Plug-Ins/VST3` (in Finder: Go → Go to Folder…).
   The app can go anywhere (Applications).
2. It's free and not signed by Apple, so macOS blocks it the first time. Paste this in
   Terminal and press Return (once for each one you use):

       xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/Components/"Lowrey FM.component"
       xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/"Lowrey FM.vst3"
       xattr -dr com.apple.quarantine /Applications/"Lowrey FM.app"

3. Open Logic (it checks new plugins on start), make a Software Instrument track, and
   choose **AU Instruments → dialAdrone → Lowrey FM**. If Logic says it failed, open
   **Logic Pro → Settings → Plug-in Manager**, find Lowrey FM and click **Reset & Rescan Selection**.

## Installing on Windows

1. Unzip `Lowrey-FM-VST3-Windows.zip` and put the **Lowrey FM.vst3** folder in
   `C:\Program Files\Common Files\VST3`. Rescan plugins in your DAW.
2. The app: unzip `Lowrey-FM-Windows-App.zip` anywhere and run **Lowrey FM.exe**. If Windows
   SmartScreen warns, click **More info → Run anyway**.

## Building by hand

Mac:

    cmake -S plugin -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"
    cmake --build build --config Release

Windows (Visual Studio 2022 with its C++ Clang tools):

    cmake -S plugin -B build -G "Visual Studio 17 2022" -A x64 -T ClangCL
    cmake --build build --config Release

JUCE (8.0.4) is downloaded by CMake. Lowrey FM is GPL-3.0; JUCE is used under its
AGPLv3 licence.
