"""Cliqmod input modules: 3D-printed prototype cases for the Knob + Slider and the Button
Matrix, modelled in build123d.

    .venv/bin/python module_case.py             # both modules into exports/
    .venv/bin/python module_case.py fader       # just one: "fader" or "buttons"
    .venv/bin/python check_fit.py modules       # interference check + preview renders

These are the stage-2 cases: an RP2040-Zero on a small perfboard inside, and the
magnetic pogo connector plus four magnets in each side face. The joint comes from
shared.py, the same as the brain's perfboard version, so all three snap together.

Both lie flat on the desk with their controls on top, like the brain.

  fader    Knob + Slider, 90 x 130 x 38.5 mm. Two channel strips side by side, each an
           EC11 encoder behind a 60 mm slide pot, with an optional LED strip beside the
           fader that glows through a thin skin of the top. It's 40 mm deeper than the
           other modules: the back edges line up (USB cables in one line) and the
           faders reach toward you.
  buttons  Button Matrix, 90 x 90 x 30 mm. 16 MX switches clip into the top, hand-wired
           with one diode each, with printed flat-topped keycaps. (The aluminium version
           is 25 mm: its PCB sits right under the plate. Hand wiring and the Zero on
           perfboard need the extra 5 mm.)

Assembly coordinates as in brain_case.py: origin at the centre of the footprint on the
desk, +x right, +y back (where the USB cable leaves), +z up. Values marked MEASURE are
typical sizes for parts that vary between sellers. Values marked COUPON have a row of
sizes on test_coupon.py; they read Coupon once tested.
"""
from __future__ import annotations

import sys
from pathlib import Path

from build123d import *

import brain_case as bc
from shared import (C, MAX, MIN, PB_HOLE_INSET, PB_POST_D, PB_POST_H, PB_T, USB_C, ZERO_USB_CUT,
                    ZERO_USB_OVERHANG, _box, _cyl, _engrave, _union, connector_dummy, joint_features,
                    joint_reach, joint_y, magnet_dummies, perfboard_dummy, perfboard_posts, zero_dummy,
                    zero_usb_z)

# =============================================================================== both modules
# The shell, base plate, screws and corner bosses are the brain's (brain_case.py).
CASE_W = bc.CASE_W
WALL, TOP_T, CORNER_R, TOP_CHAMFER = bc.WALL, bc.TOP_T, bc.CORNER_R, bc.TOP_CHAMFER
PLATE_T, PLATE_GAP = bc.PLATE_T, bc.PLATE_GAP
IN_X = CASE_W / 2 - WALL

# Perfboard for the Zero: a 4 x 6 cm board (14 x 20 holes), USB end of the Zero toward the back.
ZPB_W, ZPB_L = 40.0, 60.0      # MEASURE. Across (x), front to back (y)
ZPB_CX = 0.0
ZERO_CX = ZPB_CX - 1.5 * 2.54  # the Zero's headers go in C2 and C8 of the 14 columns (wiring diagram)
ZPB_BACK_GAP = 0.6             # perfboard's back edge to the inside of the back wall
ZPB_MARGIN = 5.9               # MEASURE. Board edge to the centre of its first row of holes
ZERO_PIN1 = 1.6                # MEASURE. The Zero's USB-end edge to its first pins
# The Zero's first pins go in the perfboard's first row, so its USB-C ends up a few mm
# inside the back wall: a cable's plug body reaches in through the opening.

MODULES = {"fader": "Knob + Slider", "buttons": "Button Matrix"}
CASE_D_FOR = {"fader": 130.0, "buttons": 90.0}
CASE_H_FOR = {"fader": 38.5, "buttons": 30.0}   # fader: top level with the OLED brain on perfboard
PLATE_LABEL_FOR = {"fader": "CLIQMOD knob+slider  proto v1", "buttons": "CLIQMOD buttons  proto v1"}
MODULE = "fader"               # the module being built; switch with use("buttons")

# =============================================================================== Knob + Slider
COL_X = 21.0           # the two channel strips at x = -COL_X and +COL_X
FADER_CY = -16.0       # middle of the fader travel (y). Faders run front to back.
ENC_Y = 46.0           # encoder shafts (y), behind the faders

