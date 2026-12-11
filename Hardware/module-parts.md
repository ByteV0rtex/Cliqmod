# Module parts lists

Parts for the two input modules, in three stages:

1. **Breadboard prototype:** enough to run the module firmware on the brain and prove the bus, the controls and the LEDs.
2. **Perfboard prototype:** a hand-soldered module in a 3D-printed case that snaps onto the brain's perfboard case.
3. **Finished module:** everything for one real module (PCB, connectors, magnets, enclosure).

Quantities are **per module**. Pin numbers and wiring are in the firmware READMEs: [Knob + Slider](../Firmware/Fader/README.md) and [Button Matrix](../Firmware/Buttons/README.md). The electrical rules (connector, regulator, LED level, power budget) are in the main README under *Module connector*.

## 1. Breadboard prototype

One RP2040-Zero can run either module: flash `Fader.ino` or `Buttons.ino` as needed. A second module for chain tests can be another RP2040-Zero, or the [Pico 2 simulator](../Firmware/Pico/README.md).

### Both modules

| Part | Qty | Notes |
|---|---|---|
| Waveshare RP2040-Zero | 1 | The version without pre-soldered headers |
| 1×40 male pin header, 2.54 mm | 1 strip | Two 9-pin pieces for the long edges. The 5-pin bottom edge isn't used. |
| Breadboard, 400 or 830 points | 1 | An 830-point board fits the Zero and a Pico 2 side by side |
| Jumper wires, male–male | ~20 | Or solid 22–24 AWG wire |
| Resistors 4.7 kΩ | 2 | SDA and SCL pull-ups, to the **brain's** 3V3. One set per brain port, not per module. |
| Resistor 10 kΩ | 1 | INT pull-up, also to the brain's 3V3 |
| USB-C cable | 1 | The Zero runs from its own USB. Only GND is shared with the brain. |

### Knob + Slider

| Part | Qty | Notes |
|---|---|---|
| EC11 rotary encoder with push switch | 2 | Bare encoder or a KY-040-style board. A board's `+` pin can go to 3V3 or stay unconnected: the firmware uses the internal pull-ups. |
| 10 kΩ linear (B10K) potentiometer | 2 | A rotary pot is fine for the breadboard. The slide-pot modules from stage 2 work here too. |
| Knobs | 2 | Optional |

### Button Matrix

| Part | Qty | Notes |
|---|---|---|
| Tact switch, 6×6 or 12×12 mm, 4 legs | 4–16 | 4 make a 2×2 corner of the matrix, which is enough to prove the scan. 16 make the full 4×4. |
| 1N4148 diode (through-hole) | 4–16 | One per switch, stripe toward the row |

### LED strip (optional, either module)

| Part | Qty | Notes |
|---|---|---|
| WS2812B strip, 5 V, 60 LEDs/m | 8–16 LEDs | Cut to length. Set `USE_LED_STRIP` to `1`. |
| Resistor 330 Ω | 1 | In series with the data line, at the strip end |
| Capacitor 470–1000 µF, ≥ 6.3 V | 1 | Across the strip's 5V and GND, at the strip |

On the breadboard the strip's data comes straight from the 3.3 V pin. Most strips accept that on a short wire. If the first LED flickers or shows wrong colours, add a 74AHCT125 (DIP-14) as in the finished module. A 74HC125 doesn't work: it needs 3.5 V at its input when powered from 5 V.

## 2. Perfboard prototype

Each module is an RP2040-Zero on a 4 × 6 cm perfboard, in a printed case with the magnetic connector and four magnets in each side wall. The case models are in [`Hardware/cad`](cad/README.md) (`module_case.py`), and the hole-by-hole wiring is in [`Hardware/wiring`](wiring/): [Knob + Slider](wiring/knob-slider-perfboard.svg), [Button Matrix](wiring/button-matrix-perfboard.svg). The brain needs its own perfboard case too, so there's a connector on both sides of the joint: [brain wiring](wiring/brain-perfboard.svg).

### Every module

