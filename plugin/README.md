# Lowrey FM plugin (Audio Unit) and standalone app

The Lowrey FM firmware (`../main.c`) as an instrument plugin for Logic Pro (and any Mac DAW that takes Audio Units) and a standalone app: the same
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

GitHub builds it: open the repository's **Actions** tab, the latest
"Build the Logic plugin" run, and download **Lowrey-FM-for-Logic** at the bottom.

## Installing

1. Unzip `Lowrey-FM-AU.zip` and put **Lowrey FM.component** in
   `~/Library/Audio/Plug-Ins/Components` (in Finder: Go → Go to Folder…).
2. It isn't signed by Apple, so macOS will ask the first time: if Logic says it can't
   be opened, go to **System Settings → Privacy & Security** and click **Open Anyway**,
   or run `xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/Components/"Lowrey FM.component"`
   in Terminal.
3. Open Logic (it checks new plugins on start), make a Software Instrument track, and
   choose **AU Instruments → dialAdrone → Lowrey FM**.

## Building by hand (on a Mac)

    cmake -S plugin -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"
    cmake --build build --config Release

JUCE (8.0.4) is downloaded by CMake. Lowrey FM is GPL-3.0; JUCE is used under its
AGPLv3 licence.