# 10K slide-pot module (the red "Slide Pot" Arduino module: a 60 mm-travel fader on a
# board with four corner holes and a right-angle 4-pin header on one long edge). It hangs
# under the top on four standoffs, pot body up, lever through a slot.
SP_BOARD_W, SP_BOARD_L = 20.0, 90.0   # MEASURE. Across (x), along the travel (y)
SP_BOARD_T = 1.6
SP_HOLE_DX, SP_HOLE_DY = 15.0, 84.0   # MEASURE. Mounting-hole pitch across / along
SP_BODY_W, SP_BODY_L, SP_BODY_H = 9.0, 75.0, 7.0   # MEASURE. Pot body; H = board to body top
SP_TRAVEL = 60.0
SP_LEVER_T, SP_LEVER_W = 1.2, 4.0     # MEASURE. Lever: across the slot, along the travel
SP_LEVER_L = 15.0      # MEASURE. Lever tip above the body top
SP_CAP = (13.0, 22.0, 12.0)           # MEASURE. Cap w, l, h (stand-in only; it comes with the module)
SP_HEADER_Y = 14.0     # MEASURE. Board's back end to the middle of its 4-pin header. Mount
                       # both boards the same way round, header at the back on the left (-x)
                       # edge, and cut its pins to ~3 mm before soldering the wires on.
SP_GAP = 0.6           # pot body top to the underside of the top
SP_SLOT_W = 2.6        # lever slot. A wider slot shows more of the inside.
SP_STANDOFF = 5.0      # square standoffs the board screws onto (M2.5 into plastic)
SP_SCREW_HEAD = 2.0    # M2.5 pan heads under the board
M25_TAP_D = bc.M25_TAP_D

# EC11 encoders: the brain's mount (hole, anti-rotation pocket, M7 nut) and knob.
ENC_HOLE_D, ENC_POCKET, ENC_POCKET_DEPTH = bc.ENC_HOLE_D, bc.ENC_POCKET, bc.ENC_POCKET_DEPTH
ENC_LEGS = 5.0         # legs cut to ~5 mm under the body, wires soldered on

# Optional WS2812B strip beside each fader: a recess on the underside of the top leaves
# a thin skin that the LEDs glow through (print in white or natural; 0 = none).
LED_SKIN = 0.8
LED_X = COL_X - 12.0   # strip centre, on the inner side of each fader
LED_W, LED_L = 10.4, 58.0   # 8 LEDs of a 144 LEDs/m strip (10 mm wide) fit

# =============================================================================== Button Matrix
MX_PITCH = 19.05
MX_CUT = 14.0          # Coupon: the switch clips into all of 13.9-14.2; 14.0 is the MX standard
MX_PLATE_T = 1.5       # the switch clips need 1.5 mm; the rest of the top stays TOP_T
MX_RIB_W, MX_RIB_H = 1.6, 2.0   # stiffening ribs under the plate, between the switches
MX_BELOW = 3.8         # Measured. Switch housing below the plate: 5.3 from the seam between its
                       # halves, less the plate. It rests a little lower, so this errs on the safe side
MX_PINS = 3.3          # pins below the housing
MX_POST_D, MX_POST_L = 4.0, 3.0   # the round plastic post in the middle, below the housing
MX_WIRING = 2.0        # diodes and wires soldered on the pins hang this much lower
MX_STEM_TOP = 11.6     # stem top above the plate's top face, at rest (Cherry MX datasheet)
MX_CROSS_H = 3.6       # the cross on top of the stem; a cap's stem sits on the slider below it
MX_TRAVEL = 4.0

# Printed keycaps: a flat-topped 1u cap with straight sloped sides (like the DSA profile),
# so all 16 are the same and print top face down with no supports.
KEY_BASE = 18.0        # skirt, square: 1.05 mm between caps at 19.05 mm
KEY_TOP = 12.6         # top face
KEY_H = 7.6            # skirt bottom to top face
KEY_WALL = 1.2         # 3 perimeters, measured square to the sloped side
KEY_TOP_T = 1.6
KEY_R_BASE, KEY_R_TOP = 1.2, 2.0   # corner radii
KEY_EDGE = 0.5         # chamfer round the top face; it prints on the bed, so it also hides elephant's foot
KEY_STEM_D = 5.5       # round stem round the cross socket, as on bought caps: it dips into the
                       # switch housing at the bottom of the press, so it can't be fatter
