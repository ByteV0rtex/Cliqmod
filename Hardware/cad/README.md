# Brain prototype case (3D printed)

A printable case for the brain prototype: an ESP32-S3 DevKit on a half-size breadboard, a
KY-040 encoder, two 12×12 tactile buttons and a display. The footprint is 90 × 90 mm, the
same as the real modules, so it lines up with them later. There are two versions, which
differ only in the display and the height:

| Version | Display | Height | Firmware |
|---|---|---|---|
| `lcd` | 1602 character LCD + PCF8574 I²C backpack | 42 mm | the default build |
| `oled` | 1.3" 128×64 OLED, 7-pin SPI, SH1106 | 35 mm | set `DISPLAY_KIND` to `DISPLAY_SH1106_SPI` |

The OLED is the display the final brain uses, and the OLED case is already the final
brain's height. The firmware drives either one: set `DISPLAY_KIND` at the top of
`Firmware/cliqmod_brain_firmware.ino`. The OLED shows the same 16×2 screens as the LCD.

The model is code ([build123d](https://github.com/gumyr/build123d)). Every dimension is a
named parameter at the top of `brain_case.py`.

![LCD version](previews/lcd/1_outside.png)
![OLED version](previews/oled/1_outside.png)

## Files

| File | What it is |
|---|---|
| `exports/test_coupon.3mf`, `exports/test_coupon.stl` | **Print this first.** Hole and pocket sizes to try your parts in |
| `exports/<version>/brain_print_plate.3mf` | Every brain part, laid out in print orientation on one plate |
| `exports/<version>/stl/brain_*.stl` | The same parts one by one (`_x2` = print two) |
| `exports/<version>/brain_assembly.step` | Assembled printed parts, for Fusion 360 / FreeCAD |
| `brain_case.py` | The model and all its parameters. Run it to rebuild `exports/` |
| `test_coupon.py` | The coupon |
| `dummies.py` | Rough stand-ins for the bought parts, only used for checking |
| `check_fit.py` | Collision check against the stand-ins, plus the images in `previews/` |

`<version>` is `lcd` or `oled`. Only the shell differs between the two; the base plate,
brackets, plungers and knob are the same parts.

## 1. Before you print: measure

These parts vary between sellers. The defaults are typical sizes. Check yours with
calipers and change the parameter in `brain_case.py` if it's off by more than ~0.3 mm.

Both versions:

| Parameter | What to measure | Default |
|---|---|---|
| `BB_L`, `BB_W` | breadboard length and width. It must be ≤ 84 mm long | 82.6 × 54.6 |
| `DK_L` | DevKit length | 69 |
| `SW_HEIGHT` | tactile switch: body bottom to top of the button | 7.3 |
| `ENC_BODY` | encoder: metal body width, depth, height | 12 × 12.5 × 6.5 |
| `ENC_SHAFT_L` | encoder: shaft tip above the top face of its metal body | 20 |
| `ENC_BUSHING_L` | encoder: threaded part above the body | 7 |
| `KNOB_SHAFT` | encoder shaft: `"D"` (one flat side) or `"round"` (knurled/splined) | `"D"` |

LCD version:

| Parameter | What to measure | Default |
|---|---|---|
| `LCD_FRAME_HEIGHT` | top of the metal bezel above the green PCB's top face | 7.6 |
| `LCD_FRAME_W`, `LCD_FRAME_D` | metal bezel width and height | 71.2 × 24.2 |

Also measure the LCD from the top of its bezel down to the lowest point of the backpack
(usually the blue contrast pot); the model assumes 21.2 mm. Then measure the DevKit,
plugged into the breadboard, from the breadboard surface up to the top of its USB-C ports;
the model assumes 7.4 mm. The two must add up to 29 mm or less. If yours come to more,
raise `CASE_H_FOR["lcd"]` by the difference.

OLED version. The shop lists the board size and the lit area but not the holes or where
the glass sits, so these are guesses until you measure:

| Parameter | What to measure | Default |
|---|---|---|
| `OLED_HOLE_DX`, `OLED_HOLE_DY` | mounting holes, centre to centre | 30.4 × 28.5 |
| `OLED_GLASS_W`, `OLED_GLASS_D` | the glass panel | 34.5 × 23 |
| `OLED_GLASS_HEIGHT` | top of the glass above the PCB's top face | 2.1 |
| `OLED_GLASS_OFFSET_Y` | glass centre from the board centre, + toward the pin header | 0 |
| `OLED_AA_OFFSET_Y` | lit area centre from the glass centre, + toward the pin header | 0 |
| `OLED_PCB_T` | board thickness | 1.6 |

The window is 1 mm larger than the lit area on every side, so a small glass offset won't
show. The holes and the glass size matter more: the screw posts sit just outside the glass
pocket. `brain_case.py` refuses to build if the numbers you enter put a post into the glass.

## 2. Print the test coupon (~30 g)

Try each part in its row of holes, then copy the size that fits best into `brain_case.py`:

| Coupon row | Fit you want | Parameter |
|---|---|---|
| EC11 7.0–7.8 | encoder bushing slides in with no wobble | `ENC_HOLE_D` |
| BTN 9.4–9.8 | the printed plunger cap (9.0) drops through freely | `BTN_HOLE_D` |
| SW 12.1–12.5 | the switch body drops in and stays put | `SW_POCKET` |
| M2 tap 1.5–1.7 | an M2 screw cuts its own thread, firm, the boss doesn't split (OLED) | `M2_TAP_D` |
| M2.5 tap 2.0–2.2 | the same for M2.5 (LCD, button brackets) | `M25_TAP_D` |
| M3 tap 2.5–2.7 | the same for M3 | `M3_TAP_D` |
| M3 3.2 / 3.4 | M3 screw passes through; the flat head sits flush | `M3_CLEAR_D` |
| MAG 6.0–6.4 | 6×2 mm magnet presses in (for later: module joints) | `MAGNET_D` |
| insert 4.0 / 4.2 | M3 heat-set insert (for later) | — |
| MX 13.9–14.2 | an MX switch clicks into the 1.5 mm plate (for the Button Matrix) | — |

Then rebuild:

```bash
cd Hardware/cad && .venv/bin/python brain_case.py && .venv/bin/python check_fit.py
```

## 3. Print the brain

`exports/<version>/brain_print_plate.3mf` has everything already oriented. Open it in
Bambu Studio or OrcaSlicer.

- **Material:** PLA or PETG. Nothing in here gets warm.
- **Nozzle / layer:** 0.4 mm, 0.2 mm layers.
- **Walls:** 6 wall loops, so the 2.4 mm walls and the screw standoffs come out solid. 5 top
  and 4 bottom layers, 15–20 % infill.
- **Supports: off.** Nothing needs them:
  - the shell prints upside down, top face on the bed (a textured plate gives the top a nice finish)
  - the corner screw bosses have 45° tapers
  - the display window has a 45° bevel
  - the bridges are short and fine on a Bambu: the top edge of the USB opening (32 mm), and
    the shallow rubber-foot circles under the base plate
- **Orientation of the small parts:**
  - plungers: stem down
  - knob: top face down
  - brackets: flat
  - base plate: engraved side down

Rough material use: shell ~65 g (LCD) or ~60 g (OLED), base plate ~20 g, the rest under 10 g.

## 4. What else you need

Both versions:
- 4× M3×10 countersunk (flat-head, ISO 10642 / DIN 7991): base plate
- 4× M2.5×8 pan head: button brackets
- 4× stick-on rubber feet up to Ø10 mm
- a kit of flat breadboard jumper wires (the pre-cut, solid-core kind that lie flat)
- 22–24 AWG solid-core wire, to solder to the display, encoder and switches

LCD version:
- 4× M2.5×6 pan head: LCD
- an I²C level shifter (BSS138 4-channel or PCA9306). The backpack pulls SDA/SCL up to 5 V
  and the ESP32 is 3.3 V.

OLED version:
- 4× M2×4 pan head: OLED. The screw can be at most the board's thickness + 2.5 mm long,
  or it pushes through the top. M2×4 is right for a 1.6 mm board; for a thinner one, use M2×3.
- no level shifter. The OLED runs from 3V3.

These screws go straight into plastic and cut their own thread. Drive them in once, snug,
and don't crank them.

## 5. Assembly

![LCD sections](previews/lcd/2_sections.png)
![OLED sections](previews/oled/2_sections.png)

1. **Get the header pins out of the way.** There's no room for jumper plugs on them. Cut
   them to about 3 mm and solder wires on:
   - KY-040: its 5 pins point sideways toward the back. A plug on them would sit on the DevKit.
   - LCD backpack: its 4 pins point sideways past the LCD's edge, toward the wall. Don't
     bend them down: they'd hit the back-left corner post.
   - OLED: its 7 pins point down from the back of the board. Cut short, they end 5.5 mm
     above the DevKit's USB-C ports.
2. **Display**, with the shell upside down:
   - **LCD:** drop the bezel into the pocket around the window and screw the LCD to the four
     standoffs with M2.5×6. The standoffs are 0.3 mm short on purpose, so the screws pull
     the bezel tight against the window. Set the backpack's contrast pot now, while you can
     still reach it.
   - **OLED:** pin header toward the back of the case (the USB end). Drop the glass into
     its pocket and screw the board to the four short posts with M2×4. The posts are 0.2 mm
     short, so the screws pull the glass against the window. Snug only: the glass is
     glued to the board and doesn't like being squeezed.
3. **Encoder:** push the bushing up through its hole from inside, with the metal body in
   the square pocket (that stops it turning). Washer and nut on top. Knob on last.
4. **Buttons:**
   - Solder wires to two legs of each switch (one leg per side).
   - Drop a plunger into each hole from inside, cap first.
   - Put a switch in each bracket, with the legs through the slots.
   - Screw the bracket onto the two standoffs with M2.5×8.
5. **Base plate:**
   - Stick the breadboard down between the two rails, pushed back against the two stops.
   - Plug in the DevKit with its USB-C end toward the back, level with the breadboard's end.
     The USB-C ports then sit in the back opening once it's closed.
   - LCD version: put the level shifter on the breadboard too.
6. **Wire it.** The controls (pins from the top of `Firmware/cliqmod_brain_firmware.ino`):

   | Part | Pin | DevKit |
   |---|---|---|
   | KY-040 | + / GND | **3V3** (not 5V) / GND |
   | KY-040 | CLK / DT / SW | GPIO 4 / 5 / 6 |
   | Left button | the two legs | GPIO 7 and GND |
   | Right button | the two legs | GPIO 15 and GND |

   LCD version:

   | LCD backpack | DevKit |
   |---|---|
   | VCC / GND | 5V / GND |
   | SDA / SCL | through the level shifter to GPIO 10 / 11 (low side on 3V3) |

   OLED version. Build the firmware with `DISPLAY_KIND` set to `DISPLAY_SH1106_SPI`. The
   pins sit next to each other on the DevKit's right-hand header and nothing else uses them:

   | OLED | DevKit |
   |---|---|
   | GND / VCC | GND / 3V3 |
   | D0 (SCK) / D1 (MOSI) | GPIO 39 / 40 |
   | CS / DC / RES | GPIO 41 / 42 / 2 |

   Wiring rules for both versions:
   - There's no room for jumper plugs standing in the breadboard: they're about 15 mm
     tall. On the breadboard, use the flat jumper wires.
   - For the parts in the top half (display, encoder, switches), solder solid-core wire to
     them and push the other end straight into the breadboard.
   - Leave those wires about 15 cm long, so you can open the case like a clamshell.
7. **Close it:** fold the wires in, lower the base plate in, and fit the four M3×10 from
   below. Rubber feet in the four shallow circles.

![LCD assembly](previews/lcd/3_assembly.png)
![OLED assembly](previews/oled/3_assembly.png)

## Why two heights

Both cases stack bought parts. Measured up from the desk, it's whatever hangs lowest from
the top half that sets the height:

| Part | LCD (mm) | OLED (mm) |
|---|---|---|
| base plate | 3 | 3 |
| breadboard | 8.5 | 8.5 |
| DevKit (header plastic, PCB, module) | ~7.4 | ~7.4 |
| gap to the lowest part hanging from the top | ~0.5 | ~5 |
| what hangs from the top | LCD backpack + LCD, ~20.2 | KY-040 board + encoder body, ~8.8 |
| top plate | 2.4 | 2.4 |
| **total** | **42** | **35** |

- **LCD version:** the backpack hangs about 20 mm under the top, and ends up 0.5 mm above
  the DevKit's USB-C ports. That's why only flat wires fit in there. For more room, set
  `CASE_H_FOR["lcd"] = 48`: the gap becomes 6.5 mm, and standing jumper plugs fit beside
  the backpack.
- **OLED version:** the OLED only hangs about 5 mm under the top, so the encoder board is
  now the lowest part. It's 5 mm above the DevKit, and the button switch legs are 5 mm
  above the breadboard. Flat jumper wires fit under both.

`check_fit.py` prints the gaps that are left in each version.

## Options

Set these in `brain_case.py`:

- `MAGNETS = True`: four pockets for 6×2 mm magnets in each side wall, for when modules exist.
- `SIDE_WINDOWS = True`: a cable window in each side wall, for the module connectors.
- `KNOB_SHAFT = "round"`: a plain round hole for knurled encoder shafts (friction fit).

## Rebuilding from scratch

```bash
cd Hardware/cad
uv venv --python 3.11 .venv
uv pip install --python .venv/bin/python -r requirements.txt
.venv/bin/python brain_case.py          # exports/lcd/ and exports/oled/
.venv/bin/python brain_case.py oled     # just one version
.venv/bin/python test_coupon.py         # exports/test_coupon.*
.venv/bin/python check_fit.py           # collision check + previews/, both versions
.venv/bin/python check_fit.py oled --check   # one version, check only
```

`check_fit.py` exits non-zero if any printed part overlaps a stand-in part. The stand-ins
are boxes from typical datasheet sizes, and jumper wires aren't modelled, so do a dry fit
before you screw everything down.
