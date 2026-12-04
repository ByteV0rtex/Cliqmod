"""Cliqmod brain: 3D-printed prototype enclosure, modelled in build123d.

    .venv/bin/python brain_case.py          # rebuild both versions into exports/
    .venv/bin/python brain_case.py oled     # just one version ("lcd" or "oled")
    .venv/bin/python check_fit.py           # interference check + preview renders

Two versions share everything except the display and the height:
  lcd   1602 character LCD + PCF8574 I2C backpack (what the firmware drives today), 42 mm
  oled  1.3" 128x64 OLED module, 7-pin SPI, SH1106 (the final brain's display), 35 mm

All dimensions are millimetres and live in the parameter block below. Change a value,
re-run, re-slice. Values marked MEASURE are typical numbers for parts that vary between
sellers: check yours with calipers before the first full print. Values marked COUPON have
a row of sizes on test_coupon.py: print that first and copy the size that fits best.

Assembly coordinates: origin at the centre of the footprint on the desk, +x to the right,
+y to the back (away from you, where the USB cable leaves), +z up.
"""
from __future__ import annotations

import sys
from pathlib import Path

from build123d import *

C, MIN, MAX = Align.CENTER, Align.MIN, Align.MAX

# =============================================================================== overall
CASE_W = 90.0          # x. Same 90 x 90 footprint as every Cliqmod module (README)
CASE_D = 90.0          # y
CASE_H_FOR = {         # desk to top surface, per display. Both need flat wiring; see
    "lcd": 42.0,       # README.md here. The LCD + backpack hang ~20 mm under the top,
    "oled": 35.0,      # the OLED ~5 mm: that's the whole difference.
}
DISPLAY = "lcd"        # the version being built; switch with use("oled")
WALL = 2.4             # side walls: 6 perimeters with a 0.4 mm nozzle
TOP_T = 2.4            # top plate
CORNER_R = 4.0         # outside vertical edges
TOP_CHAMFER = 0.6      # outside top edge. It prints on the bed, so it also hides
                       # elephant's foot.

# =============================================================================== base plate
PLATE_T = 3.0
PLATE_GAP = 0.2        # per side, between the plate edge and the inside of the walls
BOSS = 8.0             # square corner bosses the plate screws into
BOSS_TOP = 16.0        # z where a boss stops. A 45 deg taper above it prints unsupported.
M3_TAP_D = 2.5         # COUPON. M3 screw driven straight into plastic
M3_TAP_DEPTH = 10.0
M3_CLEAR_D = 3.4       # COUPON. Through the plate
M3_CSK_D = 6.6         # 90 deg countersink for M3 flat-head screws (ISO 10642)
BUMPER_D = 10.5        # shallow locators for stick-on rubber feet (0 = none)
BUMPER_DEPTH = 0.6
BUMPER_XY = 30.0
PLATE_LABEL = "CLIQMOD brain  proto v1"

# =============================================================================== breadboard + DevKit
BB_W = 54.6            # MEASURE. Half-size breadboard, across (x)
BB_L = 82.6            # MEASURE. Along y. The inside is 85.2, so 83.5 is the limit.
BB_H = 8.5
BB_RAIL_T = 1.2        # low rails on the plate that keep the breadboard centred
BB_RAIL_H = 2.5
BB_RAIL_L = 50.0
BB_STOP_H = 2.5        # stop along the plate's back edge: holds the breadboard (and the
                       # DevKit's USB-C ports) clear of the back wall while the plate goes in

DK_W = 25.4            # MEASURE. ESP32-S3-DevKitC-1 N16R8
DK_L = 69.0            # MEASURE. Clones run 63-69
DK_HEADER_GAP = 2.5    # pin-header plastic between breadboard top and DevKit PCB
USB_ABOVE_BB = DK_HEADER_GAP + 1.6 + 1.6   # breadboard top to USB-C centre line
USB_CUT_W = 32.0       # one opening for both USB-C ports and their plug bodies
USB_CUT_H = 12.0