KEY_CROSS_L = 4.2      # both arms of the cross socket (the switch's cross is 4.0)
KEY_CROSS_W = 1.45     # Coupon. Arm width. The switch's arms are 1.17 and 1.31; one width fits
                       # either way round, and the thicker arm does the gripping
KEY_CROSS_DEPTH = 4.2  # deeper than MX_CROSS_H, so the stem bottoms on the slider, not the cross


# =============================================================================== derived
def _derive() -> None:
    CASE_D = CASE_D_FOR[MODULE]
    CASE_H = CASE_H_FOR[MODULE]
    IN_Y = CASE_D / 2 - WALL
    Z_IN = CASE_H - TOP_T
    JOINT_Y = joint_y(CASE_D)                    # 45 mm from the back, like every case
    BOSS_XY = [(sx * (IN_X - bc.BOSS / 2), sy * (IN_Y - bc.BOSS / 2)) for sx, sy in bc.CORNERS]
    BUMPER_XYS = [(sx * bc.BUMPER_XY, sy * (bc.BUMPER_XY + (CASE_D - bc.CASE_D) / 2)) for sx, sy in bc.CORNERS]

    PB_TOP = PLATE_T + PB_POST_H + PB_T
    ZPB_CY = IN_Y - ZPB_BACK_GAP - ZPB_L / 2
    ZERO_USB_END = IN_Y - ZPB_BACK_GAP - ZPB_MARGIN + ZERO_PIN1 + ZERO_USB_OVERHANG
    ZERO_USB_GAP = IN_Y - ZERO_USB_END              # USB-C shell to the inside of the back wall
    USB_Z = zero_usb_z(PB_TOP)

    SP_STANDOFF_L = SP_BODY_H + SP_GAP
    SP_BOARD_TOP = Z_IN - SP_STANDOFF_L          # slide-pot board's top (component) face
    SP_SLOT_L = SP_TRAVEL + SP_LEVER_W + 1.0
    ENC_MOUNT_Z = Z_IN + ENC_POCKET_DEPTH        # top face of the encoder body
    CAP_Z = CASE_H + 1.5                         # fader cap's underside

    MX_Z_TOP = CASE_H                            # top of the switch plate
    MX_Z_PINS = MX_Z_TOP - MX_PLATE_T - MX_BELOW - MX_PINS
    MX_GRID = [((c - 1.5) * MX_PITCH, (1.5 - r) * MX_PITCH) for r in range(4) for c in range(4)]
    MX_POCKET = 4 * MX_PITCH / 2 + MX_RIB_W / 2  # half-size of the 1.5 mm region
    KEY_Z = MX_Z_TOP + MX_STEM_TOP - MX_CROSS_H  # a seated cap's skirt bottom, at rest

    globals().update(locals())


