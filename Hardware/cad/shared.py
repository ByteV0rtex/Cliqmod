"""Shared by every Cliqmod case: small helpers, the side-face joint (magnetic pogo
connector + magnets), and the perfboard / RP2040-Zero mounts.

The joint has to be identical on every case, so any module can snap onto any other:
the connector and the magnets sit at fixed positions measured from the desk and from
the BACK edge (JOINT_FROM_BACK), whatever the case's height or depth. Back edges line
up, so the USB cables leave in one line; a deeper case (the Knob + Slider) reaches
further toward you.

Side faces, seen from the front of the case:
  right face (+x): connector MALE (spring pins), magnets north pole facing out
  left face  (-x): connector FEMALE (flat pads), magnets south pole facing out
So a right face always attracts a left face, and two right faces repel: a module can't
be snapped on the wrong way round.

Values marked MEASURE are typical sizes: check your parts with calipers. COUPON values
have a row of sizes on test_coupon.py; they read Coupon once tested.
"""
from __future__ import annotations

from build123d import *

C, MIN, MAX = Align.CENTER, Align.MIN, Align.MAX

# =============================================================================== joint
# 7-pin 2.54 mm magnetic pogo connector pair (male + female), straight version: the
# solder tails leave the back of the housing. Its own magnets only align the pair.
CONN_Z = 12.5          # connector centre above the desk, on every case
JOINT_FROM_BACK = 45.0 # connector centre to the back edge: the middle of a 90 mm-deep side
CONN_L = 28.0          # Measured. Housing length (front to back on the case), magnets included
CONN_H = 4.3           # Measured. Housing height
CONN_DEPTH = {"male": 3.8, "female": 3.8}   # Measured. Housing face to its back face,
                       # without the spring pins or the solder tails
CONN_PIN_PROUD = 0.75  # Measured (0.7-0.8). Spring pins beyond the male's face (stand-in part only)
CONN_TAILS = 4.0       # solder tails behind the housing, wires soldered on (stand-in only)
CONN_TAIL_SPAN = 15.7  # Measured. Outside of the first solder tail to the outside of the last
CONN_FIT = 0.15        # per side. The housing is glued into its pocket.
CONN_SHOULDER = 1.2    # ledge behind the pocket that the housing sits against, so its
                       # face ends up flush with the outside of the wall
CONN_TAIL_WIN = (21.0, 3.2)   # window through the shoulder for the tails and wires
CONN_BOSS_WALL = 2.0   # plastic round the pocket

# Pull magnets: 6 x 2 mm discs, 4 per side face, pressed (or glued) in from outside.
MAGNET_D = 6.2         # Coupon
MAGNET_DEPTH = 2.1
MAGNET_PAD = 1.6       # pads on the inside, so a pocket leaves 1.9 mm of wall
MAGNET_PAD_D = MAGNET_D + 5.0
MAGNET_YZ = ((-30.0, 9.0), (-30.0, 21.0), (30.0, 9.0), (30.0, 21.0))   # (y, z) from the joint centre

# =============================================================================== boards
# Perfboard (2.54 mm grid) on four posts; M2 screws through its corner holes.
PB_POST_H = 3.0        # room under the board for solder joints and wire ends
PB_POST_D = 5.5
PB_HOLE_INSET = 2.5    # MEASURE. Corner-hole centres from the board edges (the modules' 4 x 6
                       # boards; the brain's 6 x 8 board has its own, measured)
PB_T = 1.6
M2_TAP_D = 2.0         # Coupon: 1.5-1.7 too tight, 2.0 holds. M2 screw cuts its own thread

# Waveshare RP2040-Zero on two 9-pin male headers soldered into the perfboard.
ZERO_L, ZERO_W = 23.5, 18.0   # along its USB axis, across
ZERO_T = 1.0           # MEASURE. PCB thickness
ZERO_ROWS = 15.24      # its two long-edge pin rows, centre to centre (0.6")
HEADER_PLASTIC = 2.5   # male-header spacer between the perfboard and the Zero
USB_C = (8.94, 7.35, 3.26)    # receptacle: width, length, height
ZERO_USB_OVERHANG = 0.6       # MEASURE. USB-C shell beyond the board edge
ZERO_USB_CUT = (13.0, 8.0)    # opening in the back wall: clears a typical plug overmold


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


def wall_block(axis: str, wall: float, into: int, depth: float,
               a0: float, a1: float, z0: float, z1: float) -> Part:
    """A block on the inside of a wall, with its top tapered back into the wall at 45 deg.
    The cases print upside down, so that face would otherwise be a flat overhang.

    axis  "x": a side wall (the block grows along x); "y": the front or back wall
    wall  the wall's inside face (x or y coordinate)
    into  +1 or -1: the direction from the wall into the case
    depth how far the block stands off the wall
    a0-a1 its extent along the wall (y for a side wall, x for front / back)
    z0-z1 its height, before the taper"""
    uw = wall - into * 0.8                 # 0.8 mm into the wall, so they fuse
    ui = wall + into * depth
    profile = Polygon((uw, z0), (ui, z0), (ui, z1), (uw, z1 + depth + 0.8), align=None)
    if axis == "x":
        plane = Plane(origin=(0, a0, 0), x_dir=(1, 0, 0), z_dir=(0, -1, 0))   # sketch y = +z
        direction = Vector(0, 1, 0)
    else:
        plane = Plane(origin=(a0, 0, 0), x_dir=(0, 1, 0), z_dir=(1, 0, 0))    # sketch y = +z
        direction = Vector(1, 0, 0)
    return extrude(plane * profile, amount=a1 - a0, dir=direction)


