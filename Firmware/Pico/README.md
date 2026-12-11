# Pico 2 module simulator

A Raspberry Pi Pico 2 pretending to be Cliqmod modules, so the brain can be tested before any real module PCB exists.

To the brain, it looks exactly like real modules on its module bus:

- It waits at the default address `0x08`.
- It takes the address the brain hands out and passes the enable on down the chain.
- It reports its type and label.
- It queues knob, fader and button events, and holds INT low until the brain has read them.

That exercises the whole brain side:

- enumeration
- events and key mappings
- fader MIDI
- hot-plug, and re-enumeration when a module disappears

One Pico can be **two modules in a chain**, using its two I²C controllers:

| | Type | Label | Controls |
|---|---|---|---|
| **M1** | Knob+Slider (`0x01`) | `Pico K+S` | encoder 0 (a real EC11 or serial commands), encoder 1 and faders 0–1 (serial commands, or pots) |
| **M2** | Button Matrix (`0x02`) | `Pico Keys` | buttons 0–3 (tact switches or serial commands) |

M2 only wakes up once M1 has its address, just like a second module snapped onto the first one's far side. Set `SIM_MODULES` to `1` at the top of the sketch to use M1 alone.

## Parts

- **Raspberry Pi Pico 2** with its two 20-pin headers soldered on. Snap a 1x40 strip in half, push both halves into a breadboard, set the Pico on top, then solder. The breadboard keeps the pins straight.
- **A breadboard that fits the Pico.** It needs at least 20 rows on each side of the centre gap: a half-size (400-point) or full-size (830-point) board. A mini 170-point board is too short.
- **Resistors from your pack:** 2× 4.7 kΩ and 1× 10 kΩ.
- **Wire:**
  - 5 wires to the brain, 15–20 cm each, cut from the 24 AWG roll
  - 2 short jumpers, for the second module
- **Optional:**
  - one of your EC11 encoders
  - 2–4 tact switches
  - 1–2 10 kΩ potentiometers for the faders (B10K, linear)

## Wiring

![Wiring diagram](wiring.svg)

Hole by hole on the big breadboard, with the ESP32 beside it on female–male jumpers: [breadboard.svg](breadboard.svg).

`[n]` is the physical pin number on the Pico 2; pin 1 is next to the USB socket, at the corner with the square pad.

**To the brain (left module port):**

| Signal | Brain (ESP32-S3 DevKit) | Pico 2 |
|---|---|---|
| SDA | GPIO 10 | GP4 [6] |
| SCL | GPIO 11 | GP5 [7] |
| INT | GPIO 16 | GP6 [9] |
| ADDR | GPIO 18 | GP7 [10] |
| GND | GND | GND [38] |

To use the brain's right port instead, use GPIO 12 (SDA), 13 (SCL), 17 (INT) and 21 (ADDR). The modules then get `0x20` and `0x21` instead of `0x10` and `0x11`.

**Pull-ups**, all to a **3V3 pin of the brain**, never the Pico's:

| From | To | Resistor |
|---|---|---|
| SDA | brain 3V3 | 4.7 kΩ |
| SCL | brain 3V3 | 4.7 kΩ |
| INT | brain 3V3 | 10 kΩ |

A tidy way to do it: run a wire from the brain's 3V3 to the breadboard's red (+) rail and the brain's GND to the blue (−) rail. Put the resistors between the + rail and the SDA, SCL and INT rows. Plug the Pico's GND [38] into the − rail as well.

**Second virtual module (`SIM_MODULES 2`, the default):** add two short jumpers on the breadboard:

- GP2 [4] ↔ GP4 [6]
- GP3 [5] ↔ GP5 [7]

**Encoder (M1, encoder 0):**

| EC11 leg | Pico 2 |
|---|---|
| A (outer leg of the 3) | GP10 [14] |
| C (middle leg of the 3) | GND [13] |
| B (other outer leg) | GP11 [15] |
| SW (one of the 2 legs on the other side) | GP12 [16] |
| SW (the other one) | GND |

The three signal legs fit a breadboard. The two wide mounting tabs don't, so bend them flat or snap them off.

**Buttons (M2):** each tact switch goes between a Pico pin and GND:

| Button | Pico 2 |
|---|---|
| 0 | GP13 [17] |
| 1 | GP14 [19] |
| 2 | GP15 [20] |
| 3 | GP16 [21] |

Use two legs on the same side of the switch, or legs diagonally opposite each other.

**Fader pots (optional):**

