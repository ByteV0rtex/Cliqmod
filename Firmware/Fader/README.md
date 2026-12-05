# Knob + Slider module firmware

**Not written yet.** It will grow out of the Pico 2 simulator, [`Pico/Pico.ino`](../Pico/Pico.ino):
- It uses the same chip family and the same Arduino core.
- It already does the whole bus side: addressing, the event queue, INT.

The brain's side is in [`Brain/Brain.ino`](../Brain/Brain.ino) (`addNextModule`, `pollModuleData`).

## Hardware

- **Board:** Waveshare **RP2040-Zero**, 23.5 × 18 mm.
  - It programs over its own USB-C, with no extra programmer.
  - Its edge pads solder flat onto the module's carrier board.
- **Controls:**
  - 2× EC11 encoders with push switch
  - 2× 60 mm-travel B10K linear slide pots, each on an ADC input
- **LEDs:**
  - A WS2812B strip beside each fader shows the fader's position, plus the edge glow.
  - They need 5 V data, so drive them through a 74AHCT1G125.
  - The board's own RGB LED (GP16) can show status.
- **Connectors:** a 7-pin pogo connector on each face (see the main README). ADDR is separate on each face; everything else passes straight through.

### Pinout (provisional)

Only edge pins are used, so nothing needs the pads underneath. The GP numbers are the same on a Pico or Pico 2, so the same wiring works on your Pico 2 for testing.

| Signal | Pin | Notes |
|---|---|---|
| SDA | GP4 | I2C0, same as the simulator |
| SCL | GP5 | I2C0, same as the simulator |
| INT | GP6 | open-drain: only pulled low or released |
| ADDR, pad face (left) | GP7 | either face can be the upstream one |
| ADDR, pin face (right) | GP8 | |
| LED data | GP9 | → 74AHCT1G125 → WS2812B chain |
| Encoder 1 A / B / switch | GP10 / GP11 / GP12 | same as the simulator's encoder |
| Encoder 2 A / B / switch | GP13 / GP14 / GP15 | |
| Fader 1 wiper | GP26 (ADC0) | same as the simulator's pot 0 |
| Fader 2 wiper | GP27 (ADC1) | |
| Status LED | GP16 | on-board RGB LED |
| Spare | GP0–GP3, GP28, GP29 | |

Encoder and switch pins use the internal pull-ups; the common legs go to GND. Each fader's two ends go to 3V3 and GND.

## Prototype first

1. **Now:** the Pico 2 simulator stands in for the module (see its README).
2. **Breadboard module:** an RP2040-Zero with headers on a breadboard.
   - Wire it to the brain exactly like the simulator: same 5 wires, same pull-ups on the brain side.
   - Add the encoders and a pot. Any 10 kΩ linear pot works until the real slide pots arrive.
   - Power it from its own USB-C, with GND shared with the brain. Don't connect 5 V between them.
3. **Firmware:** start from `Pico.ino`.
   - Remove the second virtual module and keep the serial commands for debugging.
   - Add the second encoder, the faders, the two-face ADDR handling and the LEDs.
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
4. **Work out which face is upstream.** Start with both ADDR pins as inputs with pull-downs. The face whose ADDR goes high first is upstream, and the other one becomes the output. That's what lets the same module sit on either side of the brain.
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
| Encoder 1 / 2 turn | 0 / 1 | `0x01` turn | `delta` = signed steps, positive = clockwise. Merge steps that pile up before the brain reads them. |
| Encoder 1 / 2 turn while pushed | 0 / 1 | `0x03` hold+turn | Same `delta` rule |
| Encoder 1 / 2 click | 0 / 1 | `0x02` click | Sent on **release**, and only if the knob wasn't turned while pushed |
| Fader 1 / 2 | 0 / 1 | `0x04` fader | `value` 0–255. Send on change, with about 2 steps of hysteresis and some filtering, but always let 0 and 255 through. Merge with an unread fader event for the same fader. |

The brain turns encoder events into key mappings and fader events into USB-MIDI CC. The CC number is the chain base (20 left, 102 right), plus 4 × position, plus `controlId`.

## Still to define

- The I²C commands for LED colour and brightness. The README promises them, but the brain doesn't send any yet.
- The RP2040-Zero regulator's dropout, checked against the 4.75 V worst case (main README, *Regulator*), before the first PCB.
