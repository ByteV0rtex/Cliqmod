# Knob + Slider module firmware

**Not written yet.** This is what it has to do. The bus side is already worked out:
- [`Pico/Pico.ino`](../Pico/Pico.ino) implements it (addressing, the event queue, INT) and can be ported.
- The brain's side is in [`Brain/Brain.ino`](../Brain/Brain.ino) (`addNextModule`, `pollModuleData`).

## Hardware

- **Chip:** CH32V003F4P6, programmed over SWIO with a WCH-LinkE. Either toolchain works:
  - MounRiver Studio (WCH's own IDE)
  - the open-source ch32fun toolkit
- **Controls:**
  - 2× EC11 encoders with push switch
  - 2× 60 mm-travel B10K linear slide pots, each on an ADC input
- **LEDs:** a WS2812B strip beside each fader showing its position, plus the edge glow. They need 5 V data, so drive them through a 74AHCT1G125.
- **Connectors:** a 7-pin pogo connector on each face (see the main README). ADDR is separate on each face; everything else passes straight through.
- **Pins:** not decided yet. They come with the PCB.

## Bus

The main README defines the bus under *I²C addressing* and *Module bus protocol*:

1. **Reset.** While the upstream ADDR is low: forget the address, stop answering, and hold the downstream ADDR low.
2. **Wait for an address.** When upstream ADDR goes high and there's no address yet, answer at `0x08`.
3. **Take the address.** On `[0xA0, addr]` (only while at `0x08`):
   - switch to `addr` within **2 ms**, because the brain checks then
   - drive the downstream ADDR high
4. **Work out which face is upstream.** It's the face whose ADDR went high first. That's what lets the same module sit on either side of the brain.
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