# =============================================================================== LCD
# 1602 character LCD (HD44780) with a PCF8574 I2C backpack soldered on the back.
LCD_PCB_W, LCD_PCB_D = 80.0, 36.0
LCD_HOLE_DX, LCD_HOLE_DY = 75.0, 31.0       # mounting-hole pitch
LCD_FRAME_W, LCD_FRAME_D = 71.2, 24.2       # MEASURE. Metal bezel footprint
LCD_FRAME_HEIGHT = 7.6                      # MEASURE. Bezel top above the PCB top face
LCD_VIEW_W, LCD_VIEW_D = 64.5, 16.0         # viewing area
LCD_RECESS = 1.0       # the bezel sits this deep in a pocket under the top plate
LCD_FIT = 0.6          # per side, bezel pocket clearance
LCD_WINDOW_MARGIN = 0.5  # per side, window beyond the viewing area
LCD_WINDOW_CHAMFER = 1.0  # 45 deg bevel round the outside of the window
LCD_PRELOAD = 0.3      # standoffs this much short, so the screws pull the bezel tight
LCD_STANDOFF_D = 5.5
LCD_BACK_GAP = 1.0     # LCD PCB edge to the back wall
M25_TAP_D = 2.1        # COUPON. M2.5 screw driven straight into plastic

# =============================================================================== OLED
# 1.3" 128x64 OLED module, 7-pin SPI (SH1106). The shop page gives the board (35.4 x 33.5)
# and the lit area, but not the hole positions or where the glass sits: MEASURE those.
OLED_PCB_W, OLED_PCB_D = 35.4, 33.5
OLED_PCB_T = 1.6                            # MEASURE (1.0-1.6)
OLED_HOLE_DX, OLED_HOLE_DY = 30.4, 28.5     # MEASURE. Mounting-hole pitch (M2)
OLED_GLASS_W, OLED_GLASS_D = 34.5, 23.0     # MEASURE. Glass panel
OLED_GLASS_HEIGHT = 2.1                     # MEASURE. Glass top above the PCB top face
OLED_GLASS_OFFSET_Y = 0.0   # MEASURE. Glass centre from the board centre, + = toward the pins
OLED_AA_W, OLED_AA_D = 29.42, 14.7          # lit area
OLED_AA_OFFSET_Y = 0.0      # MEASURE. Lit area centre from the glass centre, + = toward the pins
OLED_CY = 20.0              # board centre on the top; the pins point to the back
OLED_RECESS = 1.0           # the glass sits this deep in a pocket under the top plate
OLED_FIT = 0.5              # per side, glass pocket clearance
OLED_WINDOW_MARGIN = 1.0    # per side beyond the lit area (forgives a glass offset)
OLED_WINDOW_CHAMFER = 1.0
OLED_PRELOAD = 0.2          # standoffs this much short, so the screws pull the glass tight
OLED_STANDOFF_D = 4.0
OLED_SCREW_SKIN = 0.8       # plastic left above the M2 screw holes
M2_TAP_D = 1.6              # COUPON. M2 screw driven straight into plastic

# =============================================================================== controls
CONTROLS_Y = -24.0     # the encoder and both buttons sit on this line

# EC11 encoder on a KY-040 board, held by its M7 nut on top
ENC_HOLE_D = 7.4       # COUPON
ENC_POCKET = 13.0      # square pocket for the encoder body, stops it turning
ENC_POCKET_DEPTH = 0.8  # leaves 1.6 mm of plate, so the nut gets enough thread
ENC_BODY = (12.0, 12.5, 6.5)  # MEASURE. EC11 body w, d, h
ENC_BUSHING_L = 7.0    # MEASURE (5-7). Threaded bushing above the body
ENC_SHAFT_L = 20.0     # MEASURE. Shaft tip above the body's top face

# 12 x 12 x 7.3 tactile switches under printed plungers
BTN_X = 25.0           # buttons at x = -BTN_X (left) and +BTN_X (right)
BTN_HOLE_D = 9.6       # COUPON. Plunger cap hole
SW_SIZE = 12.0
SW_HEIGHT = 7.3        # MEASURE. Body bottom to actuator top
SW_POCKET = 12.4       # COUPON
SW_POCKET_DEPTH = 2.0
SW_LEG_X = 6.25        # the legs leave the body on its -x and +x sides
SW_SLOT_W, SW_SLOT_L = 1.8, 8.0
BRK_W, BRK_D, BRK_T = 18.0, 30.0, 3.0   # bracket that holds a switch
BRK_SCREW_DY = 11.0    # bracket screws, in front of and behind the switch
BRK_STANDOFF_D = 5.5
M25_CLEAR_D = 2.8

