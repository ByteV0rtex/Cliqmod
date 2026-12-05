# Button Matrix module firmware

**Not written yet.** It will grow out of the Pico 2 simulator, [`Pico/Pico.ino`](../Pico/Pico.ino):
- It uses the same chip family and the same Arduino core.
- It already does the whole bus side: addressing, the event queue, INT.
- Its second virtual module is a stand-in Button Matrix.

The brain's side is in [`Brain/Brain.ino`](../Brain/Brain.ino) (`addNextModule`, `pollModuleData`).

## Hardware

- **Board:** Waveshare **RP2040-Zero**, 23.5 × 18 mm.
  - It programs over its own USB-C, with no extra programmer.
  - Its edge pads solder flat onto the module's carrier board.
- **Keys:** 4×4 hot-swap MX sockets in a matrix with one diode per switch. The diodes give full N-key rollover.
- **LEDs:**
  - WS2812B edge glow. They need 5 V data, so drive them through a 74AHCT1G125.
  - The board's own RGB LED (GP16) can show status.
- **Connectors:** a 7-pin pogo connector on each face (see the main README). ADDR is separate on each face; everything else passes straight through.

### Pinout (provisional)

Only edge pins are used. The GP numbers are the same on a Pico or Pico 2, so the same wiring works on your Pico 2 for testing.

| Signal | Pin | Notes |
|---|---|---|
| SDA | GP4 | I2C0, same as the simulator |
| SCL | GP5 | I2C0, same as the simulator |
| INT | GP6 | open-drain: only pulled low or released |
| ADDR, pad face (left) | GP7 | either face can be the upstream one |
| ADDR, pin face (right) | GP8 | |
| LED data | GP9 | → 74AHCT1G125 → WS2812B chain |
| Rows 1–4 | GP10, GP11, GP12, GP13 | driven low one at a time |
| Columns 1–4 | GP14, GP15, GP26, GP27 | inputs with pull-ups |
| Status LED | GP16 | on-board RGB LED |
| Spare | GP0–GP3, GP28, GP29 | |

Each switch goes between its column and its row through a diode, with the diode's stripe (cathode) toward the row. The firmware drives one row low, reads which columns went low, and moves on to the next row.

## Prototype first

1. **Now:** the Pico 2 simulator's second module stands in for this one, with up to 4 tact switches.
2. **Breadboard module:** an RP2040-Zero with headers on a breadboard.
   - Wire it to the brain exactly like the simulator: same 5 wires, same pull-ups on the brain side.
   - Build a small matrix from tact switches and 1N4148 diodes. A 2×2 corner of the matrix is enough to prove the scanning.
   - Power it from its own USB-C, with GND shared with the brain. Don't connect 5 V between them.
3. **Firmware:** start from `Pico.ino`.
   - Keep one virtual module, set to the Button Matrix type, and keep the serial commands for debugging.
   - Swap the direct buttons for the matrix scan, then add the two-face ADDR handling and the LEDs.
4. **PCB:** only once the breadboard module works on the brain.

## Building and uploading

1. Arduino IDE, with the same board package as the simulator ("Raspberry Pi Pico/RP2040/RP2350" by Earle F. Philhower, III).
2. Board: **Waveshare RP2040 Zero**.
3. First upload: hold **BOOT** while plugging in the USB-C, then pick the **UF2 Board** port.
4. Optional: Tools → CPU Speed set lower (e.g. 50 MHz). Six modules share one USB port, and a lower clock cuts each one's current a lot.
5. **Program it off the chain.** Don't have a module on the pogo chain and on USB at the same time, because two 5 V supplies would meet on its 5V pin.

## Bus

The main README defines the bus under *I²C addressing* and *Module bus protocol*:

1. **Reset.** While the upstream ADDR is low: forget the address, stop answering, and hold the downstream ADDR low.
2. **Wait for an address.** When upstream ADDR goes high and there's no address yet, answer at `0x08`.
3. **Take the address.** On `[0xA0, addr]` (only while at `0x08`):
   - switch to `addr` within **2 ms**, because the brain checks then
   - drive the downstream ADDR high
4. **Work out which face is upstream.** Start with both ADDR pins as inputs with pull-downs. The face whose ADDR goes high first is upstream, and the other one becomes the output.
5. **INT** is open-drain and shared: pull it low while any event is queued, and release it when the queue is empty. Never drive it high.
6. **Registers.** Always send exactly the number of bytes the brain reads:

| Register | Reply |
|---|---|
| `0x00` | 4 bytes: `type`, `controlId`, `delta`, `value`. Takes the oldest queued event, or all zeros if none. |
| `0x01` | 1 byte: `0x02` (Button Matrix) |
| `0x02` | 15 bytes: the label, e.g. `Buttons`, zero-padded |

## Keys → events

| Key | `controlId` | Event | Notes |
|---|---|---|---|
| Row r, column c (0–3) | `r * 4 + c`, i.e. 0–15 | `0x05` button | Sent on **press** only. The brain fires the key's mapping once per event, so a release event would fire it twice. `value` = 1. |

- Debounce each key on its own, at about 5–20 ms.
- Queue every press, so nothing is lost when several keys go down at once.
- The brain's web UI lists the keys as `L1 Key1` … `Key16`, which is `controlId` + 1.

## Still to define

- The I²C commands for LED colour and brightness. The README promises them, but the brain doesn't send any yet.
- The RP2040-Zero regulator's dropout, checked against the 4.75 V worst case (main README, *Regulator*), before the first PCB.