def _check() -> None:
    assert ZPB_W / 2 < IN_X - joint_reach(WALL) - 4.0, "Zero's perfboard runs into the connector tails"
    assert ZERO_USB_GAP + WALL < 8.0, "the Zero's USB-C is too far in for most cable plugs"
    assert ZERO_USB_GAP > 0.3, "the Zero's USB-C hits the back wall"
    assert ZPB_W / 2 - PB_HOLE_INSET + PB_POST_D / 2 < IN_X - bc.BOSS, "perfboard posts hit the corner bosses"
    zero_top = USB_Z + USB_C[2] / 2
    if MODULE == "fader":
        board_back = FADER_CY + SP_BOARD_L / 2
        cap_back = FADER_CY + SP_TRAVEL / 2 + SP_CAP[1] / 2
        cap_front = FADER_CY - SP_TRAVEL / 2 - SP_CAP[1] / 2
        sp_low = SP_BOARD_TOP - SP_BOARD_T - SP_SCREW_HEAD
        enc_low = ENC_MOUNT_Z - bc.ENC_BODY[2] - ENC_LEGS
        assert FADER_CY - SP_BOARD_L / 2 > -IN_Y + 1.0, "slide-pot boards run into the front wall"
        assert COL_X + SP_BOARD_W / 2 < IN_X - bc.BOSS - 1.0, "slide-pot boards hit the corner bosses"
        assert ENC_Y - ENC_POCKET / 2 > board_back + 1.0, "encoders run into the fader boards"
        assert ENC_Y - bc.KNOB_D / 2 - cap_back > 8.0, "knobs too close to the fader caps"
        assert ENC_Y + bc.KNOB_D / 2 < CASE_D / 2 - 3.0, "knobs overhang the back"
        assert cap_front > -CASE_D / 2 + 4.0, "fader caps overhang the front"
        assert LED_X + LED_W / 2 < COL_X - SP_BODY_W / 2, "LED strip runs into the fader body"
        assert LED_X - LED_W / 2 > 1.0, "the two LED strips meet in the middle"
        assert SP_HOLE_DX / 2 - SP_STANDOFF / 2 > SP_BODY_W / 2 + 0.3, "standoffs run into the fader body"
        assert sp_low - zero_top > 3.0, f"fader boards too close to the Zero ({sp_low - zero_top:.1f} mm)"
        assert enc_low - (PB_TOP + 3.0) > 3.0, "encoder legs too close to the perfboard"
    else:
        under_keys = MX_Z_PINS - MX_WIRING
        assert under_keys - zero_top > 2.0, f"no room for the Zero under the switches ({under_keys - zero_top:.1f} mm)"
        assert MX_POCKET < IN_X - 1.0
        assert MX_PITCH - KEY_BASE >= 0.8, "keycaps rub on each other"
        assert KEY_CROSS_DEPTH >= MX_CROSS_H + 0.3, "the stem's cross bottoms out in the keycap"
        assert KEY_H - KEY_TOP_T > KEY_CROSS_DEPTH + 0.8, "the cross socket breaks through the keycap's top"
        assert KEY_Z - MX_TRAVEL - MX_Z_TOP > 3.0, "keycap skirts hit the top at the bottom of the press"
        assert KEY_STEM_D <= 5.6, "keycap stem too fat for the switch housing"
        assert (KEY_STEM_D - KEY_CROSS_L) / 2 >= 0.5, "stem wall round the cross tips too thin"


def use(module: str) -> None:
    if module not in MODULES:
        raise ValueError(f"module must be one of {list(MODULES)}, not {module!r}")
    globals().update(MODULE=module)
    _derive()
    _check()


use(MODULE)


# =============================================================================== shell
def _shell_body() -> tuple[Part, list, list]:
    outer = extrude(RectangleRounded(CASE_W, CASE_D, CORNER_R), CASE_H)
    outer = chamfer(outer.edges().group_by(Axis.Z)[-1], TOP_CHAMFER)
    cavity = extrude(RectangleRounded(2 * IN_X, 2 * IN_Y, max(CORNER_R - WALL, 0.5)), Z_IN)
    part = outer - cavity
    adds, cuts = [], []
    for (sx, sy), (bx, by) in zip(bc.CORNERS, BOSS_XY):
        adds.append(bc._corner_boss(sx, sy, IN_X, IN_Y))
        cuts.append(_cyl(bc.M3_TAP_D, bc.M3_TAP_DEPTH, at=(bx, by, PLATE_T - 0.01)))
    joint_features(CASE_W, WALL, adds, cuts, JOINT_Y)
    usb = Plane(origin=(ZERO_CX, IN_Y - 1.0, USB_Z), x_dir=(1, 0, 0), z_dir=(0, 1, 0))
    cuts.append(extrude(usb * RectangleRounded(*ZERO_USB_CUT, 2.0), amount=WALL + 2))
    return part, adds, cuts


def _fader_features(adds: list, cuts: list) -> None:
    for sx in (-1, 1):
        cx = sx * COL_X
        # fader: lever slot along y, and four standoffs hanging from the top for its board
        slot = Rot(0, 0, 90) * SlotCenterToCenter(SP_SLOT_L - SP_SLOT_W, SP_SLOT_W)
        cuts.append(Pos(cx, FADER_CY, Z_IN - 1.0) * extrude(slot, TOP_T + 2.0))
        for hx in (-1, 1):
            for hy in (-1, 1):
                x, y = cx + hx * SP_HOLE_DX / 2, FADER_CY + hy * SP_HOLE_DY / 2
                adds.append(_box(SP_STANDOFF, SP_STANDOFF, SP_STANDOFF_L + 0.5, at=(x, y, SP_BOARD_TOP)))
                cuts.append(_cyl(M25_TAP_D, SP_STANDOFF_L + 1.0, at=(x, y, SP_BOARD_TOP - 0.01)))
        # encoder: bushing hole, and the anti-rotation pocket for its body (as on the brain)
        cuts += bc.encoder_cuts(cx, ENC_Y, Z_IN)
        # LED strip recess
        if LED_SKIN > 0:
            cuts.append(_box(LED_W, LED_L, TOP_T - LED_SKIN + 1, at=(sx * LED_X, FADER_CY, Z_IN - 1)))