PLG_CAP_D = 9.0        # plunger cap, through the top plate
PLG_PROUD = 1.5        # cap height above the top surface
PLG_FLANGE_D = 12.5    # keeps the plunger inside
PLG_FLANGE_T = 1.2
PLG_STEM_D = 7.0       # presses the switch. 45 deg cone up to the flange.
PLG_STEM_L = 1.0
PLG_REST_GAP = 0.2     # flange to top plate at rest. If the stack is a hair long, the
                       # switch is not held down (its travel is only ~0.25 mm).

# encoder knob
KNOB_D = 22.0
KNOB_GAP = 1.0         # knob bottom to the top surface, pushed fully onto the shaft
KNOB_TOP_SKIN = 1.2
KNOB_SHAFT = "D"       # MEASURE. "D" = 6 mm D-shaft. "round" = knurled shaft, friction fit
KNOB_SHAFT_D = 6.1
KNOB_FLAT = 4.6        # across the flat (the shaft is 4.5)
KNOB_FLAT_LEN = 6.0    # the D only grips the top of the shaft, where the flat is
KNOB_NUT_RECESS_D = 12.5  # clears the M7 nut and washer
KNOB_FLUTES = 30

# =============================================================================== optional
MAGNETS = False        # 4 pockets per side face for 6 x 2 mm magnets (module joints)
MAGNET_D = 6.2         # COUPON
MAGNET_DEPTH = 2.1
MAGNET_PAD = 1.6       # inside pads, so a pocket leaves 1.9 mm of wall
MAGNET_Y = (-30.0, 30.0)    # magnet heights follow the case height; see _derive()
SIDE_WINDOWS = False   # cable windows in both side walls, for the module connectors
SIDE_WINDOW_W, SIDE_WINDOW_H = 24.0, 10.0

# =============================================================================== derived
CORNERS = [(-1, -1), (1, -1), (1, 1), (-1, 1)]


def _derive() -> None:
    """Recompute everything that depends on the parameters above (and on DISPLAY)."""
    IN_X = CASE_W / 2 - WALL          # inside half-width
    IN_Y = CASE_D / 2 - WALL
    Z_IN = CASE_H - TOP_T             # underside of the top plate
    BOSS_XY = [(sx * (IN_X - BOSS / 2), sy * (IN_Y - BOSS / 2)) for sx, sy in CORNERS]

    LCD_CY = IN_Y - LCD_BACK_GAP - LCD_PCB_D / 2
    LCD_STANDOFF_L = LCD_FRAME_HEIGHT - LCD_RECESS - LCD_PRELOAD
    Z_LCD_PCB_TOP = Z_IN + LCD_RECESS - LCD_FRAME_HEIGHT     # bezel seated in its pocket

    OLED_GLASS_CY = OLED_CY + OLED_GLASS_OFFSET_Y
    OLED_AA_CY = OLED_GLASS_CY + OLED_AA_OFFSET_Y
    OLED_STANDOFF_L = OLED_GLASS_HEIGHT - OLED_RECESS - OLED_PRELOAD
    Z_OLED_PCB_TOP = Z_IN + OLED_RECESS - OLED_GLASS_HEIGHT  # glass seated in its pocket

    ENC_MOUNT_Z = Z_IN + ENC_POCKET_DEPTH    # top face of the encoder body
    SHAFT_TOP = ENC_MOUNT_Z + ENC_SHAFT_L

    PLG_CONE_H = (PLG_FLANGE_D - PLG_STEM_D) / 2
    PLG_CAP_L = TOP_T + PLG_REST_GAP + PLG_PROUD
    PLG_LEN = PLG_STEM_L + PLG_CONE_H + PLG_FLANGE_T + PLG_CAP_L
    Z_SW_TOP = Z_IN - PLG_REST_GAP - PLG_FLANGE_T - PLG_CONE_H - PLG_STEM_L
    Z_BRK_TOP = Z_SW_TOP - SW_HEIGHT + SW_POCKET_DEPTH
    BRK_STANDOFF_L = Z_IN - Z_BRK_TOP

    USB_Z = PLATE_T + BB_H + USB_ABOVE_BB
    PLATE_HALF_D = IN_Y - PLATE_GAP
    BB_STOP_T = min(2.0, 2 * PLATE_HALF_D - BB_L - 0.2)   # whatever the breadboard leaves, up to 2
    BB_BACK_Y = PLATE_HALF_D - max(BB_STOP_T, 0.0)        # breadboard's back end
    BB_CY = BB_BACK_Y - BB_L / 2

    KNOB_Z0 = CASE_H + KNOB_GAP
    KNOB_H = SHAFT_TOP - KNOB_Z0 + KNOB_TOP_SKIN
    KNOB_RECESS_H = ENC_MOUNT_Z + ENC_BUSHING_L - KNOB_Z0 + 0.6

    MAGNET_YZ = [(y, z) for y in MAGNET_Y for z in (PLATE_T + 9.0, Z_IN - 8.0)]

    globals().update(locals())


