# Knob + Slider module firmware

**v0.1.0:** [`Fader.ino`](Fader.ino) plus [`ModuleBus.h`](ModuleBus.h).
- It compiles with no warnings on arduino-pico 6.4.0, for the RP2040-Zero and the Pico 2, in every combination of the settings below.
- It hasn't been run on hardware yet.

It grew out of the Pico 2 simulator ([`Pico/Pico.ino`](../Pico/Pico.ino)):
- The bus side (addressing, the event queue, INT) is the same code, cut down to one module per board.
- It adds working out which face the brain is on, a second encoder, the faders and the LEDs.

`ModuleBus.h` is shared with the [Button Matrix](../Buttons/README.md). The two copies must stay identical (see the [Firmware README](../README.md)).

The brain's side is in [`Brain/Brain.ino`](../Brain/Brain.ino) (`addNextModule`, `pollModuleData`).

## Hardware

The full parts list, for the breadboard, the perfboard and the finished module, is in [`Hardware/module-parts.md`](../../Hardware/module-parts.md). For the perfboard stage, the hole-by-hole wiring is in [`Hardware/wiring/knob-slider-perfboard.svg`](../../Hardware/wiring/knob-slider-perfboard.svg) and the printed case in [`Hardware/cad`](../../Hardware/cad/README.md). The pins are the same as on the breadboard.

- **Board:** Waveshare **RP2040-Zero**, 23.5 × 18 mm.
  - It programs over its own USB-C, with no extra programmer.
  - Its edge pads solder flat onto the module's carrier board.
- **Controls:**
  - 2× EC11 encoders with push switch
  - 2× 60 mm-travel B10K linear slide pots, each on an ADC input
- **LEDs:**
  - A WS2812B strip beside each fader shows the fader's position, plus the edge glow.
  - They need 5 V data, so drive them through a 74AHCT1G125.
  - The board's own RGB LED (GP16) shows the bus status.
- **Connectors:** a 7-pin pogo connector on each face (see the main README). ADDR is separate on each face; everything else passes straight through.

### Pinout

Only the two long edges are used, so the board sits on a breadboard. The short bottom edge (GP9–GP13) doesn't fit one and stays free.

Seen from the top, USB at the top:

```
                     ┌──[ USB-C ]──┐
                 5V ─┤             ├─ GP0   Encoder 1 A
                GND ─┤             ├─ GP1   Encoder 1 B
                3V3 ─┤             ├─ GP2   Encoder 1 switch
      (spare)  GP29 ─┤  RP2040     ├─ GP3   LED strip data
 Enc 2 switch  GP28 ─┤   -Zero     ├─ GP4   SDA
      Fader 2  GP27 ─┤             ├─ GP5   SCL
      Fader 1  GP26 ─┤             ├─ GP6   INT
   Encoder 2 B GP15 ─┤             ├─ GP7   ADDR, left face
   Encoder 2 A GP14 ─┤             ├─ GP8   ADDR, right face
                     └─────────────┘
                     GP9 … GP13 (unused)
```

| Signal | Pin | Notes |
|---|---|---|
| SDA | GP4 | I2C0 |
| SCL | GP5 | I2C0 |
| INT | GP6 | open-drain: only pulled low or released |
| ADDR, pad face (left) | GP7 | either face can be the upstream one |
| ADDR, pin face (right) | GP8 | |
| LED data | GP3 | → 74AHCT1G125 → WS2812B chain |
| Encoder 1 A / B / switch | GP0 / GP1 / GP2 | |
| Encoder 2 A / B / switch | GP14 / GP15 / GP28 | |
| Fader 1 wiper | GP26 (ADC0) | |
| Fader 2 wiper | GP27 (ADC1) | |
| Status LED | GP16 | on-board RGB LED |
| Spare | GP29, GP9–GP13 | |

The bus pins (GP4–GP8) and the LED pin are the same on every module.

Encoder and switch pins use the internal pull-ups, and the common legs go to GND. Each fader's two ends go to 3V3 and GND.

## Building and uploading

