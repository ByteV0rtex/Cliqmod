# Firmware

| Folder | What | Status |
|---|---|---|
| [`Brain`](Brain/) | The brain: ESP32-S3, Arduino. Display, menus, profiles, key mappings, USB-MIDI, web UI and the module bus. | v0.5.0. The LCD build has run on the prototype; the OLED build hasn't been tried on hardware yet. |
| [`Pico`](Pico/README.md) | Module simulator: a Raspberry Pi Pico 2 that acts as one or two modules, for testing the brain without module hardware. | Compiles; not yet run on hardware. |
| [`Fader`](Fader/README.md) | The Knob + Slider module (CH32V003). | Not written yet. The README is its spec. |
| [`Buttons`](Buttons/README.md) | The Button Matrix module (CH32V003). | Not written yet. The README is its spec. |
| [`Old`](Old/) | `mock-server.js`: a fake brain API, so the apps can be built and tested with no hardware. It reads the web UI out of `Brain/Brain.ino`. | |

Each Arduino sketch sits in a folder with the same name (`Brain/Brain.ino`, `Pico/Pico.ino`), which is what the Arduino IDE expects. Open the `.ino` directly.