def _check() -> None:
    """Catch parameter edits that can't be built before they turn into a bad print."""
    assert BB_L <= 2 * (IN_Y - PLATE_GAP), "breadboard is longer than the inside of the case"
    assert BB_W / 2 + 0.3 + BB_RAIL_T < IN_X - BOSS, "breadboard rails hit the corner bosses"
    assert BTN_X + BRK_W / 2 < IN_X - BOSS or abs(CONTROLS_Y) + BRK_D / 2 < IN_Y - BOSS, \
        "button bracket hits a corner boss"
    assert BTN_X - PLG_FLANGE_D / 2 > ENC_POCKET / 2 + 2, "plunger flange hits the encoder"
    assert KNOB_RECESS_H + 2.0 < KNOB_H - KNOB_TOP_SKIN - KNOB_FLAT_LEN, \
        "knob too short for the shaft: the D-flat section would reach the nut recess"
    assert BRK_STANDOFF_L > 3.0
    if DISPLAY == "lcd":
        assert LCD_PCB_W / 2 + 0.5 < IN_X, "LCD board is wider than the inside of the case"
        assert LCD_HOLE_DX / 2 + LCD_STANDOFF_D / 2 < IN_X, "LCD standoffs run into the walls"
        assert LCD_STANDOFF_L > 2.0, "LCD bezel too low for standoffs; lower LCD_RECESS"
    else:
        assert OLED_STANDOFF_L > 0.3, "OLED glass too thin for standoffs; lower OLED_RECESS"
        pocket_half = OLED_GLASS_D / 2 + OLED_FIT
        assert OLED_HOLE_DY / 2 - OLED_STANDOFF_D / 2 >= pocket_half + abs(OLED_GLASS_OFFSET_Y) - 0.01, \
            "OLED screw standoffs run into the glass pocket"
        assert OLED_CY + OLED_PCB_D / 2 < IN_Y - BOSS or OLED_PCB_W / 2 < IN_X - BOSS, \
            "OLED board hits a corner boss"
        assert OLED_CY - OLED_PCB_D / 2 > CONTROLS_Y + ENC_POCKET / 2 + 2, "OLED runs into the encoder"


def use(display: str) -> None:
    """Switch the whole model (every part function and derived value) to one version."""
    if display not in CASE_H_FOR:
        raise ValueError(f"display must be one of {sorted(CASE_H_FOR)}, not {display!r}")
    globals().update(DISPLAY=display, CASE_H=CASE_H_FOR[display])
    _derive()
    _check()


use(DISPLAY)


# =============================================================================== helpers
def _box(w, d, h, at=(0, 0, 0), align=(C, C, MIN)) -> Part:
    return Pos(*at) * Box(w, d, h, align=align)


def _cyl(d, h, at=(0, 0, 0), align=(C, C, MIN)) -> Part:
    return Pos(*at) * Cylinder(d / 2, h, align=align)


def _union(parts) -> Part:
    out = parts[0]
    for p in parts[1:]:
        out = out + p
    return out


def _engrave(text: str, plane: Plane, size: float, depth: float, into: Vector) -> Part:
    """Text cut `depth` deep, readable when looking at `plane` from its normal side."""
    sk = plane * Text(text, font_size=size, font_style=FontStyle.BOLD, align=(C, C))
    return extrude(sk, amount=depth, dir=into)


# =============================================================================== shell
def _window(cy: float, w: float, d: float, bevel: float) -> list[Part]:
    """Through-window in the top plate with a 45 deg bevel round its outside edge."""
    return [
        _box(w, d, TOP_T + 2, at=(0, cy, Z_IN - 1)),
        loft([Plane.XY.offset(CASE_H - bevel) * Pos(0, cy) * Rectangle(w, d),
              Plane.XY.offset(CASE_H + 0.5) * Pos(0, cy) * Rectangle(w + 2 * bevel + 1, d + 2 * bevel + 1)]),
    ]