def _buttons_features(adds: list, cuts: list) -> None:
    # Thin the top to MX_PLATE_T over the switch grid, except along ribs between the switches.
    thin = TOP_T - MX_PLATE_T
    plate_under = MX_Z_TOP - MX_PLATE_T
    z_rib = plate_under - MX_RIB_H
    ribs = _union([_box(MX_RIB_W, 2 * MX_POCKET, MX_RIB_H + 0.01, at=(i * MX_PITCH, 0, z_rib)) for i in (-1, 0, 1)]
                  + [_box(2 * MX_POCKET, MX_RIB_W, MX_RIB_H + 0.01, at=(0, i * MX_PITCH, z_rib)) for i in (-1, 0, 1)])
    # and a frame round the thinned region, as deep as the ribs
    frame = _box(2 * MX_POCKET + 2 * MX_RIB_W, 2 * MX_POCKET + 2 * MX_RIB_W, Z_IN - z_rib + 0.01, at=(0, 0, z_rib)) \
        - _box(2 * MX_POCKET, 2 * MX_POCKET, Z_IN - z_rib + 2, at=(0, 0, z_rib - 1))
    adds.extend([ribs, frame])
    cuts.append(_box(2 * MX_POCKET, 2 * MX_POCKET, thin + 0.01, at=(0, 0, Z_IN - 0.01)) - ribs)
    for x, y in MX_GRID:
        cuts.append(_box(MX_CUT, MX_CUT, TOP_T + 2, at=(x, y, Z_IN - 1)))


def shell() -> Part:
    part, adds, cuts = _shell_body()
    (_fader_features if MODULE == "fader" else _buttons_features)(adds, cuts)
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
    posts, holes = perfboard_posts(ZPB_CX, ZPB_CY, ZPB_W, ZPB_L, PLATE_T)
    plate = _union([plate, *posts])
    for h in holes:
        plate = plate - h

    csk_h = (bc.M3_CSK_D - bc.M3_CLEAR_D) / 2
    for bx, by in BOSS_XY:
        plate = plate - _cyl(bc.M3_CLEAR_D, PLATE_T + 1, at=(bx, by, -0.5))
        plate = plate - Pos(bx, by, -0.01) * Cone(bc.M3_CSK_D / 2, bc.M3_CLEAR_D / 2, csk_h, align=(C, C, MIN))
    if bc.BUMPER_D > 0:
        for bx, by in BUMPER_XYS:
            plate = plate - _cyl(bc.BUMPER_D, bc.BUMPER_DEPTH + 0.01, at=(bx, by, -0.01))
    under = Plane(origin=(0, 0, 0), x_dir=(1, 0, 0), z_dir=(0, 0, -1))   # read from below
    plate = plate - _engrave(PLATE_LABEL_FOR[MODULE], under, 4.5, 0.5, Vector(0, 0, 1))
    plate.label = "base_plate"
    return plate


# =============================================================================== keycap
def key_cross(width: float = None, depth: float = KEY_CROSS_DEPTH, z0: float = 0.0) -> Part:
    """The cross socket for the switch's stem, from z0 upward (cut it out of a stem)."""
    w = KEY_CROSS_W if width is None else width
    return _union([_box(KEY_CROSS_L, w, depth, at=(0, 0, z0)), _box(w, KEY_CROSS_L, depth, at=(0, 0, z0))])


