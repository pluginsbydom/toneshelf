# ToneShelf

ToneShelf is a guitar amp and effects rack for Windows, as a VST3 plugin and a standalone app. Pick effects from the list on the left and they stack up in the rack from top to bottom, which is the order the sound goes through them. Move, switch off, or remove any of them, and save the rack as a preset.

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
- The preset menu has 10 built-in presets. **Save preset...** writes your own to `%APPDATA%\ToneShelf\Presets`, and they appear in the menu under **Yours**.

## Automation

The host sees 12 slots of 8 knobs, plus a switch per slot and the input, output, and channel controls. Each effect keeps its slot while it is in the rack, so automation stays with the effect when you move it. The host shows each knob under the effect's name, for example `3 Amplifier Gain`. Removing an effect frees its slot for the next one you add.

## Build

Needs Windows 10 or 11, Visual Studio 2022 with **Desktop development with C++**, and CMake 3.24 or newer. CMake fetches JUCE 9.0.2. From this folder:

```powershell
./scripts/build.ps1          # builds and runs the tests
./scripts/install-vst3.ps1   # copies the VST3 to the per-user VST3 folder; -SystemWide for all users
```

The VST3 and the standalone app are in `build-ninja/ToneShelf_artefacts/Release`.

## Tests

```powershell
./scripts/test.ps1
```

The tests play generated guitar notes through the plugin. They check that every effect changes the sound and is silent when switched off, stays stable at the extremes of its knobs at 22 to 192 kHz, and rings out to silence. They measure the gate, the compressor ratio, delay timing and tempo sync, ping pong, pitch intervals and reverb decay. They also check that a rack edit does not click, that projects and presets restore, and that each built-in preset plays at a usable level. That last check prints each preset's level, peak and CPU use.

## License

ToneShelf builds with JUCE under the AGPLv3, so the built plugin and app are under the AGPLv3. The Barlow Semi Condensed font is under the [SIL Open Font License](assets/fonts/OFL.txt). VST is a registered trademark of Steinberg Media Technologies GmbH.