| Part | Qty | Notes |
|---|---|---|
| Waveshare RP2040-Zero | 1 | One per module. The breadboard Zero can move over to the first one. |
| Perfboard, 4 × 6 cm, 2.54 mm (14 × 20 holes) | 1 | Double-sided, plated holes. Measure the corner-hole positions before printing (`PB_HOLE_INSET`). |
| 1×40 male pin header, 2.54 mm | 1 strip | Two 9-pin pieces: the Zero plugs straight into the perfboard |
| 7-pin 2.54 mm magnetic pogo connector pair, straight | 1 pair | Male (spring pins) glued into the **right** wall, female (flat pads) into the **left**, pin 1 at the front. The cases fit a housing 28 × 4.3 mm, 3.8 mm deep (`CONN_L`, `CONN_H`, `CONN_DEPTH`); measure yours if it comes from another seller. |
| Neodymium magnets, N52, 6 × 2 mm discs | 8 | 4 per side wall, pressed or glued in. Right wall north pole out, left wall south pole out, on every case. |
| 1N5817 Schottky diode | 1 | D1: the chain's 5V into the Zero, so the Zero's own USB can't feed the chain |
| Resistor 330 Ω | 1 | LED data, only with an LED strip |
| Bare tinned copper wire, ~0.6 mm | ~1 m | The bus rows and solder bridges on the bottom |
| Stranded wire, 26–28 AWG, several colours | a few m | Connector leads (~8 cm) and the wires to the controls (~15 cm, so the case opens like a clamshell) |
| M2 × 4 pan-head screws | 4 | Perfboard onto its posts |
| M3 × 10 countersunk screws (ISO 10642) | 4 | Base plate |
| Rubber feet, up to Ø10 mm | 4 | |

### Knob + Slider (printed case 90 × 130 × 35 mm)