- Wipers (middle legs) to GP26 [31] and GP27 [32].
- Outer legs to 3V3(OUT) [36] and AGND [33].
- Set `USE_FADER_POTS` to `1`.

While it's `0`, the fader inputs are ignored, because an unconnected ADC pin would send random fader events.

**ADDR_OUT, GP8 [11] (optional):** goes high once the last virtual module has its address. Wire it to the ADDR of a real module if you ever chain one after the Pico.

**Power:**

- Give the Pico its own USB cable to the Mac, and the brain its own.
- Connect the two boards' GND only. **Never connect 5V, VBUS or VSYS between them.**
- Both boards run at 3.3 V, so no level shifter is needed.

## Software

1. **Add the Pico boards to the Arduino IDE:** Arduino IDE → Settings → *Additional boards manager URLs*. Keep the ESP32 line and add this one under it:
   `https://github.com/earlephilhower/arduino-pico/releases/download/global/package_rp2040_index.json`
2. **Install the core:** Boards Manager → search **pico** → install **Raspberry Pi Pico/RP2040/RP2350 by Earle F. Philhower, III**.
3. **Open and select:** open `Pico.ino`, then Tools → Board → *Raspberry Pi RP2040/RP2350 Boards* → **Raspberry Pi Pico 2**.
4. **First upload only:**
   - Hold the **BOOTSEL** button while you plug the Pico in, then let go. It shows up as a USB drive called `RP2350`.
   - Pick the port named **UF2 Board** and press Upload.
   - After that it appears as a normal serial port and uploads like any board.
5. **Open the Serial Monitor:** 115200 baud, line ending **Newline**. Type `help`.

The sketch compiles with no warnings on arduino-pico 6.4.0 for the Pico 2, in every combination of the settings below. It has run on hardware with arduino-pico 6.5.0 and brain firmware 0.5.0: the brain addresses both virtual modules, collects encoder, click, fader and button events, and re-addresses the chain after `unplug` / `plug`.

The `s` status line also shows the INT pin's real level and how many reads the brain has made of each module. With nothing waiting, INT should read high (the brain's pull-up). If it reads low, its wire or pull-up isn't in the right row.

Settings at the top of the sketch:

| Setting | Default | What it does |
|---|---|---|
| `SIM_MODULES` | `2` | `1` = M1 only (no jumpers needed), `2` = M1 + M2 |
| `USE_FADER_POTS` | `0` | `1` once pots are on GP26/GP27 |
| `ENC_STEPS_PER_DETENT` | `4` | `2` if your encoder sends two steps per click |
| `ENC_REVERSE` | `0` | `1` if turning right counts as left (or swap the A and B wires) |

## Commands

Type these in the Pico's Serial Monitor:

| Command | Does |
|---|---|
| `t <enc> <steps>` | M1 encoder turn, e.g. `t 0 3`, `t 1 -2` |
| `h <enc> <steps>` | M1 encoder turn while pushed in (hold+turn) |
| `c <enc>` | M1 encoder click |
| `f <fader> <0-255>` | M1 fader position, e.g. `f 0 128` |
| `b <button>` | M2 button press, 0–3 |
| `unplug <n>` | pull module n off the chain, and every module after it |
| `plug <n>` | put module n back |
| `demo` | start or stop a stream of test events on M1 |
| `s` | status: states, addresses, INT, queued events |

The Pico logs what happens:

- `[M1] waiting at 0x08`
- `[M1] took address 0x10`
- `[M1] brain read: turn ctrl=0 delta=+1 value=0`

**The onboard LED** shows M1's state:

| LED | Meaning |
|---|---|
| off | unplugged (`unplug 1`) |
| short blip every 2 s | plugged in, but ADDR is low: the brain isn't running, or the ADDR wire is missing |
| fast blink | waiting at `0x08` for an address |
| on | addressed. It flickers off each time the brain collects an event. |

## Test plan

Run the brain and the Pico at the same time, each with its own Serial Monitor at 115200. Use two IDE windows, or the IDE for one and any serial terminal for the other. Every step lists what each side should print.

### 1. Enumeration

Reset the brain (EN/RST button).

| Side | Expected |
|---|---|
| Pico | `[M1] disabled` → `[M1] waiting at 0x08` → `[M1] took address 0x10` → `[M2] waiting at 0x08` → `[M2] took address 0x11` |
| Brain | `[MOD] Pico K+S pos=0 addr=0x10` and `[MOD] Pico Keys pos=1 addr=0x11` |
| Brain screen | Menu → Modules shows `Port L1 0x10 / Pico K+S` and `Port L2 0x11 / Pico Keys` |