def _side_plane(sx: int, x: float, y: float, z: float) -> Plane:
    """Plane on a side wall at (x, y, z), its normal pointing into the case."""
    return Plane(origin=(x, y, z), x_dir=(0, 1, 0), z_dir=(-sx, 0, 0))


# =============================================================================== joint
def joint_y(case_d: float) -> float:
    """y of the joint centre on a case case_d deep whose footprint is centred on y = 0."""
    return case_d / 2 - JOINT_FROM_BACK


def joint_features(case_w: float, wall: float, adds: list, cuts: list, y0: float = 0.0) -> None:
    """Connector pocket and four magnet pockets in both side walls, centred on y = y0."""
    x_out = case_w / 2
    x_in = x_out - wall
    pw, ph = CONN_L + 2 * CONN_FIT, CONN_H + 2 * CONN_FIT
    bw, bh = pw + 2 * CONN_BOSS_WALL, ph + 2 * CONN_BOSS_WALL
    for sx in (-1, 1):
        depth = CONN_DEPTH["male" if sx > 0 else "female"]
        adds.append(wall_block("x", sx * x_in, -sx, depth + CONN_SHOULDER - wall,
                               y0 - bw / 2, y0 + bw / 2, CONN_Z - bh / 2, CONN_Z + bh / 2))
        outside = _side_plane(sx, sx * (x_out + 0.01), y0, CONN_Z)
        cuts.append(extrude(outside * Rectangle(pw, ph), amount=depth + 0.01))
        cuts.append(extrude(outside * Rectangle(*CONN_TAIL_WIN), amount=depth + CONN_SHOULDER + 1.0))

        for y, z in MAGNET_YZ:
            adds.append(extrude(_side_plane(sx, sx * (x_in + 0.5), y0 + y, z) * Circle(MAGNET_PAD_D / 2),
                                amount=MAGNET_PAD + 0.5))
            cuts.append(extrude(_side_plane(sx, sx * (x_out + 0.01), y0 + y, z) * Circle(MAGNET_D / 2),
                                amount=MAGNET_DEPTH + 0.01))


def joint_reach(wall: float) -> float:
    """How far the connector bosses reach in from the inside of a side wall,
    not counting the solder tails."""
    return max(CONN_DEPTH.values()) + CONN_SHOULDER - wall


def connector_dummy(sx: int, case_w: float, y0: float = 0.0) -> Part:
    """A connector half glued in its pocket: housing, solder tails, and the male's pins."""
    depth = CONN_DEPTH["male" if sx > 0 else "female"]
    x_out = case_w / 2
    parts = [
        _box(depth, CONN_L, CONN_H, at=(sx * (x_out - depth / 2), y0, CONN_Z - CONN_H / 2)),
        _box(CONN_TAILS, CONN_TAIL_SPAN, 1.0, at=(sx * (x_out - depth - CONN_TAILS / 2), y0, CONN_Z - 0.5)),
    ]
    if sx > 0:
        parts.append(_box(CONN_PIN_PROUD, 7 * 2.54, 1.0, at=(x_out + CONN_PIN_PROUD / 2, y0, CONN_Z - 0.5)))
    return _union(parts)


def magnet_dummies(case_w: float, y0: float = 0.0) -> Part:
    return _union([extrude(_side_plane(sx, sx * case_w / 2, y0 + y, z) * Circle(3.0), amount=2.0)
                   for sx in (-1, 1) for y, z in MAGNET_YZ])


# =============================================================================== perfboard
def perfboard_posts(cx: float, cy: float, w: float, l: float, z0: float,
                    inset: float = PB_HOLE_INSET) -> tuple[list, list]:
    """Four posts under a w (x) by l (y) perfboard centred at (cx, cy), standing on z0, under
    its corner holes, inset from the edges. Returns (adds, cuts)."""
    adds, cuts = [], []
    for sx in (-1, 1):
        for sy in (-1, 1):
            x = cx + sx * (w / 2 - inset)
            y = cy + sy * (l / 2 - inset)
            adds.append(_cyl(PB_POST_D, PB_POST_H + 0.01, at=(x, y, z0 - 0.01)))
            cuts.append(_cyl(M2_TAP_D, PB_POST_H + 1.0, at=(x, y, z0 + 0.5)))
    return adds, cuts


def perfboard_dummy(cx, cy, w, l, z_top, t: float = PB_T) -> Part:
    """The board, t thick, plus a thin layer of solder joints underneath (clear of the posts)."""
    return _union([_box(w, l, t, at=(cx, cy, z_top - t)),
                   _box(w - 12, l - 12, 1.2, at=(cx, cy, z_top - t), align=(C, C, MAX))])


def zero_dummy(cx: float, y_usb_end: float, pb_top: float) -> Part:
    """RP2040-Zero on its headers, USB-C toward +y ending at y_usb_end."""
    z0 = pb_top + HEADER_PLASTIC
    cy = y_usb_end - ZERO_USB_OVERHANG - ZERO_L / 2
    parts = [
        _box(ZERO_W, ZERO_L, ZERO_T, at=(cx, cy, z0)),
        _box(USB_C[0], USB_C[1], USB_C[2], at=(cx, y_usb_end - USB_C[1] / 2, z0 + ZERO_T)),
        _box(12.0, 12.0, 1.6, at=(cx, cy - 3.0, z0 + ZERO_T)),          # chip, buttons, LED
        *[_box(2.54, 9 * 2.54, HEADER_PLASTIC, at=(cx + s * ZERO_ROWS / 2, cy, pb_top)) for s in (-1, 1)],
    ]
    return _union(parts)


def zero_usb_z(pb_top: float) -> float:
    """Height of the Zero's USB-C centre line, for a perfboard whose top face is pb_top."""
    return pb_top + HEADER_PLASTIC + ZERO_T + USB_C[2] / 2
