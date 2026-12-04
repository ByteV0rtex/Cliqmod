# Brain prototype case (3D printed)

A printable case for the brain prototype: an ESP32-S3 DevKit on a half-size breadboard, a
1602 LCD with an I²C backpack, a KY-040 encoder and two 12×12 tactile buttons. It's 90 × 90 ×
42 mm: the same footprint as the real modules, so it lines up with them later.

The model is code ([build123d](https://github.com/gumyr/build123d)). Every dimension is a
named parameter at the top of `brain_case.py`.

![outside](previews/1_outside.png)

## Files

| File | What it is |
|---|---|
| `exports/test_coupon.3mf`, `exports/stl/test_coupon.stl` | **Print this first.** Hole and pocket sizes to try your parts in |
| `exports/brain_print_plate.3mf` | Every brain part, laid out in print orientation on one plate |
| `exports/stl/brain_*.stl` | The same parts one by one (`_x2` = print two) |
| `exports/brain_assembly.step` | Assembled printed parts, for Fusion 360 / FreeCAD |
| `brain_case.py` | The model and all its parameters. Run it to rebuild `exports/` |
| `test_coupon.py` | The coupon |
| `dummies.py` | Rough stand-ins for the bought parts, only used for checking |
| `check_fit.py` | Collision check against the stand-ins, plus the images in `previews/` |

## 1. Before you print: measure

These parts vary between sellers. The defaults are typical sizes. Check yours with
calipers and change the parameter in `brain_case.py` if it's off by more than ~0.3 mm.

| Parameter | What to measure | Default |
|---|---|---|
| `LCD_FRAME_HEIGHT` | LCD: top of the metal bezel above the green PCB's top face | 7.6 |
| `LCD_FRAME_W`, `LCD_FRAME_D` | LCD: metal bezel width and height | 71.2 × 24.2 |
| `BB_L`, `BB_W` | breadboard length and width. It must be ≤ 84 mm long | 82.6 × 54.6 |
| `SW_HEIGHT` | tactile switch: body bottom to top of the button | 7.3 |
| `ENC_SHAFT_L` | encoder: shaft tip above the top face of its metal body | 20 |
| `ENC_BUSHING_L` | encoder: threaded part above the body | 7 |
| `KNOB_SHAFT` | encoder shaft: `"D"` (one flat side) or `"round"` (knurled/splined) | `"D"` |
| `DK_L` | DevKit length | 69 |

Two more that matter because the case is tight vertically. Measure:
- the LCD: from the top of its metal bezel down to the lowest point of the backpack (usually
  the blue contrast pot). The model assumes 21.2 mm.
- the DevKit, plugged into the breadboard: from the breadboard surface up to the top of the
  USB-C ports. The model assumes 7.4 mm.

The two must add up to 29 mm or less. If yours come to more, raise `CASE_H` by the
difference.

## 2. Print the test coupon (~30 g)

Try each part in its row of holes, then copy the size that fits best into `brain_case.py`:

| Coupon row | Fit you want | Parameter |
|---|---|---|
| EC11 7.0–7.8 | encoder bushing slides in with no wobble | `ENC_HOLE_D` |
| BTN 9.4–9.8 | the printed plunger cap (9.0) drops through freely | `BTN_HOLE_D` |
| SW 12.1–12.5 | the switch body drops in and stays put | `SW_POCKET` |
| M2.5 tap 2.0–2.2 | an M2.5 screw cuts its own thread, firm, the boss doesn't split | `M25_TAP_D` |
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

`exports/brain_print_plate.3mf` has everything already oriented. Open it in Bambu Studio or
OrcaSlicer.

- **Material:** PLA or PETG. Nothing in here gets warm.
- **Nozzle / layer:** 0.4 mm, 0.2 mm layers.
- **Walls:** 6 wall loops, so the 2.4 mm walls and the screw standoffs come out solid. 5 top
  and 4 bottom layers, 15–20 % infill.
- **Supports: off.** Nothing needs them:
  - the shell prints upside down, top face on the bed (a textured plate gives the top a nice finish)
  - the corner screw bosses have 45° tapers
  - the LCD window has a 45° bevel
  - the bridges are short and fine on a Bambu: the top edge of the USB opening (32 mm), and
    the shallow rubber-foot circles under the base plate
- **Orientation of the small parts:**
  - plungers: stem down
  - knob: top face down
  - brackets: flat
  - base plate: engraved side down

Rough material use: shell ~65 g, base plate ~20 g, the rest under 10 g.

## 4. What else you need

- 4× M3×10 countersunk (flat-head, ISO 10642 / DIN 7991): base plate
- 4× M2.5×6 pan head: LCD
- 4× M2.5×8 pan head: button brackets
- 4× stick-on rubber feet up to Ø10 mm
- an I²C level shifter (BSS138 4-channel or PCA9306) for the LCD. See below.
- a kit of flat breadboard jumper wires (the pre-cut, solid-core kind that lie flat)
- 22–24 AWG solid-core wire, to solder to the LCD backpack, encoder and switches

These screws go straight into plastic and cut their own thread. Drive them in once, snug,
and don't crank them.

## 5. Assembly

![sections](previews/2_sections.png)

1. **Get the header pins out of the way.** There's no room for jumper plugs on them.
   - LCD backpack: its 4 pins point sideways past the LCD's edge, toward the wall. Cut them
     to about 3 mm and solder wires on. Don't bend them down: they'd hit the back-left
     corner post.
   - KY-040: bend its 5 pins down and solder wires on. A plug on them would sit on the DevKit.
2. **LCD:** shell upside down. Drop the LCD's bezel into the pocket around the window and
   screw it to the four standoffs with M2.5×6. The standoffs are 0.3 mm short on purpose, so
   the screws pull the bezel tight against the window. Set the backpack's contrast pot now,
   while you can still reach it.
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
   - Put the level shifter on the breadboard too.
6. **Wire it** (pins from the top of `Firmware/cliqmod_brain_firmware.ino`):

   | Part | Pin | DevKit |
   |---|---|---|
   | LCD backpack | VCC / GND | 5V / GND |
   | LCD backpack | SDA / SCL | through the level shifter to GPIO 10 / 11 (low side on 3V3) |
   | KY-040 | + / GND | **3V3** (not 5V) / GND |
   | KY-040 | CLK / DT / SW | GPIO 4 / 5 / 6 |
   | Left button | the two legs | GPIO 7 and GND |
   | Right button | the two legs | GPIO 15 and GND |

   At 42 mm there's no room for jumper plugs standing in the breadboard: they're about
   15 mm tall.
   - On the breadboard, use the flat jumper wires.
   - For the parts in the top half (LCD, encoder, switches), solder solid-core wire to
     them and push the other end straight into the breadboard.
   - Leave those wires about 15 cm long, so you can open the case like a clamshell.
7. **Close it:** fold the wires in, lower the base plate in, and fit the four M3×10 from
   below. Rubber feet in the four shallow circles.

![assembly](previews/3_assembly.png)

## Why 42 mm tall and not the brain's 35 mm

The 35 mm in the main README is for the finished brain: a custom PCB and a small OLED. This
prototype stacks bought parts, measured up from the desk:

| Part | Height (mm) |
|---|---|
| base plate | 3 |
| breadboard | 8.5 |
| DevKit (header plastic, PCB, module) | ~7.4 |
| gap between the DevKit and the LCD backpack | ~0.5 |
| LCD backpack (hanging under the LCD) | ~12 |
| LCD (PCB + bezel, less the 1 mm recess) | ~8.2 |
| top plate | 2.4 |

That adds up to 42 mm. The LCD backpack ends up 0.5 mm above the DevKit's USB-C ports,
which is why only flat wires fit in there. `check_fit.py` prints the gaps that are left.
For more room, set `CASE_H = 48`: the gap becomes 6.5 mm, and standing jumper plugs fit
beside the backpack.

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
.venv/bin/python brain_case.py      # exports/
.venv/bin/python test_coupon.py     # exports/ (coupon)
.venv/bin/python check_fit.py       # collision check + previews/
```

`check_fit.py` exits non-zero if any printed part overlaps a stand-in part. The stand-ins
are boxes from typical datasheet sizes, and jumper wires aren't modelled, so do a dry fit
before you screw everything down.