def keycap() -> Part:
    """Printed 1u MX keycap. Local origin: centre of the skirt's bottom edge, top face up.

    A hollow frustum with a round stem hanging from the inside of the top. The stem ends
    flush with the skirt, as on bought caps. Printed top face down, the sides lean out at
    ~20 deg and the stem grows straight up from the top, so nothing needs supports.
    """
    slope = (KEY_BASE - KEY_TOP) / 2 / KEY_H                 # run per unit of height, each side
    wall = KEY_WALL * (1 + slope ** 2) ** 0.5                # horizontal wall for KEY_WALL square to the side
    ceiling = KEY_H - KEY_TOP_T
    outer = loft([Plane.XY * RectangleRounded(KEY_BASE, KEY_BASE, KEY_R_BASE),
                  Plane.XY.offset(KEY_H) * RectangleRounded(KEY_TOP, KEY_TOP, KEY_R_TOP)])
    outer = chamfer(outer.edges().group_by(Axis.Z)[-1], KEY_EDGE)
    w0 = KEY_BASE - 2 * wall
    w1 = KEY_BASE - 2 * slope * ceiling - 2 * wall
    inner = loft([Plane.XY.offset(-0.01) * RectangleRounded(w0, w0, max(KEY_R_BASE - wall, 0.4)),
                  Plane.XY.offset(ceiling) * RectangleRounded(w1, w1, max(KEY_R_TOP - wall, 0.4))])
    cap = outer - inner
    stem = _cyl(KEY_STEM_D, ceiling + 0.02, at=(0, 0, 0))
    stem = chamfer(stem.edges().group_by(Axis.Z)[0], 0.3)   # lead-in onto the switch
    cap = cap + stem - key_cross(z0=-0.01)
    cap.label = "keycap"
    return cap


# =============================================================================== assembly / export
def _knob_at(sx: int) -> Part:
    """The brain's knob: same EC11, same top thickness, so the same height."""
    return Pos(sx * COL_X, ENC_Y, CASE_H + bc.KNOB_GAP) * bc.knob()


def printed_parts() -> dict[str, Part]:
    parts = {"shell": shell(), "base_plate": base_plate()}
    if MODULE == "fader":
        parts.update(knob_left=_knob_at(-1), knob_right=_knob_at(1))
    else:
        cap = keycap()
        parts["keycaps"] = Compound(children=[Pos(x, y, KEY_Z) * cap for x, y in MX_GRID])
    for name, p in parts.items():
        p.label = name
    return parts


def print_layout() -> dict[str, tuple[Part, int]]:
    out = {
        "shell": (Pos(0, 0, CASE_H) * Rot(180, 0, 0) * shell(), 1),   # top face on the bed
        "base_plate": (base_plate(), 1),                               # label side on the bed
    }
    if MODULE == "fader":
        out["knob"] = (Pos(0, 0, bc.KNOB_H) * Rot(180, 0, 0) * bc.knob(), 2)
    else:
        out["keycap"] = (Pos(0, 0, KEY_H) * Rot(180, 0, 0) * keycap(), 16)      # top face on the bed
    return out


# Shell and plate side by side, small parts behind them: the fader's knobs (about 190 x 160 mm)
# or the 16 keycaps in a 4 x 4 block (about 190 x 180 mm).
KEY_SPOTS = [(x, y) for y in (-33, -11, 11, 33) for x in (-33, -11, 11, 33)]
PRINT_SPOTS = {"shell": [(-50, 0)], "base_plate": [(50, 0)], "knob": [(36, 80), (64, 80)],
               "keycap": [(x, y + 91) for x, y in KEY_SPOTS]}


# =============================================================================== stand-ins
def slide_pot(sx: int, at_back: bool = True) -> Part:
    """Slide-pot module on its standoffs, lever and cap at the back end of the travel."""
    cx = sx * COL_X
    top = SP_BOARD_TOP
    body_top = top + SP_BODY_H
    y_lever = FADER_CY + (SP_TRAVEL / 2 if at_back else 0.0)
    hy = FADER_CY + SP_BOARD_L / 2 - SP_HEADER_Y
    edge = cx - SP_BOARD_W / 2
    parts = [
        _box(SP_BOARD_W, SP_BOARD_L, SP_BOARD_T, at=(cx, FADER_CY, top), align=(C, C, MAX)),
        _box(SP_BODY_W, SP_BODY_L, SP_BODY_H, at=(cx, FADER_CY, top)),
        _box(SP_LEVER_T, SP_LEVER_W, CAP_Z + SP_CAP[2] - 2.0 - body_top, at=(cx, y_lever, body_top)),
        _box(*SP_CAP, at=(cx, y_lever, CAP_Z)),
        _box(2.5, 4 * 2.54, 2.5, at=(edge, hy, top), align=(MIN, C, MIN)),               # header plastic
        _box(3.0, 4 * 2.54 - 1.0, 0.8, at=(edge, hy, top + 1.25), align=(MAX, C, C)),    # pins, cut short
        *[_cyl(4.5, SP_SCREW_HEAD, at=(cx + hx * SP_HOLE_DX / 2, FADER_CY + hy_ * SP_HOLE_DY / 2,
                                       top - SP_BOARD_T), align=(C, C, MAX))
          for hx in (-1, 1) for hy_ in (-1, 1)],                                        # screw heads
    ]
    return _union(parts)