def _hanging_standoff(x, y, d, length, tap_d, skin) -> tuple[Part, Part]:
    """Standoff hanging from the top plate, and its screw hole (leaves `skin` on top)."""
    post = _cyl(d, length, at=(x, y, Z_IN + 0.01), align=(C, C, MAX))
    hole = _cyl(tap_d, length + TOP_T - skin, at=(x, y, CASE_H - skin), align=(C, C, MAX))
    return post, hole


def _lcd_mount(adds: list, cuts: list) -> None:
    """1602 LCD: bezel pocket, window, four standoffs."""
    cuts.append(_box(LCD_FRAME_W + 2 * LCD_FIT, LCD_FRAME_D + 2 * LCD_FIT, LCD_RECESS + 1,
                     at=(0, LCD_CY, Z_IN - 1)))
    cuts += _window(LCD_CY, LCD_VIEW_W + 2 * LCD_WINDOW_MARGIN, LCD_VIEW_D + 2 * LCD_WINDOW_MARGIN,
                    LCD_WINDOW_CHAMFER)
    for sx in (-1, 1):
        for sy in (-1, 1):
            post, hole = _hanging_standoff(sx * LCD_HOLE_DX / 2, LCD_CY + sy * LCD_HOLE_DY / 2,
                                           LCD_STANDOFF_D, LCD_STANDOFF_L, M25_TAP_D, TOP_T - 1.0)
            adds.append(post)
            cuts.append(hole)


def _oled_mount(adds: list, cuts: list) -> None:
    """1.3" OLED: glass pocket, window over the lit area, four short M2 standoffs."""
    cuts.append(_box(OLED_GLASS_W + 2 * OLED_FIT, OLED_GLASS_D + 2 * OLED_FIT, OLED_RECESS + 1,
                     at=(0, OLED_GLASS_CY, Z_IN - 1)))
    cuts += _window(OLED_AA_CY, OLED_AA_W + 2 * OLED_WINDOW_MARGIN, OLED_AA_D + 2 * OLED_WINDOW_MARGIN,
                    OLED_WINDOW_CHAMFER)
    for sx in (-1, 1):
        for sy in (-1, 1):
            post, hole = _hanging_standoff(sx * OLED_HOLE_DX / 2, OLED_CY + sy * OLED_HOLE_DY / 2,
                                           OLED_STANDOFF_D, OLED_STANDOFF_L, M2_TAP_D, OLED_SCREW_SKIN)
            adds.append(post)
            cuts.append(hole)


def _corner_boss(sx: int, sy: int) -> Part:
    # Square block in the corner, sunk 1 mm into both walls so it fuses with them.
    x0, x1 = IN_X - BOSS, IN_X + 1.0
    y0, y1 = IN_Y - BOSS, IN_Y + 1.0
    cx, cy = sx * (x0 + x1) / 2, sy * (y0 + y1) / 2
    w, d = x1 - x0, y1 - y0
    block = _box(w, d, BOSS_TOP - PLATE_T, at=(cx, cy, PLATE_T))
    # 45 deg taper back into the corner: the shell prints upside down, so this is the
    # face that would otherwise be a flat overhang.
    tip = Plane.XY.offset(BOSS_TOP + BOSS) * Pos(sx * (IN_X + 0.5), sy * (IN_Y + 0.5)) \
        * Rectangle(1.0, 1.0)
    taper = loft([Plane.XY.offset(BOSS_TOP) * Pos(cx, cy) * Rectangle(w, d), tip])
    return block + taper


