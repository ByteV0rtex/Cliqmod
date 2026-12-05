# Button Matrix module firmware

**v0.1.0:** [`Buttons.ino`](Buttons.ino) plus [`ModuleBus.h`](ModuleBus.h).
- It compiles with no warnings on arduino-pico 6.4.0, for the RP2040-Zero and the Pico 2, with the LED strip on or off.
- It hasn't been run on hardware yet.

It grew out of the Pico 2 simulator ([`Pico/Pico.ino`](../Pico/Pico.ino)):
- The bus side (addressing, the event queue, INT) is the same code, cut down to one module per board.
- It adds working out which face the brain is on, the 4×4 matrix scan and the LEDs.

`ModuleBus.h` is shared with the [Knob + Slider](../Fader/README.md) module. The two copies must stay identical (see the [Firmware README](../README.md)).

The brain's side is in [`Brain/Brain.ino`](../Brain/Brain.ino) (`addNextModule`, `pollModuleData`).

## Hardware

The full parts list, for the breadboard, the perfboard and the finished module, is in [`Hardware/module-parts.md`](../../Hardware/module-parts.md). For the perfboard stage, the hole-by-hole wiring is in [`Hardware/wiring/button-matrix-perfboard.svg`](../../Hardware/wiring/button-matrix-perfboard.svg) and the printed case in [`Hardware/cad`](../../Hardware/cad/README.md). The pins are the same as on the breadboard.

- **Board:** Waveshare **RP2040-Zero**, 23.5 × 18 mm.
  - It programs over its own USB-C, with no extra programmer.
  - Its edge pads solder flat onto the module's carrier board.
- **Keys:** 4×4 hot-swap MX sockets in a matrix with one diode per switch. The diodes give full N-key rollover.
- **LEDs:**
  - WS2812B edge glow. They need 5 V data, so drive them through a 74AHCT1G125.
  - The board's own RGB LED (GP16) shows the bus status.
- **Connectors:** a 7-pin pogo connector on each face (see the main README). ADDR is separate on each face; everything else passes straight through.

### Pinout

Only the two long edges are used, so the board sits on a breadboard. The short bottom edge (GP9–GP13) doesn't fit one and stays free.

Seen from the top, USB at the top:

```
                     ┌──[ USB-C ]──┐
                 5V ─┤             ├─ GP0   Row 1
                GND ─┤             ├─ GP1   Row 2
                3V3 ─┤             ├─ GP2   Row 3
      (spare)  GP29 ─┤  RP2040     ├─ GP3   LED strip data
        Row 4  GP28 ─┤   -Zero     ├─ GP4   SDA
     Column 4  GP27 ─┤             ├─ GP5   SCL
     Column 3  GP26 ─┤             ├─ GP6   INT
     Column 2  GP15 ─┤             ├─ GP7   ADDR, left face
     Column 1  GP14 ─┤             ├─ GP8   ADDR, right face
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
| Rows 1–4 | GP0, GP1, GP2, GP28 | driven low one at a time |
| Columns 1–4 | GP14, GP15, GP26, GP27 | inputs with pull-ups |
| Status LED | GP16 | on-board RGB LED |
| Spare | GP29, GP9–GP13 | |

The bus pins (GP4–GP8) and the LED pin are the same on every module.

Each switch goes between its column and its row through a diode, with the diode's stripe (cathode) toward the row. The firmware drives one row low, reads which columns went low, and moves on to the next row. The whole matrix is scanned once per millisecond.

## Building and uploading

1. Arduino IDE, with the same board package as the simulator ("Raspberry Pi Pico/RP2040/RP2350" by Earle F. Philhower, III). The [Pico README](../Pico/README.md#software) shows how to add it.
2. Library: **Adafruit NeoPixel** (Tools → Manage Libraries).
3. Open `Buttons.ino`. `ModuleBus.h` opens with it as a second tab.
4. Board: **Waveshare RP2040 Zero**.
5. First upload: hold **BOOT** while plugging in the USB-C, then pick the **UF2 Board** port.
6. Serial Monitor: 115200 baud, line ending **Newline**. Type `help`.
7. Optional: Tools → CPU Speed set lower (e.g. 50 MHz). Six modules share one USB port, and a lower clock cuts each one's current a lot.
8. **Program it off the chain.** Don't have a module on the pogo chain and on USB at the same time, because two 5 V supplies would meet on its 5V pin. (On the breadboard this doesn't apply, because 5V isn't wired to the brain.)

### Settings

At the top of `Buttons.ino`:

| Setting | Default | What it does |
|---|---|---|
| `MODULE_LABEL` | `Buttons` | The name the brain shows, up to 15 characters |
| `STATUS_LED_ORDER` | `NEO_GRB` | `NEO_RGB` if the start-up test shows green first |
| `STATUS_BRIGHTNESS` | `24` | 0–255. The on-board LED is very bright. |
| `USE_LED_STRIP` | `0` | `1` once a WS2812B strip is on GP3 |
| `STRIP_EDGE_LEDS`, `STRIP_BRIGHTNESS` | `8`, `48` | Edge-glow strip length and brightness |
| `DEBOUNCE_MS` (under *Timing*) | `10` | How long a key must hold a new state to count |

## Breadboard prototype

**Parts:**
- the RP2040-Zero, with headers soldered on its **two long edges only** (two 9-pin strips)
- 4 tact switches and 4 1N4148 diodes: a 2×2 corner of the matrix is enough to prove the scanning. A full 4×4 needs 16 of each.
- optional: a short WS2812B strip and a 330 Ω resistor

**To the brain:** the same 5 wires and the same pull-ups as the simulator (see the [Pico README](../Pico/README.md#wiring)), with the Zero's pins:

| Signal | Brain (left port) | RP2040-Zero |
|---|---|---|
| SDA | GPIO 10 | GP4 |
| SCL | GPIO 11 | GP5 |
| INT | GPIO 16 | GP6 |
| ADDR | GPIO 18 | GP7 **or** GP8. The firmware works out which. |
| GND | GND | GND |

The pull-ups (4.7 kΩ on SDA and SCL, 10 kΩ on INT) go to the **brain's** 3V3.

**The 2×2 corner** (Key1, Key2, Key5, Key6). For each key, wire the column pin to one side of the switch, the other side of the switch to the diode's plain end, and the diode's **striped end** to the row pin:

| Key | Column | Row |
|---|---|---|
| Key1 | col 1, GP14 | row 1, GP0 |
| Key2 | col 2, GP15 | row 1, GP0 |
| Key5 | col 1, GP14 | row 2, GP1 |
| Key6 | col 2, GP15 | row 2, GP1 |

On a breadboard, a column or row is just one breadboard row that several parts plug into.

Without diodes, single presses still work. Holding three keys that make a corner of a rectangle would also make the fourth one look pressed ("ghosting").

**LED strip (optional):** strip 5V to the Zero's 5V pin, strip GND to GND, and strip DIN through the 330 Ω resistor to GP3. Most strips take the 3.3 V data on a short wire; the real module uses the 74AHCT1G125 instead.

**Power:** the Zero gets its own USB-C cable, and only GND is shared with the brain. **Never connect 5V between them.**

## Test plan

1. **Upload and open the Serial Monitor.** You get a banner, the command list and the status.
   - The on-board LED shows red, green, blue once at start-up.
   - If the first colour was green, set `STATUS_LED_ORDER` to `NEO_RGB`.
2. **Keys, without the brain.** Press each key once.
   - Each press prints one line, e.g. `Key6 (row 2, col 2) press  (not on a brain: not sent)`.
   - Releasing prints nothing, and holding a key doesn't repeat.
   - `s` draws the matrix with `#` for keys held down. Hold two or three keys at once and check that only those show.
   - If a key shows up under the wrong number, a row or column wire is swapped. If it never shows, check the diode's direction.
