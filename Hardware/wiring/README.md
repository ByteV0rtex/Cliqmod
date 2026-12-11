# Perfboard wiring (stage 2)

Hole-by-hole wiring for the hand-soldered prototypes. Each board is drawn to scale from
the parts side, with the case's back edge (where the USB cable leaves) at the top. Holes
are named by column and row from the top-left hole: "C4 R10" is the 5th column, 11th row.

| Diagram | Board | Case |
|---|---|---|
| [Brain](brain-perfboard.svg) | 6 × 8 cm (22 × 27 holes), ESP32-S3 board in two 22-pin female headers, 10 holes apart | `lcd-perfboard` / `oled-perfboard` |
| [Knob + Slider](knob-slider-perfboard.svg) | 4 × 6 cm (14 × 20 holes), RP2040-Zero on two 9-pin male headers | `fader` |
| [Button Matrix](button-matrix-perfboard.svg) | 4 × 6 cm (14 × 20 holes), RP2040-Zero, plus the 4 × 4 switch matrix | `buttons` |

How to read them:
- **Solid coloured line:** insulated wire on the top side.
- **Dashed line:** insulated wire on the bottom side.
- **Wide pale line:** a solder bridge or bare tinned wire on the bottom, joining a row or
  column of holes.
- **Ring:** a soldered joint. A wire that crosses a row without a ring doesn't join it.

The pins match the firmware: [`Firmware/Brain`](../../Firmware/Brain/Brain.ino),
[`Firmware/Fader`](../../Firmware/Fader/README.md) and
[`Firmware/Buttons`](../../Firmware/Buttons/README.md). The cases are in
[`Hardware/cad`](../cad/README.md).

Once the brain's board is soldered, check it before the first power-up and flash the
bring-up test: [`Firmware/BrainTest`](../../Firmware/BrainTest/README.md). It finds solder
bridges, missing pull-ups and miswired controls before the real firmware goes on.

The diagrams are generated, so edit the script rather than the SVGs:

```bash
cd Hardware/wiring && python3 make_wiring.py
```

![Brain](brain-perfboard.svg)
![Knob + Slider](knob-slider-perfboard.svg)
![Button Matrix](button-matrix-perfboard.svg)