def shell() -> Part:
    outer = extrude(RectangleRounded(CASE_W, CASE_D, CORNER_R), CASE_H)
    outer = chamfer(outer.edges().group_by(Axis.Z)[-1], TOP_CHAMFER)
    cavity = extrude(RectangleRounded(2 * IN_X, 2 * IN_Y, max(CORNER_R - WALL, 0.5)), Z_IN)
    part = outer - cavity

    adds, cuts = [], []

    # Corner bosses for the base-plate screws
    for (sx, sy), (bx, by) in zip(CORNERS, BOSS_XY):
        adds.append(_corner_boss(sx, sy))
        cuts.append(_cyl(M3_TAP_D, M3_TAP_DEPTH, at=(bx, by, PLATE_T - 0.01)))

    # Display
    (_lcd_mount if DISPLAY == "lcd" else _oled_mount)(adds, cuts)

    # Encoder: bushing hole and anti-rotation pocket for the body
    cuts.append(_cyl(ENC_HOLE_D, TOP_T + 2, at=(0, CONTROLS_Y, Z_IN - 1)))
    cuts.append(_box(ENC_POCKET, ENC_POCKET, ENC_POCKET_DEPTH + 1, at=(0, CONTROLS_Y, Z_IN - 1)))

    # Buttons: plunger holes, and standoffs for the switch brackets
    for sx in (-1, 1):
        x = sx * BTN_X
        cuts.append(_cyl(BTN_HOLE_D, TOP_T + 2, at=(x, CONTROLS_Y, Z_IN - 1)))
        for sy in (-1, 1):
            y = CONTROLS_Y + sy * BRK_SCREW_DY
            post, hole = _hanging_standoff(x, y, BRK_STANDOFF_D, BRK_STANDOFF_L, M25_TAP_D, TOP_T - 1.0)
            adds.append(post)
            cuts.append(hole)

    # USB-C opening in the back wall
    usb_plane = Plane(origin=(0, IN_Y - 1.0, USB_Z), x_dir=(1, 0, 0), z_dir=(0, 1, 0))
    cuts.append(extrude(usb_plane * RectangleRounded(USB_CUT_W, USB_CUT_H, 2.0), amount=WALL + 2))

    if SIDE_WINDOWS:
        for sx in (-1, 1):
            pl = Plane(origin=(sx * (IN_X - 1.0), 0, PLATE_T + 2 + SIDE_WINDOW_H / 2),
                       x_dir=(0, 1, 0), z_dir=(sx, 0, 0))
            cuts.append(extrude(pl * RectangleRounded(SIDE_WINDOW_W, SIDE_WINDOW_H, 2.0), amount=WALL + 2))

    if MAGNETS:
        for sx in (-1, 1):
            for y, z in MAGNET_YZ:
                pad = Plane(origin=(sx * IN_X, y, z), x_dir=(0, 1, 0), z_dir=(-sx, 0, 0))
                adds.append(extrude(pad * Circle(MAGNET_D / 2 + 2.5), amount=MAGNET_PAD))
                pocket = Plane(origin=(sx * (CASE_W / 2 + 0.01), y, z), x_dir=(0, 1, 0), z_dir=(-sx, 0, 0))
                cuts.append(extrude(pocket * Circle(MAGNET_D / 2), amount=MAGNET_DEPTH + 0.01))

    part = _union([part, *adds])
    for cut in cuts:
        part = part - cut
    part.label = "shell"
    return part


# =============================================================================== base plate
def base_plate() -> Part:
    w, d = 2 * (IN_X - PLATE_GAP), 2 * (IN_Y - PLATE_GAP)
    plate = extrude(RectangleRounded(w, d, max(CORNER_R - WALL - PLATE_GAP, 0.5)), PLATE_T)
    plate = chamfer(plate.edges().group_by(Axis.Z)[0], 0.4)    # bed side: elephant's foot

    for sx in (-1, 1):
        x = sx * (BB_W / 2 + 0.3 + BB_RAIL_T / 2)
        plate = plate + _box(BB_RAIL_T, BB_RAIL_L, BB_RAIL_H, at=(x, BB_CY, PLATE_T - 0.01))
    if BB_STOP_T >= 0.6:
        for x in (-16.0, 16.0):     # two short stops, clear of the corner screws
            plate = plate + _box(14.0, BB_STOP_T, BB_STOP_H,
                                 at=(x, PLATE_HALF_D - BB_STOP_T / 2, PLATE_T - 0.01))

    csk_h = (M3_CSK_D - M3_CLEAR_D) / 2                         # 90 deg countersink
    for bx, by in BOSS_XY:
        plate = plate - _cyl(M3_CLEAR_D, PLATE_T + 1, at=(bx, by, -0.5))
        plate = plate - Pos(bx, by, -0.01) * Cone(M3_CSK_D / 2, M3_CLEAR_D / 2, csk_h, align=(C, C, MIN))

    if BUMPER_D > 0:
        for sx, sy in CORNERS:
            plate = plate - _cyl(BUMPER_D, BUMPER_DEPTH + 0.01, at=(sx * BUMPER_XY, sy * BUMPER_XY, -0.01))

    under = Plane(origin=(0, 0, 0), x_dir=(1, 0, 0), z_dir=(0, 0, -1))   # read from below
    plate = plate - _engrave(PLATE_LABEL, under, 4.5, 0.5, Vector(0, 0, 1))
    plate.label = "base_plate"
    return plate