3. **Connect to the brain** and reset it. The LED goes from a red blip to yellow blinking, then steady green.
   - The serial log shows `[bus] enable seen on the left (pad) face (GP7)`, `waiting at 0x08` and `took address 0x10`.
   - The brain's log shows the module (`[MOD] Buttons pos=1 addr=0x10`).
4. **Events.** Press keys.
   - Each line is followed by `brain read: button ctrl=…`, and the LED flashes blue.
   - The brain fires the mapping for `L1 Key1` and so on, or logs `No mapping`.
   - Press several keys at once: every press arrives, none lost.
5. **The other face.** Move the ADDR wire from GP7 to GP8.
   - The brain logs the module as lost.
   - Within about 3 s its hot-plug scan finds it again, and the serial log says `right (pin) face (GP8)`.
6. **Chain** and **hot-plug:** as in the [Knob + Slider test plan](../Fader/README.md#test-plan), steps 6 and 7.

## Commands

Type these in the module's Serial Monitor.

| Command | Does |
|---|---|
| `k <key>` | Pretend key press, key 1–16 (`b` works too) |
| `s` | Status: bus state, which face is upstream, INT, the queue, and the matrix with `#` for keys held down |
| `log` | Turns the per-key and `brain read` lines on and off |
| `help` | The list |

Pretend presses only go out while the module has an address, just like real ones.

## Status LED

| LED | Means |
|---|---|
| red, green, blue once | Start-up colour test |
| red blip every 2 s | No enable from upstream: no brain, or the brain is resetting the chain |
| yellow, blinking | Enabled, waiting at `0x08` for an address |
| green | Addressed. It flashes blue each time the brain collects an event. |

## Bus

The same as the Knob + Slider module; see [its Bus section](../Fader/README.md#bus). The only differences are the replies to `0x01` and `0x02`:

| Register | Reply |
|---|---|
| `0x00` | 4 bytes: `type`, `controlId`, `delta`, `value`. Takes the oldest queued event, or all zeros if none. |
| `0x01` | 1 byte: `0x02` (Button Matrix) |
| `0x02` | 15 bytes: the label, e.g. `Buttons`, zero-padded |

## Keys → events

| Key | `controlId` | Event | Notes |
|---|---|---|---|
| Row r, column c (0–3) | `r * 4 + c`, i.e. 0–15 | `0x05` button | Sent on **press** only. The brain fires the key's mapping once per event, so a release event would fire it twice. `value` = 1. |

- Each key is debounced on its own (10 ms).
- Every press is queued, so nothing is lost when several keys go down at once. The queue holds 31 events.
- The brain's web UI lists the keys as `L1 Key1` … `Key16`, which is `controlId` + 1.

## Still to define

- The I²C commands for LED colour and brightness. The README promises them, but the brain doesn't send any yet. Until then the strip shows a fixed edge glow that flashes on each press.
- The on-board LED's colour order (RGB or GRB) is unconfirmed. The start-up test settles it.
- The RP2040-Zero regulator's dropout, checked against the 4.75 V worst case (main README, *Regulator*), before the first PCB.
