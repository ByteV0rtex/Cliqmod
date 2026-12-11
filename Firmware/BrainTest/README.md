# Brain bring-up test

A small sketch to flash on a newly soldered brain before the real firmware. It checks the
wiring and shows the results on the OLED and on the serial monitor (115200 baud):

- solder bridges between any two of the brain's signal pins, and pins tied to GND or 3.3 V
- the 4.7 kΩ pull-ups on both I²C buses and the 10 kΩ pull-ups on both INT lines
- the OLED itself, with a frame round the edge of the screen
- the encoder: steps per click, which way counts up, and where it rests
- the encoder's press and both buttons
- both side connectors: a module plugged in should answer at `0x08`

It doesn't start WiFi, the USB keyboard or MIDI, and it doesn't read or write the brain's
saved settings. Flash [`Brain.ino`](../Brain/Brain.ino) again once everything passes.

## 1. Before the first power-up

With the DevKit, the display and everything else unplugged, check the perfboard with a
multimeter at the DevKit's header sockets:

| Between | Should read | If not |
|---|---|---|
| 3V3 and GND | open (OL) | a bridge across the 3V3 rail: find it before plugging anything in |
| 5V and GND | open (OL) | the same on the 5V line |
| 3V3 and 5V | open (OL) | the two rails touch somewhere |
| GPIO 10, 11, 12, 13 and 3V3 | about 4.7 kΩ each | a missing or wrong pull-up (SDA/SCL) |
| GPIO 16, 17 and 3V3 | about 10 kΩ each | a missing or wrong pull-up (INT) |

## 2. Flash it

Same board settings as `Brain.ino` (ESP32S3 Dev Module, USB CDC On Boot: Enabled). In the
Arduino IDE, open `Firmware/BrainTest/BrainTest.ino` and upload it over the port labelled
USB. For the LCD brain, set `USE_OLED` to `0` at the top first: the results then go to the
serial monitor only.

From a terminal, in the repo:

```bash
arduino-cli compile --upload -p <port> --fqbn "esp32:esp32:esp32s3:USBMode=default,CDCOnBoot=cdc,UploadMode=cdc,PartitionScheme=default" Firmware/BrainTest
```

Leave the switches and the encoder alone for the first couple of seconds after a reset,
while the pin checks run. Run the first check with nothing plugged into either side.

## 3. Read the screen

| Line | Good | What else it can say |
|---|---|---|
| frame | touches all four edges | Shifted 2 pixels, with a gap at one side: the module is an SSD1306, so set `OLED_IS_SSD1306` to `1` here and in `Brain.ino`. A blank screen: check VCC, GND and the five signal wires; if they're right, it may be an SSD1306 module, so try `OLED_IS_SSD1306` `1`. |
| `ENC 0  +0  11` | one click clockwise shows `+4`, one back `-4`, and it rests on `11` | See the encoder below. |
| `SW0  L0  R0` | each press adds one; `*` while held | Nothing changes: that switch's wire or its GND. |
| `PULL-UPS ok` | | `NO PULL-UP SDA L`: that line's resistor is missing or not soldered to 3V3. |
| `BRIDGES none` | | `BRIDGE GPIO 10-11`: those two pins touch, usually a solder blob between neighbouring holes. `LOW <pin>`: that pin touches GND. `HIGH <pin>`: it touches 3V3 or a pulled-up line. |
| `LEFT  --  INT H` | `--` with nothing plugged in, `08` with a module | `STUCK`: SDA or SCL is held low. `INT L`: the INT line is held low. |
| `RIGHT --  INT H` | the same | the same |

The serial monitor shows the same in full, with the names of the pins involved. Send `r` to
check again after fixing something, or after plugging in a module. The OLED's own five
pins are only checked at power-up, so press the board's reset button to check those again.

**Encoder.** Turn it one click at a time and watch the middle number:

- **`+4` clockwise, resting on `11`:** right. The brain counts one step per click.
- **`-4` clockwise:** CLK and DT are swapped, so the brain's menus would run backwards.
  Swap the two wires, or set `ENC_REVERSE` to `1` in `Brain.ino`.
- **`+2` per click, resting on `11` and `00` in turn:** a half-step encoder, with half as
  many pulses as clicks. The serial monitor says so too. Set `ENC_STEPS_PER_DETENT` to `2`
  in `Brain.ino` (0.5.1 or later), or it would take two clicks per step.
- **A number that jumps around:** a loose wire, or a broken contact in the encoder.

**Side connectors.** Plug a module, or the [Pico simulator](../Pico/README.md), into one side
and send `r`. The brain resets that chain and enables its first module, which then answers
at `0x08`: that proves SDA, SCL, ADDR and GND all reach it through the connector. Its INT
should read `H` unless the module is calling for attention.

To check the ADDR pads with a multimeter, send `a`: both ADDR pins switch between 0 V and
3.3 V each time.