Then type `s` on the Pico: both modules are addressed and INT is released.

### 2. Events

Each Pico command makes the Pico print `[M1] brain read: …` (or `[M2]`). Until there's a mapping, the brain prints `[MACRO] No mapping for src=… ctrl=… evt=…`:

| Pico command | Brain `src` | `ctrl` | `evt` |
|---|---|---|---|
| `t 0 1` | `0x10` | 0 | `0x11` (turn right) |
| `t 0 -1` | `0x10` | 0 | `0x12` (turn left) |
| `h 0 1` | `0x10` | 0 | `0x13` (hold + right) |
| `c 0` | `0x10` | 0 | `0x02` (click) |
| `t 1 1` | `0x10` | 1 | `0x11` |
| `b 0` | `0x11` | 0 | `0x05` (button) |

Do the same with the real encoder and buttons.

- If a click comes out as two steps, or one step needs two clicks, change `ENC_STEPS_PER_DETENT`.
- If the direction is backwards, swap A and B.

### 3. A key mapping

1. Open the brain's web page: `http://cliqmod.local`, or `192.168.4.1` on its setup network.
2. Map **L1 Enc1 CW** to a key, e.g. volume up.
3. Type `t 0 1` on the Pico. The brain prints `[MACRO] Fired: …` and the Mac reacts.
4. Map **L2 Key1** and type `b 0`.

### 4. Faders → MIDI

Type `f 0 0`, `f 0 128` and `f 0 255`. The brain sends MIDI CC 20 on channel 1 with values 0, 64 and 127. Fader 1 is CC 21.

- Faders don't print a `[MACRO]` line, because they never fire key mappings.
- To watch the MIDI, use a MIDI monitor app on the Mac. The free *MIDI Monitor* by Snoize works.

### 5. Bursts and INT

Type `t 0 5`, then spin the real encoder fast.

- Turns that pile up while the brain is busy get merged, so nothing is lost and the queue doesn't overflow.
- Afterwards, `s` shows `queued 0` and INT `released`.
- Type `demo` for a steady stream of mixed events, and `demo` again to stop it.

### 6. Hot-plug: remove

Type `unplug 2`.

| Side | Expected, within half a second |
|---|---|
| Brain | `[PING] L2 lost`, then it re-enumerates the side: `[MOD] Pico K+S pos=0 addr=0x10` |
| Pico | `[M1] disabled` → `[M1] waiting at 0x08` → `[M1] took address 0x10`, because the brain resets the whole chain |

### 7. Hot-plug: add

Type `plug 2`. Within 3 s, the brain prints `[MOD] Pico Keys pos=1 addr=0x11`.

### 8. Whole side

1. Type `unplug 1`. The brain loses both modules, and the left slots on its home screen go empty.
2. Type `plug 1`. M1 comes back within 3 s.
3. Type `plug 2`. M2 comes back within another 3 s.

### 9. Brain reboot

Press the brain's reset button. The Pico drops to `disabled` while the brain is off, then both modules are addressed again: step 1 repeats on its own.

### 10. Bus recovery (optional)

While both are running, touch a wire from **SDA to GND** for about a second, then remove it.

- The brain prints `[PING] … lost`, possibly `[I2C] L bus stuck (SDA low) - recovering`, and then re-enumerates.
- This is safe: I²C lines are only ever pulled low, and the pull-up limits the current to under 1 mA.

## Troubleshooting

| Symptom | Likely cause |
|---|---|
| LED blips every 2 s, `s` says `ADDR_IN LOW` | The ADDR wire is missing or on the wrong pin, or the brain isn't running. |
| LED fast-blinks forever (`waiting at 0x08`) | The brain never addressed it. Check: SDA and SCL swapped, pull-ups missing, no shared GND, or the wires are on the other brain port. |
| Brain prints `did not take address` | The Pico must move to its new address within 2 ms. Nothing in the sketch blocks that long, so check the SDA/SCL wiring and the pull-ups first. |
| Only M1 shows up | The two jumpers GP2↔GP4 and GP3↔GP5 are missing, or `SIM_MODULES` is 1. |
| Pico logs `queue full` | The brain isn't reacting to INT. Check the INT wire and its 10 kΩ pull-up. |
| Pico says `not on the brain yet - event dropped` | Events are only sent while the module has its address. Fix the enumeration first. |
| `ADDR_IN high` with nothing connected | A known quirk of early RP2350 chips (erratum E9): an unconnected input with a pull-down can read high. Connect the ADDR wire. |