| Part | Qty | Notes |
|---|---|---|
| EC11 encoder with push switch, 15–20 mm shaft | 2 | Bare encoder. The printed knob is a push fit on a 6 mm knurled shaft (the coupon's KNOB row picks the bore); set `KNOB_SHAFT` to `"D"` for a D-shaft. |
| 10K slide-pot module, 60 mm travel | 2 | The "Slide Pot" Arduino module: a real fader on its own board, with four mounting holes, a 4-pin header and a cap. The faders are bought, not printed. Measure the board, its hole pitch and the header position before printing (`SP_*` in `module_case.py`). |
| M2.5 × 6 pan-head screws | 8 | Slide-pot boards onto their standoffs |
| WS2812B strip, 144 LEDs/m, 10 mm wide | 2 × 8 LEDs | Optional. Sits in a recess beside each fader and glows through the top. |

### Button Matrix (printed case 90 × 90 × 30 mm)

| Part | Qty | Notes |
|---|---|---|
| MX-style switches, 3- or 5-pin | 16 | Clip into the printed 1.5 mm plate. Print the test coupon first to pick the cut-out size. On a 5-pin switch, snip off the two plastic pegs. |
| 1u MX keycaps | 16 | Printed: `buttons_keycaps_x16.3mf` in [`cad/exports/buttons`](cad/README.md). The coupon's KEY row picks the stem fit. Any bought MX set fits too. |
| 1N4148 diode, through-hole | 16 | One per switch, band toward the row wire |
| WS2812B strip | up to 8 LEDs | Optional |

## 3. Finished module

The module PCBs aren't designed yet, so footprints and some quantities may still change. Items marked *to decide* depend on the enclosure design.

### Every module

| Part | Qty | Notes |
|---|---|---|
| Waveshare RP2040-Zero | 1 | Soldered flat by its castellated edge onto the carrier PCB. It also makes the 3.3 V. |
| Carrier PCB | 1 | Holds the Zero, the controls and the LED driver |
| Face PCBs | 2 | Small boards for the connector on each side face |
| 7-pin pogo connector, 2.54 mm pitch, P75 pins | 1 | **Right** face. Make the GND pin longer, so ground connects first. Loose P75 pins in the face PCB also work. |
| 7-pin flat gold target pads | 1 | **Left** face. A ready-made 2.54 mm target connector, or ENIG pads on the face PCB. |
| *or instead of the two above:* 7-pin 2.54 mm magnetic pogo connector pair | 1 pair | A ready-made male (spring pins) + female (flat pads) pair with a magnet at each end. Male on the right face, female on the left. The easiest choice for printed prototype cases. Typical rating: 1 A per pin, 30 mΩ. Its own magnets only pull ~45 gf, so the 6×2 mm magnets below are still needed to hold the modules together. All pins are the same length, so GND doesn't connect first. |
| Cables, face PCB → carrier, 7-way | 2 | JST-SH 1.0 mm 7-pin, or 28 AWG ribbon. ADDR is separate per face; the other six lines join on the carrier. |
| Neodymium magnets, N52, 6×2 mm discs | 8 | 4 per face, set into the enclosure walls. Or 10×3 mm for a stronger hold. The magnets must out-pull 7 pogo springs (main README, *Magnets*). Right face north pole out, left face south pole out, as on the printed cases: a right face attracts a left face, and two right faces repel. |
| 74AHCT1G125, SOT-23-5 | 1 | LED data level shifter, powered from 5 V |
| Resistor 330 Ω, 0805 | 1 | LED data, between the buffer and the first LED |
| Capacitor 100 nF, 0805 | 2+ | One at the buffer. Add one per LED if the LEDs sit on the PCB instead of a strip. |
| Capacitor 100–220 µF, ≥ 6.3 V | 1 | LED 5 V supply. Keep it modest: every module's capacitance is an inrush spike on the chain when it snaps on. |
| WS2812B edge glow, 5 V, 60 LEDs/m strip | *to decide* | Along the bottom edge and around the front corners, behind the diffuser. The Button Matrix firmware defaults to 8 LEDs. |
| Frosted acrylic diffuser strip | 1 | Along the bottom edge |
| CNC aluminium enclosure | 1 | Size per module, below |
| Screws and standoffs (M2 / M2.5 / M3) | *to decide* | PCB mounting and enclosure |
| Rubber feet | 4 | |

### Knob + Slider (enclosure ~90 × 130 × 35 mm)

| Part | Qty | Notes |
|---|---|---|
| EC11 encoder with push switch, 20 mm shaft | 2 | 20 detents / 20 pulses (`ENC_STEPS_PER_DETENT` 4). D-shaft or knurled, to match the knobs. |
| Knobs for 6 mm shafts | 2 | |
| Slide potentiometer, 60 mm travel, B10K linear | 2 | About 75 mm body, e.g. Bourns PTA6043-2015DPB103. A 75 mm-*travel* fader is ~88 mm long and would make the case much deeper. |
| Fader caps | 2 | To fit the pot's lever |
| WS2812B for the fader bars | 16 | 8 beside each fader. Cut from a 144 LEDs/m strip (8 LEDs ≈ 55 mm), or WS2812B-2020 on the PCB. |

### Button Matrix (enclosure ~90 × 90 × 25 mm)

| Part | Qty | Notes |
|---|---|---|
| Kailh MX hot-swap sockets (CPG151101S11) | 16 | Soldered to the PCB. Switches then plug in without soldering. |
| MX-style switches | 16 | Any Cherry MX-compatible switch, e.g. Gateron Yellow or Red. 3-pin switches need the plate; 5-pin also work without one. |
| 1u MX keycaps | 16 | 19.05 mm spacing |
| Switch plate, 4×4 MX, 1.5 mm | 1 | Aluminium or FR4, 14 × 14 mm cut-outs. Hot-swap sockets alone don't hold switches firmly. |
| 1N4148W diode, SOD-123 | 16 | One per switch. Through-hole 1N4148 for a hand-wired matrix. |

## Still to check before buying for the PCB

- The RP2040-Zero regulator's dropout against the 4.75 V worst case (main README, *Regulator*).
- How many edge-glow LEDs each enclosure takes, against the global LED current budget (main README, *Power budget*).
- The magnet pocket positions in the aluminium walls. The printed cases put them 30 mm either side of the connector, 9 and 21 mm above the desk, with the connector 45 mm from the back edge.