def encoder(sx: int) -> Part:
    """Bare EC11 in its pocket, legs cut to ~5 mm with wires soldered on."""
    bw, bd, bh = bc.ENC_BODY
    cx = sx * COL_X
    parts = [
        _box(bw, bd, bh, at=(cx, ENC_Y, ENC_MOUNT_Z), align=(C, C, MAX)),
        _cyl(7.0, bc.ENC_BUSHING_L, at=(cx, ENC_Y, ENC_MOUNT_Z)),
        bc.encoder_shaft(cx, ENC_Y, ENC_MOUNT_Z + bc.ENC_BUSHING_L, bc.ENC_SHAFT_L - bc.ENC_BUSHING_L),
        bc.encoder_tab(cx, ENC_Y, ENC_MOUNT_Z),
        _box(10.0, 1.0, ENC_LEGS, at=(cx, ENC_Y - bd / 2 + 0.5, ENC_MOUNT_Z - bh), align=(C, C, MAX)),  # legs
        _box(10.0, 1.0, ENC_LEGS, at=(cx, ENC_Y + bd / 2 - 0.5, ENC_MOUNT_Z - bh), align=(C, C, MAX)),
    ]
    return _union(parts)


def encoder_nut(sx: int) -> Part:
    at = (sx * COL_X, ENC_Y, CASE_H)
    return _cyl(11.0, 2.5, at=at) - _cyl(7.0, 3.0, at=(at[0], at[1], CASE_H - 0.25))


def led_strip(sx: int) -> Part:
    return _box(10.0, 56.0, 1.6, at=(sx * LED_X, FADER_CY, Z_IN + TOP_T - LED_SKIN), align=(C, C, MAX))


def mx_switch(x: float, y: float) -> Part:
    top = MX_Z_TOP
    stem_base = top + MX_STEM_TOP - MX_CROSS_H
    parts = [
        _box(15.6, 15.6, 5.0, at=(x, y, top)),                                     # upper housing
        _cyl(5.0, stem_base - top - 5.0, at=(x, y, top + 5.0)),                    # slider, at rest
        _box(4.0, 1.17, MX_CROSS_H, at=(x, y, stem_base)),                         # the cross
        _box(1.31, 4.0, MX_CROSS_H, at=(x, y, stem_base)),
        _box(13.9, 13.9, MX_BELOW, at=(x, y, top - MX_PLATE_T), align=(C, C, MAX)),  # lower housing
        _box(1.2, 1.2, MX_PINS + MX_WIRING, at=(x - 3.81, y + 2.54, top - MX_PLATE_T - MX_BELOW), align=(C, C, MAX)),
        _box(1.2, 1.2, MX_PINS + MX_WIRING, at=(x + 2.54, y + 5.08, top - MX_PLATE_T - MX_BELOW), align=(C, C, MAX)),
        _cyl(MX_POST_D, MX_POST_L, at=(x, y, top - MX_PLATE_T - MX_BELOW), align=(C, C, MAX)),   # centre post
    ]
    return _union(parts)


def stand_ins() -> dict[str, Part]:
    d = {
        "perfboard": perfboard_dummy(ZPB_CX, ZPB_CY, ZPB_W, ZPB_L, PB_TOP),
        "zero": zero_dummy(ZERO_CX, ZERO_USB_END, PB_TOP),
        "conn_left": connector_dummy(-1, CASE_W, JOINT_Y),
        "conn_right": connector_dummy(1, CASE_W, JOINT_Y),
        "magnets": magnet_dummies(CASE_W, JOINT_Y),
    }
    if MODULE == "fader":
        for name, sx in (("left", -1), ("right", 1)):
            d[f"fader_{name}"] = slide_pot(sx)
            d[f"encoder_{name}"] = encoder(sx)
            d[f"nut_{name}"] = encoder_nut(sx)
            if LED_SKIN > 0:
                d[f"leds_{name}"] = led_strip(sx)
    else:
        d["switches"] = _union([mx_switch(x, y) for x, y in MX_GRID])
    for name, p in d.items():
        p.label = name
    return d