1. Arduino IDE, with the same board package as the simulator ("Raspberry Pi Pico/RP2040/RP2350" by Earle F. Philhower, III). The [Pico README](../Pico/README.md#software) shows how to add it.
2. Library: **Adafruit NeoPixel** (Tools → Manage Libraries).
3. Open `Fader.ino`. `ModuleBus.h` opens with it as a second tab.
4. Board: **Waveshare RP2040 Zero**.
5. First upload: hold **BOOT** while plugging in the USB-C, then pick the **UF2 Board** port.
6. Serial Monitor: 115200 baud, line ending **Newline**. Type `help`.
7. Optional: Tools → CPU Speed set lower (e.g. 50 MHz). Six modules share one USB port, and a lower clock cuts each one's current a lot.
8. **Program it off the chain.** Don't have a module on the pogo chain and on USB at the same time, because two 5 V supplies would meet on its 5V pin. (On the breadboard this doesn't apply, because 5V isn't wired to the brain.)

### Settings

At the top of `Fader.ino`:

| Setting | Default | What it does |
|---|---|---|
| `MODULE_LABEL` | `Knob+Slider` | The name the brain shows, up to 15 characters |
| `FADERS_WIRED` | `2` | How many faders are connected. Set it to `0` or `1` on a breadboard with fewer pots: an unconnected ADC pin floats and sends random fader events. |
| `ENC_STEPS_PER_DETENT` | `4` | `2` if your encoder moves two steps per click (30 detents, 15 pulses) |
| `ENC1_REVERSE`, `ENC2_REVERSE` | `0` | `1` if turning right counts as left (or swap the A and B wires) |
| `FADER_REVERSE` | `0` | `1` if the faders read 255 at the bottom |
| `FADER_MIN_RAW`, `FADER_MAX_RAW` | `40`, `4055` | Raw readings (0–4095) that count as the ends, so 0 and 255 are always reachable. Use `s` to see the raw values. |
| `STATUS_LED_ORDER` | `NEO_GRB` | `NEO_RGB` if the start-up test shows green first |
| `STATUS_BRIGHTNESS` | `24` | 0–255. The on-board LED is very bright. |
| `USE_LED_STRIP` | `0` | `1` once a WS2812B strip is on GP3 |
| `STRIP_LEDS_PER_FADER`, `STRIP_EDGE_LEDS`, `STRIP_BRIGHTNESS` | `8`, `0`, `48` | Strip layout: fader 1's bar, fader 2's bar, then the edge glow |

## Breadboard prototype

**Parts:**
- the RP2040-Zero, with headers soldered on its **two long edges only** (two 9-pin strips)
- 1–2 EC11 encoders
- 1–2 10 kΩ linear pots. Any B10K works until the real slide pots arrive.
- optional: a short WS2812B strip and a 330 Ω resistor

Solder the headers the same way as the Pico's: push the strips into the breadboard, set the board on top and solder. Then the board straddles the centre gap.

**To the brain:** the same 5 wires and the same pull-ups as the simulator (see the [Pico README](../Pico/README.md#wiring)), with the Zero's pins:

| Signal | Brain (left port) | RP2040-Zero |
|---|---|---|
| SDA | GPIO 10 | GP4 |
| SCL | GPIO 11 | GP5 |
| INT | GPIO 16 | GP6 |
| ADDR | GPIO 18 | GP7 **or** GP8. The firmware works out which. |
| GND | GND | GND |

The pull-ups (4.7 kΩ on SDA and SCL, 10 kΩ on INT) go to the **brain's** 3V3.

**Encoders** (legs as in the Pico README):

| EC11 leg | Encoder 1 | Encoder 2 |
|---|---|---|
| A (outer leg of the 3) | GP0 | GP14 |
| C (middle leg of the 3) | GND | GND |
| B (other outer leg) | GP1 | GP15 |
| SW (one of the 2 legs on the other side) | GP2 | GP28 |
| SW (the other one) | GND | GND |

**Pots:** the wiper (middle leg) goes to GP26 (fader 1) or GP27 (fader 2), and the outer legs to the Zero's 3V3 and GND. Set `FADERS_WIRED` to the number you've wired.

**LED strip (optional):** strip 5V to the Zero's 5V pin, strip GND to GND, and strip DIN through the 330 Ω resistor to GP3. Most strips take the 3.3 V data on a short wire; the real module uses the 74AHCT1G125 instead. Keep `STRIP_BRIGHTNESS` low, because USB only gives about 500 mA.

**Power:** the Zero gets its own USB-C cable, and only GND is shared with the brain. **Never connect 5V between them.**

## Test plan

1. **Upload and open the Serial Monitor.** You get a banner, the command list and the status.
   - The on-board LED shows red, green, blue once at start-up.
   - If the first colour was green, set `STATUS_LED_ORDER` to `NEO_RGB`.
2. **Controls, without the brain.** Each control prints a line, with `(not on a brain: not sent)` after it:
   - Turn encoder 1 clockwise: `Enc1 turn +1`. If it says `-1`, set `ENC1_REVERSE`.
   - One click should give exactly one step. If it gives two, or only every other click counts, change `ENC_STEPS_PER_DETENT`.
   - Press and release: `Enc1 click`. Turn while pressed: `Enc1 hold+turn +1`, and no click on release.
   - Move a pot end to end: `Fader1 …` ending at exactly `0` and `255`. If an end doesn't reach, check `s` for the raw value and adjust `FADER_MIN_RAW` or `FADER_MAX_RAW`.
   - The same for encoder 2 and fader 2.
3. **Connect to the brain** and reset it. The LED goes from a red blip to yellow blinking, then steady green.
   - The serial log shows `[bus] enable seen on the left (pad) face (GP7)`, `waiting at 0x08` and `took address 0x10`.
   - The brain's log shows the module (`[MOD] Knob+Slider pos=1 addr=0x10`).
4. **Events.** Turn, click and move the faders.
   - Each line is followed by `brain read: …`, and the LED flashes blue.
   - The brain fires the mapping for `L1 Enc1 CW` and so on, or logs `No mapping`.
   - Faders send MIDI CC 20 and 21 on the left port (CC 102 and 103 on the right).
5. **The other face.** Move the ADDR wire from GP7 to GP8.
   - The brain logs the module as lost.
   - Within about 3 s its hot-plug scan finds it again, and the serial log says `right (pin) face (GP8)`.
6. **Chain.** To check the far-side enable, run a wire from the Zero's other ADDR pin to the ADDR input of a second module (the Pico 2 simulator with `SIM_MODULES 1`, or the Button Matrix). Share SDA, SCL, INT and GND too.
   - The second module gets the next address (`0x11`).
   - Pulling the first module's ADDR wire resets both.
7. **Hot-plug.** Unplug the Zero's USB: the brain logs it lost. Plug it back in, and the brain picks it up again.

## Commands

Type these in the module's Serial Monitor. Numbers are 1-based, like the brain's web UI (Enc1 is `controlId` 0).

| Command | Does |
|---|---|
| `t <enc> <steps>` | Pretend turn, e.g. `t 1 3` or `t 2 -2` |
| `h <enc> <steps>` | Pretend turn while pushed (hold+turn) |
| `c <enc>` | Pretend click |
| `f <fader> <0-255>` | Pretend fader position, e.g. `f 1 128` |
| `s` | Status: bus state, which face is upstream, INT, the queue, encoder pin levels and raw fader readings |
| `log` | Turns the per-control and `brain read` lines on and off |
| `help` | The list |

Pretend events only go out while the module has an address, just like real ones.

## Status LED

| LED | Means |
|---|---|
| red, green, blue once | Start-up colour test |
| red blip every 2 s | No enable from upstream: no brain, or the brain is resetting the chain |
| yellow, blinking | Enabled, waiting at `0x08` for an address |
| green | Addressed. It flashes blue each time the brain collects an event. |

## Bus

The main README defines the bus under *I²C addressing* and *Module bus protocol*. `ModuleBus.h` does this:

1. **Reset.** While the upstream ADDR is low: forget the address, stop answering, and hold the downstream ADDR low.
2. **Wait for an address.** When upstream ADDR goes high and there's no address yet, answer at `0x08`.
3. **Take the address.** On `[0xA0, addr]` (only while at `0x08`):
   - switch to `addr` within **2 ms**, because the brain checks then
   - drive the downstream ADDR high
4. **Work out which face is upstream.**
   - Both ADDR pins start as inputs with pull-downs.
   - The pin that goes high first, and stays high for 1 ms, is upstream. The other one becomes the output.
   - At every reset the module forgets this and works it out again. That's what lets the same module sit on either side of the brain.
5. **INT** is open-drain and shared: pull it low while any event is queued, and release it when the queue is empty. Never drive it high.
6. **Registers.** Always send exactly the number of bytes the brain reads:

| Register | Reply |
|---|---|
| `0x00` | 4 bytes: `type`, `controlId`, `delta`, `value`. Takes the oldest queued event, or all zeros if none. |
| `0x01` | 1 byte: `0x01` (Knob+Slider) |
| `0x02` | 15 bytes: the label, e.g. `Knob+Slider`, zero-padded |

## Controls → events

| Control | `controlId` | Event | Notes |
|---|---|---|---|
| Encoder 1 / 2 turn | 0 / 1 | `0x01` turn | `delta` = signed steps, positive = clockwise. Steps that pile up before the brain reads them are merged. |
| Encoder 1 / 2 turn while pushed | 0 / 1 | `0x03` hold+turn | Same `delta` rule |
| Encoder 1 / 2 click | 0 / 1 | `0x02` click | Sent on **release**, and only if the knob wasn't turned while pushed |
| Fader 1 / 2 | 0 / 1 | `0x04` fader | `value` 0–255, sent on change, with 2 steps of hysteresis and some smoothing. 0 and 255 always get through. A newer position replaces any unread one for the same fader. |

The brain turns encoder events into key mappings and fader events into USB-MIDI CC. The CC number is the chain base (20 left, 102 right), plus 4 × position, plus `controlId`.

## Still to define

- The I²C commands for LED colour and brightness. The README promises them, but the brain doesn't send any yet. Until then the strip shows the fader positions and a fixed edge glow.
- The on-board LED's colour order (RGB or GRB) is unconfirmed. The start-up test settles it.
- The RP2040-Zero regulator's dropout, checked against the 4.75 V worst case (main README, *Regulator*), before the first PCB.
