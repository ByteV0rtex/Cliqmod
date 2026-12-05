# Button Matrix module firmware

**Not written yet.** This is what it has to do. The bus side is already worked out:
- [`Pico/Pico.ino`](../Pico/Pico.ino) implements it (addressing, the event queue, INT) and can be ported. Its second virtual module is a stand-in Button Matrix.
- The brain's side is in [`Brain/Brain.ino`](../Brain/Brain.ino) (`addNextModule`, `pollModuleData`).

## Hardware

- **Chip:** CH32V003F4P6, programmed over SWIO with a WCH-LinkE. Either toolchain works:
  - MounRiver Studio (WCH's own IDE)
  - the open-source ch32fun toolkit
- **Keys:** 4×4 hot-swap MX sockets in a matrix with one diode per switch, scanned on 8 GPIO (4 rows, 4 columns). The diodes give full N-key rollover.
- **LEDs:** WS2812B edge glow. They need 5 V data, so drive them through a 74AHCT1G125.
- **Connectors:** a 7-pin pogo connector on each face (see the main README). ADDR is separate on each face; everything else passes straight through.
- **Pins:** not decided yet. They come with the PCB.

## Bus

The main README defines the bus under *I²C addressing* and *Module bus protocol*:

1. **Reset.** While the upstream ADDR is low: forget the address, stop answering, and hold the downstream ADDR low.
2. **Wait for an address.** When upstream ADDR goes high and there's no address yet, answer at `0x08`.
3. **Take the address.** On `[0xA0, addr]` (only while at `0x08`):
   - switch to `addr` within **2 ms**, because the brain checks then
   - drive the downstream ADDR high
4. **Work out which face is upstream.** It's the face whose ADDR went high first.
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
