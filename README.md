# ToneShelf

ToneShelf is a guitar amp and effects rack for Windows and macOS, as a VST3 plugin and a standalone app. Pick effects from the list on the left and they stack up in the rack from top to bottom, which is the order the sound goes through them. Move, switch off, or remove any of them, and save the rack as a preset.

## Install

Download the installer for your computer, run it, then rescan plugins in your DAW.

- **[Windows](https://github.com/pluginsbydom/toneshelf/releases/latest/download/ToneShelf-Setup.exe)**: 64-bit Windows 10 or 11. The installer is not code-signed, so Windows may warn about an unknown publisher. It puts `ToneShelf.vst3` in `C:\Program Files\Common Files\VST3` and the standalone app in `C:\Program Files\Plugins by Dom\ToneShelf`. Uninstall it from Windows settings like any app.
- **[macOS](https://github.com/pluginsbydom/toneshelf/releases/latest/download/ToneShelf-macOS.pkg)**: macOS 11 or newer, on Apple Silicon or Intel. The installer is not signed with an Apple Developer ID, so macOS blocks it at first: open it once, then go to **System Settings > Privacy & Security** and click **Open Anyway**. It puts `ToneShelf.vst3` in `/Library/Audio/Plug-Ins/VST3` and `ToneShelf.app` in `/Applications`.

Your saved presets stay when you uninstall. Older versions and SHA256 checksums are on the [Releases](https://github.com/pluginsbydom/toneshelf/releases) page.

## Effects

| Family | Effects |
| --- | --- |
| Dynamics | Noise gate, Compressor |
| Drive | Overdrive, Distortion, Fuzz |
| Amp | Amplifier with clean, crunch and lead channels; Cabinet with three speaker sizes |
| Tone | Equalizer, Wah that follows a pedal position, your playing, or an LFO; Pitch shifter |
| Modulation | Chorus, Flanger, Phaser, Tremolo |
| Delay and reverb | Delay with stereo and ping pong modes, Reverb |

The rack holds up to 12 effects, and the same effect can appear more than once. Rates and delay times can follow the song's tempo. The drives and the amp run at four times the sample rate.

## Use it

- Click an effect to add it at the bottom of the rack, or drag it to where it should go.
- Drag an effect by its face, or use its arrows, to move it. The red lamp switches it on and off.
- Double-click a knob to reset it. Click its value to type one.
- **Guitar is on** picks the input channel when the guitar is plugged into one input of a stereo track.
- The preset menu has 10 built-in presets. **Save preset...** writes your own to `%APPDATA%\ToneShelf\Presets` on Windows or `~/Library/Application Support/ToneShelf/Presets` on macOS, and they appear in the menu under **Yours**.

## Automation

The host sees 12 slots of 8 knobs, plus a switch per slot and the input, output, and channel controls. Each effect keeps its slot while it is in the rack, so automation stays with the effect when you move it. The host shows each knob under the effect's name, for example `3 Amplifier Gain`. Removing an effect frees its slot for the next one you add.

## Build

Needs Windows 10 or 11, Visual Studio 2022 with **Desktop development with C++**, and CMake 3.24 or newer. CMake fetches JUCE 9.0.2. From this folder:

```powershell
./scripts/build.ps1          # builds and runs the tests
./scripts/install-vst3.ps1   # copies the VST3 to the per-user VST3 folder; -SystemWide for all users
```

The VST3 and the standalone app are in `build-ninja/ToneShelf_artefacts/Release`.

## Build the installer

Needs [Inno Setup 6](https://jrsoftware.org/isinfo.php) (`winget install JRSoftware.InnoSetup`):

```powershell
./scripts/build-installer.ps1
```

The result is `installer/build/out/ToneShelf-Setup.exe`. Add `-TestRoot C:\some\folder` for a copy that installs into that folder without admin rights.

On a Mac, with the Xcode command line tools and `brew install cmake ninja`:

```sh
./scripts/build.sh            # builds and runs the tests
./scripts/install-vst3.sh     # copies the VST3 to ~/Library/Audio/Plug-Ins/VST3
./scripts/build-installer.sh  # makes installer/build/out/ToneShelf-macOS.pkg
```

To remove what the macOS installer added:

```sh
sudo rm -rf /Applications/ToneShelf.app /Library/Audio/Plug-Ins/VST3/ToneShelf.vst3 "/Library/Application Support/Plugins by Dom/ToneShelf"
```

## Release a version

Every push is built and tested, but nothing is released until someone starts it:

1. Raise the version in `CMakeLists.txt` and push it to `master`.
2. Run the **Release** workflow from the Actions tab, or `gh workflow run release.yml`. It builds both installers into a draft release.
3. Try the installers, then publish the draft.

## Tests

```powershell
./scripts/test.ps1
```

The tests play generated guitar notes through the plugin. They check that every effect changes the sound and is silent when switched off, stays stable at the extremes of its knobs at 22 to 192 kHz, and rings out to silence. They measure the gate, the compressor ratio, delay timing and tempo sync, ping pong, pitch intervals and reverb decay. They also check that a rack edit does not click, that projects and presets restore, and that each built-in preset plays at a usable level. That last check prints each preset's level, peak and CPU use.

## License

ToneShelf's source code is under the [MIT license](LICENSE). It builds with JUCE under the AGPLv3, so the built plugin, app and installer are distributed under the [AGPLv3](installer/AGPL-3.0.txt). If you want to ship a closed-source build, you need your own [JUCE license](https://juce.com/get-juce/). The Barlow Semi Condensed font is under the [SIL Open Font License](assets/fonts/OFL.txt). VST is a registered trademark of Steinberg Media Technologies GmbH.