# =============================================================================== button parts
def button_bracket() -> Part:
    """Holds one 12 x 12 switch under its plunger. Local origin: bottom centre."""
    b = Box(BRK_W, BRK_D, BRK_T, align=(C, C, MIN))
    b = fillet(b.edges().filter_by(Axis.Z), 2.0)
    b = b - _box(SW_POCKET, SW_POCKET, SW_POCKET_DEPTH + 1, at=(0, 0, BRK_T - SW_POCKET_DEPTH))
    for sx in (-1, 1):
        b = b - _box(SW_SLOT_W, SW_SLOT_L, BRK_T + 2, at=(sx * SW_LEG_X, 0, -1))
    for sy in (-1, 1):
        b = b - _cyl(M25_CLEAR_D, BRK_T + 2, at=(0, sy * BRK_SCREW_DY, -1))
    b.label = "button_bracket"
    return b


def plunger() -> Part:
    """Button cap. Local origin: centre of the stem's bottom face (prints this way up)."""
    z = 0.0
    p = _cyl(PLG_STEM_D, PLG_STEM_L)
    z += PLG_STEM_L
    p = p + Pos(0, 0, z - 0.01) * Cone(PLG_STEM_D / 2, PLG_FLANGE_D / 2, PLG_CONE_H + 0.01, align=(C, C, MIN))
    z += PLG_CONE_H
    p = p + _cyl(PLG_FLANGE_D, PLG_FLANGE_T, at=(0, 0, z - 0.01))
    z += PLG_FLANGE_T
    p = p + _cyl(PLG_CAP_D, PLG_CAP_L, at=(0, 0, z - 0.01))
    p = fillet(p.edges().group_by(Axis.Z)[-1], 1.0)
    p.label = "plunger"
    return p


def knob() -> Part:
    """Encoder knob. Local origin: centre of the bottom face."""
    k = _cyl(KNOB_D, KNOB_H)
    k = chamfer(k.edges().group_by(Axis.Z)[-1], 1.0)
    k = chamfer(k.edges().group_by(Axis.Z)[0], 0.5)
    r = KNOB_D / 2 + 0.35
    for i in range(KNOB_FLUTES):
        k = k - Rot(0, 0, 360 * i / KNOB_FLUTES) * _cyl(1.6, KNOB_H - 1.5, at=(r, 0, -0.01))

    k = k - _cyl(KNOB_NUT_RECESS_D, KNOB_RECESS_H, at=(0, 0, -0.01))
    hole_top = KNOB_H - KNOB_TOP_SKIN
    if KNOB_SHAFT == "D":
        flat_x = KNOB_FLAT - KNOB_SHAFT_D / 2          # flat face, measured from the axis
        round_part = _cyl(KNOB_SHAFT_D, hole_top - KNOB_FLAT_LEN - KNOB_RECESS_H + 0.02,
                          at=(0, 0, KNOB_RECESS_H - 0.01))
        d_part = _cyl(KNOB_SHAFT_D, KNOB_FLAT_LEN, at=(0, 0, hole_top - KNOB_FLAT_LEN)) \
            & _box(KNOB_SHAFT_D, KNOB_SHAFT_D, KNOB_FLAT_LEN + 2,
                   at=(flat_x - KNOB_SHAFT_D / 2, 0, hole_top - KNOB_FLAT_LEN - 1))
        k = k - round_part - d_part
    else:
        k = k - _cyl(KNOB_SHAFT_D, hole_top - KNOB_RECESS_H + 0.01, at=(0, 0, KNOB_RECESS_H - 0.01))

    # pointer groove on top, toward +y (over the D-flat's opposite side)
    k = k - _box(1.2, KNOB_D / 2 - 4.0, 0.7, at=(0, 3.0 + (KNOB_D / 2 - 4.0) / 2, KNOB_H - 0.6))
    k.label = "knob"
    return k