def summary() -> str:
    rows = [
        ("module", f"{MODULES[MODULE]} ({MODULE})"),
        ("case (w x d x h)", f"{CASE_W:g} x {CASE_D:g} x {CASE_H:g} mm"),
        ("joint centre", f"y {JOINT_Y:g} ({CASE_D / 2 - JOINT_Y:g} mm from the back edge, as on every case)"),
        ("Zero perfboard", f"{ZPB_W:g} x {ZPB_L:g}, y {ZPB_CY - ZPB_L / 2:.1f}..{ZPB_CY + ZPB_L / 2:.1f}, top at z {PB_TOP:.1f}"),
        ("USB-C opening centre z", f"{USB_Z:.1f}; the Zero's USB-C sits {ZERO_USB_GAP:.1f} inside the wall, "
                                   f"a plug body goes {ZERO_USB_GAP + WALL:.1f} into the opening"),
    ]
    if MODULE == "fader":
        cap_back = FADER_CY + SP_TRAVEL / 2 + SP_CAP[1] / 2
        rows += [
            ("channel strips at x", f"-{COL_X:g} / +{COL_X:g}"),
            ("fader slot", f"{SP_SLOT_W:g} x {SP_SLOT_L:g}, centre y {FADER_CY:g}"),
            ("fader board standoffs", f"{SP_STANDOFF_L:.1f} long; board top face at z {SP_BOARD_TOP:.1f}"),
            ("encoder y", f"{ENC_Y:g}; knob edge to the fader cap {ENC_Y - bc.KNOB_D / 2 - cap_back:.1f} mm"),
        ]
    else:
        rows += [
            ("switch plate", f"{MX_PLATE_T:g} mm, {MX_CUT:g} mm cut-outs at {MX_PITCH:g} mm"),
            ("switch pins end at z", f"{MX_Z_PINS:.1f} (wiring to ~{MX_Z_PINS - MX_WIRING:.1f})"),
            ("keycaps", f"{KEY_BASE:g} -> {KEY_TOP:g} x {KEY_H:g} mm, cross {KEY_CROSS_L:g} x {KEY_CROSS_W:g}; "
                        f"top at z {KEY_Z + KEY_H:.1f}, skirt {KEY_Z - MX_TRAVEL - MX_Z_TOP:.1f} above the "
                        f"top when pressed"),
        ]
    return "\n".join(f"  {k:<26} {v}" for k, v in rows)


EXPORTS = Path(__file__).parent / "exports"


def export_all() -> Path:
    out = EXPORTS / MODULE
    stl_dir = out / "stl"
    stl_dir.mkdir(parents=True, exist_ok=True)
    for old in stl_dir.glob("*.stl"):
        old.unlink()
    layout = print_layout()
    for name, (part, count) in layout.items():
        suffix = f"_x{count}" if count > 1 else ""
        export_stl(part, str(stl_dir / f"{MODULE}_{name}{suffix}.stl"), tolerance=0.01, angular_tolerance=0.1)
    mesher = Mesher()
    for name, (part, count) in layout.items():
        for i, (x, y) in enumerate(PRINT_SPOTS[name][:count]):
            placed = Pos(x, y, 0) * part
            placed.label = f"{name}_{i + 1}" if count > 1 else name
            mesher.add_shape(placed, linear_deflection=0.01, angular_deflection=0.1)
    mesher.write(str(out / f"{MODULE}_print_plate.3mf"))
    if MODULE == "buttons":
        # the 16 caps on their own, to print in another colour or with finer layers
        part, count = layout["keycap"]
        caps = Mesher()
        for i, (x, y) in enumerate(KEY_SPOTS[:count]):
            placed = Pos(x, y, 0) * part
            placed.label = f"keycap_{i + 1}"
            caps.add_shape(placed, linear_deflection=0.01, angular_deflection=0.1)
        caps.write(str(out / "buttons_keycaps_x16.3mf"))
    asm = Compound(label=f"cliqmod_{MODULE}", children=list(printed_parts().values()))
    export_step(asm, str(out / f"{MODULE}_assembly.step"))
    return out


if __name__ == "__main__":
    names = [a for a in sys.argv[1:] if not a.startswith("--")] or list(MODULES)
    for name in names:
        use(name)
        print(f"Cliqmod {MODULES[name]} module case")
        print(summary())
        print("  exported to", export_all().relative_to(Path(__file__).parent))
