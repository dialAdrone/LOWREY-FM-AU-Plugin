# Lowrey FM for Logic (Audio Unit)

The Lowrey FM firmware (`../main.c`) as an instrument plugin for Logic Pro: the same
code as on the FM-1, with its screen in the plugin's window.

- **Cards:** click a card on the screen to switch that voice (or beat) on or off.
  Hold it as you'd hold the FM-1's button.
- **MODE knob:** steps through every bank and screen: LOWREY, THRIFT, GLITCH, SHAPES,
  XYLO, POCKET, FARFISA, OMNI, HAMMOND, RHYTHM, the drum sequencer, the sequencer, ARP,
  reverb, echo, tape, warmth, vibrato, crush, envelope and GLOBAL.
- **Knobs:** labelled with what they do on the screen you're on.
- **Tempo:** follows Logic's tempo (switch "Follow Logic's tempo" off to set it on the
  screens, as on the FM-1).
- **Drum sequencer:** click a drum's name to pick it, a step to turn it on or off; PLAY
  and REC are under the screen. The sequencer: click a step to put the cursor there.
- **Settings:** saved with your Logic project and in Logic's preset menu. Each copy of
  the plugin has its own.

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