# =============================================================================== assembly / export
def printed_parts() -> dict[str, Part]:
    """Every printed part in its assembled position."""
    brk, plg = button_bracket(), plunger()
    parts = {"shell": shell(), "base_plate": base_plate()}
    for name, sx in (("left", -1), ("right", 1)):
        parts[f"bracket_{name}"] = Pos(sx * BTN_X, CONTROLS_Y, Z_BRK_TOP - BRK_T) * brk
        parts[f"plunger_{name}"] = Pos(sx * BTN_X, CONTROLS_Y, Z_SW_TOP) * plg
    parts["knob"] = Pos(0, CONTROLS_Y, KNOB_Z0) * knob()
    for name, p in parts.items():
        p.label = name
    return parts


def print_layout() -> dict[str, tuple[Part, int]]:
    """Each printed part once, rotated to its print orientation, sitting on z = 0,
    with how many to print."""
    return {
        "shell": (Pos(0, 0, CASE_H) * Rot(180, 0, 0) * shell(), 1),      # top face on the bed
        "base_plate": (base_plate(), 1),                                    # label side on the bed
        "button_bracket": (button_bracket(), 2),
        "plunger": (plunger(), 2),                                          # stem on the bed
        "knob": (Pos(0, 0, KNOB_H) * Rot(180, 0, 0) * knob(), 1),           # top on the bed
    }


def summary() -> str:
    if DISPLAY == "lcd":
        display = ("LCD centre y / PCB top z", f"{LCD_CY:.1f} / {Z_LCD_PCB_TOP:.1f} (standoffs "
                   f"{LCD_STANDOFF_L:.1f}, {LCD_PRELOAD:.1f} short)")
    else:
        display = ("OLED centre y / PCB top z", f"{OLED_CY:.1f} / {Z_OLED_PCB_TOP:.1f} (standoffs "
                   f"{OLED_STANDOFF_L:.1f}, {OLED_PRELOAD:.1f} short)")
    rows = [
        ("version", DISPLAY),
        ("case (w x d x h)", f"{CASE_W:.0f} x {CASE_D:.0f} x {CASE_H:.0f} mm, knob top at {KNOB_Z0 + KNOB_H:.1f}"),
        ("inside (w x d x h)", f"{2 * IN_X:.1f} x {2 * IN_Y:.1f} x {Z_IN - PLATE_T:.1f} above the plate"),
        display,
        ("USB opening centre z", f"{USB_Z:.1f}"),
        ("switch actuator top z", f"{Z_SW_TOP:.2f} (bracket standoffs {BRK_STANDOFF_L:.2f})"),
        ("plunger length", f"{PLG_LEN:.2f}"),
        ("knob height / nut recess", f"{KNOB_H:.1f} / {KNOB_RECESS_H:.1f}"),
    ]
    return "\n".join(f"  {k:<26} {v}" for k, v in rows)


# Where each part sits on the print plate (3MF and preview), print orientation.
PRINT_SPOTS = {
    "shell": [(-52, 40)], "base_plate": [(-52, -55)],
    "button_bracket": [(10, -40), (34, -40)], "plunger": [(10, -5), (30, -5)],
    "knob": [(55, -5)],
}
EXPORTS = Path(__file__).parent / "exports"


def export_all() -> Path:
    """Write the current version's files to exports/<version>/."""
    out = EXPORTS / DISPLAY
    stl_dir = out / "stl"
    stl_dir.mkdir(parents=True, exist_ok=True)

    layout = print_layout()
    for name, (part, count) in layout.items():
        suffix = f"_x{count}" if count > 1 else ""
        export_stl(part, str(stl_dir / f"brain_{name}{suffix}.stl"), tolerance=0.01, angular_tolerance=0.1)

    # One 3MF with everything laid out for a single print plate.
    mesher = Mesher()
    for name, (part, count) in layout.items():
        for i, (x, y) in enumerate(PRINT_SPOTS[name][:count]):
            placed = Pos(x, y, 0) * part
            placed.label = f"{name}_{i + 1}" if count > 1 else name
            mesher.add_shape(placed, linear_deflection=0.01, angular_deflection=0.1)
    mesher.write(str(out / "brain_print_plate.3mf"))

    # STEP: the assembled printed parts, for Fusion 360 / FreeCAD
    asm = Compound(label=f"cliqmod_brain_{DISPLAY}", children=list(printed_parts().values()))
    export_step(asm, str(out / "brain_assembly.step"))
    return out


if __name__ == "__main__":
    for version in sys.argv[1:] or list(CASE_H_FOR):
        use(version)
        print(f"Cliqmod brain enclosure, {version} version")
        print(summary())
        print("  exported to", export_all().relative_to(Path(__file__).parent))
