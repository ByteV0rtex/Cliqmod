# Firmware

| Folder | What | Status |
|---|---|---|
| [`Brain`](Brain/) | The brain: ESP32-S3, Arduino. Display, menus, profiles, key mappings, USB-MIDI, web UI and the module bus. | v0.5.1. The LCD build of 0.5.0 has run on the prototype; the OLED build hasn't been tried on hardware yet. 0.5.1 decodes the encoder the way the modules do. |
| [`BrainTest`](BrainTest/README.md) | Bring-up test for a newly soldered brain: pull-ups, solder bridges, the OLED, encoder, buttons and both side connectors, on the OLED and the serial monitor. | v1.0. Compiles; not yet run on hardware. |
| [`Pico`](Pico/README.md) | Module simulator: a Raspberry Pi Pico 2 that acts as one or two modules, for testing the brain without module hardware. The module firmware grew out of it. | Has run on hardware with brain firmware 0.5.0. |
| [`Fader`](Fader/README.md) | The Knob + Slider module (RP2040-Zero, Arduino): 2 encoders, 2 faders. | v0.1.0. Compiles; not yet run on hardware. |
| [`Buttons`](Buttons/README.md) | The Button Matrix module (RP2040-Zero, Arduino): 4×4 keys. | v0.1.0. Compiles; not yet run on hardware. |
| [`Old`](Old/) | `mock-server.js`: a fake brain API, so the apps can be built and tested with no hardware. It reads the web UI out of `Brain/Brain.ino`. | |

Each Arduino sketch sits in a folder with the same name (`Brain/Brain.ino`, `Pico/Pico.ino`, `Fader/Fader.ino`, `Buttons/Buttons.ino`), which is what the Arduino IDE expects. Open the `.ino` directly.

**`ModuleBus.h`** is the module bus code that both modules share: addressing, the event queue, INT, which face is upstream, and the serial commands. The Arduino IDE can't share a file between two sketch folders, so `Fader/` and `Buttons/` each have a copy. **Keep the two copies identical:** change one, copy it over the other, and check with:

```bash
cmp Firmware/Fader/ModuleBus.h Firmware/Buttons/ModuleBus.h && echo same
```
