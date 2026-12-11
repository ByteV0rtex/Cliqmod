# Printed prototype cases (3D printed)

Printable cases for the Cliqmod prototypes, as code
([build123d](https://github.com/gumyr/build123d)). Every dimension is a named parameter at
the top of its script.

The prototype goes through three stages: breadboard, hand-soldered perfboard, then PCB.
These cases cover the first two.

| Case | Stage | Inside | Size (W × D × H) |
|---|---|---|---|
| Brain `lcd-breadboard` / `oled-breadboard` | 1 | ESP32-S3 DevKit on a half-size breadboard | 90 × 90 × 42 / 35 mm |
| Brain `lcd-perfboard` / `oled-perfboard` | 2 | DevKit in female headers on a 6 × 8 cm perfboard; module connector + magnets in both side walls | 90 × 90 × 47 / 38.5 mm |
| Knob + Slider (`fader`) | 2 | RP2040-Zero on a 4 × 6 cm perfboard, 2 encoders, 2 slide pots; connector + magnets | 90 × 130 × 38.5 mm |
| Button Matrix (`buttons`) | 2 | RP2040-Zero on a 4 × 6 cm perfboard, 16 MX switches with printed keycaps; connector + magnets | 90 × 90 × 30 mm |

Everything lies flat on the desk with its controls on top. The Knob + Slider is 40 mm
deeper than the others: the back edges line up, so the USB cables leave in one line, and
its faders reach toward you, each encoder behind its fader.

The brain's display sets its height:
- **LCD:** the 1602 LCD + PCF8574 I²C backpack. This is the firmware's default build.
- **OLED:** the 1.3" 128×64 SH1106 SPI OLED. Set `DISPLAY_KIND` to `DISPLAY_SH1106_SPI` at
  the top of `Firmware/Brain/Brain.ino`. This is the final brain's display and height.

The perfboard brain and the two modules share one side joint (`shared.py`), so any of them
snaps onto any other. Hole-by-hole perfboard wiring for all three is in
[`Hardware/wiring`](../wiring/).

![Brain, OLED, perfboard](previews/oled-perfboard/1_outside.png)
![Knob + Slider](previews/fader/1_outside.png)
![Button Matrix](previews/buttons/1_outside.png)

## The side joint

Every stage-2 case has the same joint in both side walls, at the same place measured from
the desk and from the back edge:

- **Connector:** a 7-pin 2.54 mm magnetic pogo connector pair, the straight kind with solder
  tails out of the back. The male half (spring pins) goes in the **right** wall and the
  female half (flat pads) in the **left** wall. Pin 1 (5V) is at the front. Each half is
  glued into a pocket, so its face ends flush with the wall. Its leads go through a window
  behind the pocket to the perfboard.
- **Magnets:** four 6 × 2 mm discs per side wall, pressed (or glued) in from outside. The
  connector's own magnets only line the pins up; these four hold the cases together
  against the pogo springs.
- **Polarity:** right wall north pole out, left wall south pole out, on every case. Then a
  right wall always attracts a left wall, and two right walls repel, so a module can't snap
  on the wrong way round. Mark one magnet and check each new one against it before you
  press it in. A compass helps: north out attracts the compass's south end.
- **Position:** the connector centre is 12.5 mm above the desk and 45 mm from the back edge.
  The magnets sit 30 mm in front of and behind it, 9 and 21 mm above the desk.

## Files

| File | What it is |
|---|---|
| `exports/test_coupon.3mf`, `.stl` | **Print this first.** Hole and pocket sizes to try your parts in |
| `exports/<case>/*_print_plate.3mf` | Every part of one case, laid out in print orientation on one plate |
| `exports/<case>/stl/*.stl` | The same parts one by one (`_x2` = print two) |
| `exports/buttons/buttons_keycaps_x16.3mf` | The 16 keycaps on their own plate, to print in another colour |
| `exports/<case>/*_assembly.step` | Assembled printed parts, for Fusion 360 / FreeCAD |
| `previews/<case>/*.png` | Outside, sections with the bought parts, what mounts where, print layout |
| `brain_case.py` | The brain and its parameters |
| `module_case.py` | Both module cases and their parameters |
| `shared.py` | The side joint, the perfboard posts, the RP2040-Zero |
| `test_coupon.py` | The coupon |
| `dummies.py` | Rough stand-ins for the brain's bought parts, only used for checking |
| `check_fit.py` | Collision check against the stand-ins, plus the images in `previews/` |

`<case>` is `lcd-breadboard`, `lcd-perfboard`, `oled-breadboard`, `oled-perfboard`, `fader`
or `buttons`. The four brain versions share the base plate's screws, the keycaps and the knob. The
modules reuse the brain's knob, encoder mount, walls, corner screws and base plate design;
the brain's two buttons use the Button Matrix's MX switches and keycaps (`shared.py`).

## 1. Before you print: measure

These parts vary between sellers. The defaults are typical sizes. Check yours with
calipers and change the parameter if it's off by more than ~0.3 mm.

Brain, all versions (`brain_case.py`):

| Parameter | What to measure | Default |
|---|---|---|
| `DK_L`, `DK_W` | DevKit length (antenna included) and width | 63.2 × 28.2 |
| `ENC_BODY` | encoder: body width, depth, height (no legs) | 12 × 13 × 6 |
| `ENC_LEG_L` | encoder: legs below the body | 4.8 |
| `ENC_SHAFT_L` | encoder: shaft tip above the top face of its metal body | 16 |
| `ENC_BUSHING_L` | encoder: threaded part above the body | 7.5 |
| `KNOB_SHAFT` | encoder shaft: `"D"` (one flat side) or `"round"` (knurled/splined) | `"round"` |

The numbers above are from the encoders and DevKit actually used. The encoder is a bare EC11:
solder wires straight to its legs.

Breadboard versions: `BB_L`, `BB_W`, the breadboard's length and width (≤ 84 mm long),
default 82.6 × 54.6.

Perfboard versions:

| Parameter | What to measure | Default |
|---|---|---|
| `PB_W`, `PB_L` (brain) | perfboard width and length | 60 × 80 |
| `PB_COLS`, `PB_ROWS` (brain) | its holes: across, front to back | 22 × 27 |
| `PB_T`, `PB_HOLE_INSET` (brain) | its thickness; corner-hole centres from the edges | 1.4 / 2.35 |
| `FEMALE_H` (brain) | perfboard top to the DevKit's underside, DevKit pushed into its female headers | 11.0 |
| `CONN_L`, `CONN_H` (shared) | connector housing length (magnets included) and height | 28 × 4.3 |
| `CONN_DEPTH` (shared) | connector housing depth, face to back, without pins or tails: male / female | 3.8 / 3.8 |

All are measured from the board, headers and connectors actually used. The DevKit's
header rows have to land on the board's holes: with an even number of columns the board's
centre falls between two holes, so `DK_X` puts the DevKit half a hole off centre.
`brain_case.py` refuses to build if they miss.

LCD version:

| Parameter | What to measure | Default |
|---|---|---|
| `LCD_FRAME_HEIGHT` | top of the metal bezel above the green PCB's top face | 7.6 |
| `LCD_FRAME_W`, `LCD_FRAME_D` | metal bezel width and height | 71.2 × 24.2 |

Also measure the LCD from the top of its bezel down to the lowest point of the backpack
(usually the blue contrast pot); the model assumes 21.2 mm. Then measure the DevKit,
plugged into the breadboard, from the breadboard surface up to the top of its USB-C ports;
the model assumes 7.4 mm. The two must add up to 29 mm or less. If yours come to more,
raise `CASE_H_FOR["lcd"]` by the difference. (On perfboard the DevKit sits 4.4 mm higher,
so that version is 5 mm taller: `CASE_H_PERFBOARD_EXTRA`.)

OLED version. The shop lists the board size and the lit area but not the holes or where
the glass sits. These are measured on one module, by caliper and from a photo scaled by the
board; check yours against them:

| Parameter | What to measure | Measured |
|---|---|---|
| `OLED_PCB_W`, `OLED_PCB_D`, `OLED_PCB_T` | the board | 35.6 × 33.3 × 1.1 |
| `OLED_HOLE_DX`, `OLED_HOLE_DY` | mounting holes, centre to centre | 30.4 × 28.5 |
| `OLED_PCB_OFFSET_Y` | board centre from the holes' centre, + toward the pin header | 0.7 |
| `OLED_GLASS_W`, `OLED_GLASS_D` | the glass panel, unlit strip included | 34.3 × 23.1 |
| `OLED_GLASS_HEIGHT` | top of the glass above the PCB's top face | 1.9 |
| `OLED_GLASS_OFFSET_Y` | glass centre from the holes' centre, + toward the pin header | 0 |
| `OLED_AA_OFFSET_Y` | lit area centre from the glass centre, + toward the pin header | 2.1 |

The holes aren't centred on the board: the two away from the pins sit almost on its edge,
which makes edge-to-hole measurements misleading. The glass, though, is centred on them.
The lit area's position is the middle of the glass's dark part; the window is 1 mm larger
than the lit area on every side, so being a little off won't show. `brain_case.py` refuses
to build if the numbers you enter put a screw hole into the glass pocket. The pocket also
has a relief for the ribbon, which leaves the glass's far edge and wraps round the board.

Modules (`module_case.py`):

| Parameter | What to measure | Default |
|---|---|---|
| `ZPB_W`, `ZPB_L` | the Zero's perfboard width and length | 40 × 60 |
| `ZPB_MARGIN` | that board's edge to the centre of its first row of holes | 5.9 |
| `PB_HOLE_INSET` (shared) | that board's corner-hole centres from the edges | 2.5 |
| `ZERO_PIN1`, `ZERO_USB_OVERHANG` (shared) | Zero: USB end to its first pins; USB-C shell beyond the board | 1.6 / 0.6 |
| `SP_BOARD_W`, `SP_BOARD_L` | slide-pot module board | 20 × 90 |
| `SP_HOLE_DX`, `SP_HOLE_DY` | its mounting holes, centre to centre, across / along | 15 × 84 |
| `SP_BODY_W`, `SP_BODY_L`, `SP_BODY_H` | the pot body on it; H from the board's top face | 9 × 75 × 7 |
| `SP_LEVER_L` | lever tip above the body | 15 |
| `SP_HEADER_Y` | board's end to the middle of its 4-pin header | 14 |
| `MX_BELOW` | MX switch housing below the plate: from the seam between its top and bottom halves down to the housing's bottom, less the 1.5 mm plate | 3.8 (measured) |
| `MX_STEM_TOP`, `MX_CROSS_H` | MX stem top above the plate at rest; the cross on top of it | 11.6 / 3.6 |

The slide-pot numbers matter most: the standoffs are printed into the top, so the holes
have to match. `module_case.py` refuses to build if a standoff lands in the pot body.

## 2. Print the test coupon (~35 g)

Try each part in its row of holes, then copy the size that fits best:

| Coupon row | Fit you want | Parameter | v3 result |
|---|---|---|---|
| EC11 7.0–7.8 | encoder bushing slides in with no wobble | `ENC_HOLE_D` | 7.2 (7.0 scrapes the thread) |
| BTN 9.4–9.8 | the printed plunger cap (9.0) drops through freely | — | not needed: the brain's buttons are MX now |
| SW 12.1–12.5 | the switch body drops in and stays put | — | not needed: the brain's buttons are MX now |
| M2 tap 1.5–1.7 | an M2 screw cuts its own thread, firm, the boss doesn't split (OLED, perfboards) | `M2_TAP_D` | 2.0 (1.5–1.7 too tight) |
| M2.5 tap 2.0–2.2 | the same for M2.5 (LCD, slide pots) | `M25_TAP_D` | 2.2 |
| M3 tap 2.5–2.7 | the same for M3 | `M3_TAP_D` | 2.8 (2.7 still hard to drive) |
| M3 3.2 / 3.4 | M3 screw passes through; the flat head sits flush | `M3_CLEAR_D` | 3.4 |
| MAG 6.0–6.4 | 6×2 mm magnet presses in and stays | `MAGNET_D` (shared) | 6.2 |
| KNOB 5.7–6.1 | push the knurled encoder shaft in up to its thread: a firm push, and turning the coupon like a knob clicks the encoder instead of slipping | `KNOB_KNURL_D` | 6.1 |
| MX 13.9–14.2 | an MX switch clicks into the 1.5 mm plate and holds | `MX_CUT` (shared) | 14.0 (all of them hold) |
| KEY 1.30–1.45 | push a switch's stem into the little cross socket: a firm push on, no wobble, pulls off by hand | `KEY_CROSS_W` (shared) | 1.45 |

Then rebuild:

```bash
cd Hardware/cad && .venv/bin/python brain_case.py && .venv/bin/python module_case.py && .venv/bin/python check_fit.py
```

## 3. Print

Each `*_print_plate.3mf` has the case's parts already oriented. Open it in Bambu Studio or
OrcaSlicer. The Knob + Slider plate is about 190 × 160 mm. On a smaller bed, print the
shell and the base plate separately from the STLs.

- **Material:** PLA or PETG. Nothing in here gets warm. For the Knob + Slider's LED strips,
  print the shell in white or natural: the LEDs glow through a 0.8 mm skin.
- **Nozzle / layer:** 0.4 mm, 0.2 mm layers.
- **Walls:** 6 wall loops, so the 2.4 mm walls and the screw standoffs come out solid. 5 top
  and 4 bottom layers, 15–20 % infill.
- **Supports: off.** Nothing needs them:
  - the shells print upside down, top face on the bed (a textured plate gives the top a nice finish)
  - the corner screw bosses and the connector bosses have 45° tapers
  - the display window has a 45° bevel
  - the bridges are short: the top edge of the USB opening, the connector's tail window,
    and the shallow rubber-foot circles under the base plate
- **Small parts:** knobs top face down, base plates engraved side down.
- **Keycaps** (16 for the Button Matrix, 2 on the brain's plate): upright, skirt on the bed.
  The top is level with a smooth dish over all of it, 1.2 mm deep from the corners, so it
  curves down to the middle from all four sides, and its edges are rounded; printing upright
  makes all of that a smooth top surface. Each is a hollow cap with sides leaning in ~17°, a
  round stem growing straight up from the bed, and a flat inside ceiling that bridges the
  3–4 mm from the walls to the stem, so they need no supports. 0.12 mm layers make the dish
  and the sloped sides smoother; print them on their own (`buttons_keycaps_x16.3mf`) if you
  want that, or a different colour from the case. Each cap stands on just its thin skirt and
  stem, so use a brim if your first layer is unreliable.

## 4. What else you need

Every case:
- 4× M3×10 countersunk (flat-head, ISO 10642 / DIN 7991): base plate
- 4× stick-on rubber feet up to Ø10 mm

Brain, all versions:
- 2 MX switches for the buttons, the same as the Button Matrix's (their keycaps are on the
  print plate)
- LCD: 4× M2.5×6 pan head, and an I²C level shifter (BSS138 4-channel or PCA9306). The
  backpack pulls SDA/SCL up to 5 V and the ESP32 is 3.3 V.
- OLED: 4× M2×3 pan head. The screw can be at most the board's thickness + 2.5 mm long, or
  it pushes through the top: 3.6 mm for the measured 1.1 mm board.
  No level shifter: the OLED runs from 3V3.

Brain, breadboard versions:
- a kit of flat breadboard jumper wires (the pre-cut, solid-core kind that lie flat)
- 22–24 AWG solid-core wire, to solder to the display, encoder and switches

Perfboard brain and both modules (the full module list is in
[`Hardware/module-parts.md`](../module-parts.md)):
- the perfboard: 6 × 8 cm for the brain, 4 × 6 cm for a module
- 4× M2×4 pan head: perfboard onto its posts
- one magnetic connector pair and 8 magnets (6 × 2 mm, N52) per case
- CA glue or 5-minute epoxy for the connector halves (and the magnets, if they're loose)
- brain: two 22-pin female headers (cut from 1×40 strips) for the DevKit, male header for
  the display and controls, 4× 4.7 kΩ and 2× 10 kΩ pull-ups
- Knob + Slider: 8× M2.5×6 pan head for the two slide-pot boards

These screws go straight into plastic and cut their own thread. Drive them in once, snug,
and don't crank them.

## 5. Assembly

### Brain, breadboard version

![LCD sections](previews/lcd-breadboard/2_sections.png)
![OLED sections](previews/oled-breadboard/2_sections.png)

1. **Get the header pins out of the way.** There's no room for jumper plugs on them. Cut
   them to about 3 mm and solder wires on:
   - Encoder: solder the wires to the ends of its legs and lead them off sideways, not down:
     the DevKit's antenna end sits under it.
   - LCD backpack: its 4 pins point sideways past the LCD's edge, toward the wall. Don't
     bend them down: they'd hit the back-left corner post.
   - OLED: its 7 pins point down from the back of the board. Cut short, they end about
     5 mm above the DevKit's USB-C ports.
2. **Display**, with the shell upside down:
   - **LCD:** drop the bezel into the pocket around the window and screw the LCD to the four
     standoffs with M2.5×6. The standoffs are 0.3 mm short on purpose, so the screws pull
     the bezel tight against the window. Set the backpack's contrast pot now, while you can
     still reach it.
   - **OLED:** pin header toward the back of the case (the USB end). Drop the glass into
     its pocket and screw the board to the four short posts with M2×3. The posts are 0.2 mm
     short, so the screws pull the glass against the window. Snug only: the glass is
     glued to the board and doesn't like being squeezed.
3. **Encoder:** push the bushing up through its hole from inside, with the 3 legs toward
   the back of the case, so the small tab on the body's top drops into its notch. The
   square pocket and the tab stop it turning. Washer and nut on top. Knob on last.
4. **Buttons:** clip an MX switch into each square hole from the top, pins toward the back
   of the case, and solder a wire to each of its two pins. Push the keycaps on last, as on
   the Button Matrix.
5. **Base plate:**
   - Stick the breadboard down between the two rails, pushed back against the two stops.
   - Plug in the DevKit with its USB-C end toward the back, level with the breadboard's end.
     The USB-C ports then sit in the back opening once it's closed.
   - LCD version: put the level shifter on the breadboard too.
6. **Wire it.** The controls (pins from the top of `Firmware/Brain/Brain.ino`):

   | Part | Pin | DevKit |
   |---|---|---|
   | Encoder | + (KY-040 only) / GND (or C) | **3V3** (not 5V) / GND |
   | Encoder | CLK / DT / SW (or A / B / SW) | GPIO 4 / 5 / 6 |
   | Left button | the two pins | GPIO 7 and GND |
   | Right button | the two pins | GPIO 15 and GND |

   LCD version:

   | LCD backpack | DevKit |
   |---|---|
   | VCC / GND | 5V / GND |
   | SDA / SCL | through the level shifter to GPIO 10 / 11 (low side on 3V3) |

   OLED version. The pins sit next to each other on the DevKit's left-hand header and
   nothing else uses them:

   | OLED | DevKit |
   |---|---|
   | GND / VCC | GND / 3V3 |
   | D0 (SCK) / D1 (MOSI) | GPIO 39 / 40 |
   | CS / DC / RES | GPIO 41 / 42 / 2 |

   Wiring rules:
   - There's no room for jumper plugs standing in the breadboard: they're about 15 mm
     tall. On the breadboard, use the flat jumper wires.
   - For the parts in the top half (display, encoder, switches), solder solid-core wire to
     them and push the other end straight into the breadboard.
   - Leave those wires about 15 cm long, so you can open the case like a clamshell.
7. **Close it:** fold the wires in, lower the base plate in, and fit the four M3×10 from
   below. Rubber feet in the four shallow circles.

![LCD assembly](previews/lcd-breadboard/3_assembly.png)
![OLED assembly](previews/oled-breadboard/3_assembly.png)

### Brain, perfboard version

![OLED perfboard sections](previews/oled-perfboard/2_sections.png)

1. **Solder the perfboard** from [`wiring/brain-perfboard.svg`](../wiring/brain-perfboard.svg):
   the 3V3 rail, the pull-ups and the bottom-side wires first, then the two 22-pin female
   headers, as far back as the DevKit allows. Its USB-C ports must line up with the board's
   back edge to reach the opening. The display and the controls plug onto male pins with
   Dupont wires, so the top half can come off.
2. **Joint:** glue the male connector into the right wall's pocket and the female into the
   left, pin 1 at the front, faces flush with the wall. Solder ~8 cm leads on and run them
   to the landing holes at the board's left and right edges, in pin order. Press in the
   magnets: right wall north out, left wall south out.
3. **Top half:** display, encoder and buttons as in steps 1–4 above.
4. **Base plate:** screw the perfboard onto its four posts with M2×4 and plug the DevKit in.
5. **Test it** before closing: check the board with a multimeter and flash the bring-up test,
   as in [`Firmware/BrainTest`](../../Firmware/BrainTest/README.md). Then flash `Brain.ino`.
6. **Close it** as in step 7 above.

### Knob + Slider

![Knob + Slider sections](previews/fader/2_sections.png)

1. **Slide pots**, with the shell upside down: lay each slide-pot board on its four
   standoffs, pot body down and lever through the slot. Both boards go the same way round:
   header at the back end, on the edge toward the case's left side (as you sit in front of
   it). Cut the header's pins to ~3 mm first. Screw it down with 4× M2.5×6.
2. **LED strips** (optional): stick one into the recess beside each fader, LEDs facing the
   top.
3. **Encoders:** bushing up through its hole from inside, 3 legs toward the back so the tab
   drops into its notch. Washer and nut on top, knob on last.
4. **Joint:** connectors and magnets as on the brain.
5. **Perfboard:** solder it from [`wiring/knob-slider-perfboard.svg`](../wiring/knob-slider-perfboard.svg),
   with the three wires that run under the Zero before the Zero goes on. Screw it onto the
   base plate's posts with 4× M2×4, the Zero's USB-C toward the back.
6. **Wire the controls** to the perfboard with ~15 cm wires, then close it.

### Button Matrix

![Button Matrix sections](previews/buttons/2_sections.png)

1. **Switches:** clip the 16 MX switches into the plate from the top. Their side clips hold
   them; nothing else does.
2. **Matrix:** hand-wire it underneath from
   [`wiring/button-matrix-perfboard.svg`](../wiring/button-matrix-perfboard.svg): one pin of
   each switch to its column wire, a 1N4148 from the other pin to its row wire.
3. **Joint, perfboard, close** as for the Knob + Slider.
4. **Keycaps:** push one straight down onto each switch until its stem sits on the switch's
   slider. They're all the same, so any cap goes on any switch, either way round. Pull a
   cap straight up to take it off (a keycap puller helps).

![Printed keycap](previews/buttons/5_keycap.png)

## Why these heights

Each case stacks bought parts. Measured up from the desk, what hangs lowest from the top
half sets the height:

| Part | Brain LCD | Brain OLED | Knob + Slider | Button Matrix |
|---|---|---|---|---|
| base plate | 3 | 3 | 3 | 3 |
| board, posts, headers | breadboard + DevKit ~16 (perfboard: ~20) | breadboard + DevKit ~16 (perfboard: ~20) | perfboard + Zero ~11.4 | perfboard + Zero ~11.4 |
| gap to the lowest part hanging from the top | ~1 | ~2 (perfboard: ~1) | ~10.5 | ~4 |
| what hangs from the top | LCD + backpack, ~20 | encoder, its legs and wires, ~12 | slide-pot module + screws, ~11 | switch, pins + diodes, ~10.3 |
| top plate | 2.4 | 2.4 | 2.4 | 1.5 over the switches |
| **total** | **42 (47)** | **35 (38.5)** | **38.5** | **30** |

- **LCD brain:** the backpack hangs about 20 mm under the top and ends up about 1 mm above
  the DevKit's USB-C ports. That's why only flat wires fit in there. For more room, set
  `CASE_H_FOR["lcd"] = 48`.
- **Knob + Slider:** the slide pots sit beside the Zero, not over it, so the case could be
  lower. It's 38.5 mm so its top lines up with the OLED brain's (perfboard version).
- **Button Matrix:** 30 mm, 5 mm more than the aluminium version, for the hand wiring and
  the Zero on perfboard.

`check_fit.py` prints the gaps that are left in each case.

## Options

- `SIDE_WINDOWS = True` (`brain_case.py`, breadboard only): a cable window in each side wall.
- `KNOB_SHAFT = "D"` (`brain_case.py`): a D-shaped hole for 6 mm D-shaft encoders, instead
  of the push fit on a knurled shaft. The module knobs follow it.
- `LED_SKIN = 0` (`module_case.py`): no LED recesses in the Knob + Slider's top.

## Rebuilding from scratch

```bash
cd Hardware/cad
uv venv --python 3.11 .venv
uv pip install --python .venv/bin/python -r requirements.txt
.venv/bin/python brain_case.py                 # all four brain versions into exports/
.venv/bin/python brain_case.py oled perfboard  # just one
.venv/bin/python module_case.py                # both modules ("fader" or "buttons" for one)
.venv/bin/python test_coupon.py                # exports/test_coupon.*
.venv/bin/python check_fit.py                  # collision check + previews/, everything
.venv/bin/python check_fit.py oled perfboard --check   # one brain version, check only
.venv/bin/python check_fit.py modules          # both modules
```

`check_fit.py` exits non-zero if any printed part overlaps a stand-in part. The stand-ins
are boxes from typical datasheet sizes, and wires aren't modelled, so do a dry fit before
you screw everything down.
