"""Fit-test coupon: print this before any of the cases.

    .venv/bin/python test_coupon.py       # writes exports/test_coupon.stl and .3mf

Every hole that matters for the brain is printed here in several sizes, with its size
engraved next to it. Try the real part in each one and copy the best size into the
matching COUPON parameter: brain_case.py, or module_case.py for MX and KEY.

  EC11 7.0-7.8       ENC_HOLE_D     the encoder's M7 bushing should slide in without play
  BTN 9.4-9.8        BTN_HOLE_D     a printed plunger cap (9.0) should drop through freely
  M3 3.2 / 3.4       M3_CLEAR_D     M3 screw passes through; countersink for flat heads
  SW 12.1-12.5       SW_POCKET      the 12 x 12 switch body drops in and stays put
  MAG 6.0-6.4        MAGNET_D       6 x 2 mm magnet presses in (glue optional)
  M2 1.5-1.7         M2_TAP_D       M2 screw self-taps firmly (OLED version)
  M2.5 2.0-2.2       M25_TAP_D      M2.5 screw self-taps firmly without splitting the boss
  M3 2.5-2.7         M3_TAP_D       same for M3
  KNOB 5.7-6.1       KNOB_KNURL_D   knurled encoder shaft: push it in up to the threaded part. It
                                    should take a firm push, and turning the coupon like a knob
                                    should click the encoder, not slip on the shaft
  MX 13.9-14.2       MX_CUT         MX switch clips into the 1.5 mm section and doesn't wobble
  KEY 1.30-1.45      KEY_CROSS_W    keycap stem: push a switch's stem in. It should take a firm
                                    push, not wobble or drop off, and still pull off by hand

The plate is 2.4 mm thick, the same as the case walls and top.
"""
from __future__ import annotations

from pathlib import Path

from build123d import *

from brain_case import _box, _cyl, _engrave, C, MAX
import module_case as mc

W, D, T = 130.0, 114.0, 2.4
FONT = 3.4
LABEL_DEPTH = 0.4
PAD = 0.8                  # raised pads where a pocket needs more depth than 2.4 mm


def coupon() -> Part:
    adds, cuts = [], []
    top = Plane.XY.offset(T)

    def label(text, x, y, z=T):
        cuts.append(_engrave(text, Plane.XY.offset(z) * Pos(x, y), FONT, LABEL_DEPTH, Vector(0, 0, -1)))

    # Row 1: EC11 bushing, plunger cap, M3 clearance with countersink
    y = 38.0
    for i, d in enumerate((7.0, 7.2, 7.4, 7.6, 7.8)):
        x = -55 + 11 * i
        cuts.append(_cyl(d, T + 2, at=(x, y, -1)))
        label(f"{d:.1f}", x, y - 7.5)
    label("EC11", -33, y + 7.5)
    for i, d in enumerate((9.4, 9.6, 9.8)):
        x = 4 + 13 * i
        cuts.append(_cyl(d, T + 2, at=(x, y, -1)))
        label(f"{d:.1f}", x, y - 8.5)
    label("BTN", 17, y + 8.5)
    for i, d in enumerate((3.2, 3.4)):
        x = 46 + 11 * i
        cuts.append(_cyl(d, T + 2, at=(x, y, -1)))
        cuts.append(Pos(x, y, T + 0.01) * Cone(d / 2, 6.6 / 2, (6.6 - d) / 2, align=(C, C, MAX)))
        label(f"{d:.1f}", x, y - 7.5)
    label("M3", 51.5, y + 7.5)

    # Row 2: tactile-switch pockets and magnet pockets, on raised pads
    y = 14.0
    for i, s in enumerate((12.1, 12.3, 12.5)):
        x = -52 + 19 * i
        adds.append(_box(16.5, 16.5, PAD, at=(x, y, T - 0.01)))
        cuts.append(_box(s, s, 2.0 + 0.01, at=(x, y, T + PAD - 2.0)))
        label(f"{s:.1f}", x, y - 11.0)
    label("SW", -33, y + 11.0)
    for i, d in enumerate((6.0, 6.1, 6.2, 6.3, 6.4)):
        x = 6 + 13 * i
        adds.append(_cyl(d + 4.4, PAD, at=(x, y, T - 0.01)))
        cuts.append(_cyl(d, 2.2 + 0.01, at=(x, y, T + PAD - 2.2)))
        label(f"{d:.1f}", x, y - 8.5)
    label("MAG", 32, y + 8.5)

    # Row 3: 8 mm bosses for self-tapping screws, then the knob's bore for a knurled shaft
    # (blind, as deep as in the knob, on thicker bosses so the press fit can't split them)
    y = -12.0
    holes = [("M2", 1.5), ("M2", 1.6), ("M2", 1.7),
             ("M2.5", 2.0), ("M2.5", 2.1), ("M2.5", 2.2),
             ("M3", 2.5), ("M3", 2.6), ("M3", 2.7)]
    pitch = 10.0
    xs = [-57.0 + pitch * i for i in range(len(holes))]
    for x, (kind, d) in zip(xs, holes):
        adds.append(_cyl(8.0, 8.0, at=(x, y, T - 0.01)))
        cuts.append(_cyl(d, 8.0 + 0.01, at=(x, y, T + 0.6)))
        label(f"{d:.1f}", x, y - 8.0)
    for text, i in (("M2 tap", 1), ("M2.5 tap", 4), ("M3 tap", 7)):
        label(text, xs[0] + pitch * i, y - 13.0)
    kxs = [35.0 + 11.0 * i for i in range(3)]
    for x, d in zip(kxs, (5.7, 5.9, 6.1)):
        adds.append(_cyl(10.0, 8.0, at=(x, y, T - 0.01)))
        cuts.append(_cyl(d, 8.0 + 0.01, at=(x, y, T + 0.6)))
        label(f"{d:.1f}", x, y - 9.0)
    label("KNOB", kxs[1], y - 13.0)

    # Row 4: MX switch cutouts in a 1.5 mm section (pocket from the top, so no bridging)
    y = -37.0
    for i, s in enumerate((13.9, 14.0, 14.1, 14.2)):
        x = -50 + 19.05 * i
        cuts.append(_box(18.4, 18.4, T, at=(x, y, 1.5)))
        cuts.append(_box(s, s, T + 2, at=(x, y, -1)))
        label(f"{s:.1f}", x, y - 11.6)
    label("MX", -21.4, y - 16.5)

    # Row 4, right: keycap stems, printed the way the keycap prints (socket opening up).
    # The 5.5 mm stem stands on a collar so it doesn't snap off the plate.
    for i, w in enumerate((1.30, 1.35, 1.40, 1.45)):
        x, ys = 24.0 + 10.0 * i, y + 5.0
        stem_h = mc.KEY_CROSS_DEPTH + 0.6
        adds.append(_cyl(8.0, 1.0, at=(x, ys, T - 0.01)))
        adds.append(_cyl(mc.KEY_STEM_D, stem_h, at=(x, ys, T + 1.0 - 0.01)))
        cuts.append(mc.key_cross(w, mc.KEY_CROSS_DEPTH + 0.01, z0=T + 1.0 + stem_h - mc.KEY_CROSS_DEPTH)
                    .moved(Location((x, ys, 0))))
        label(f"{w:.2f}", x, y - 3.0)
    label("KEY", 39.0, y - 10.5)
    label("cliqmod fit test v3", 39.0, y - 16.5)

    part = _box(W, D, T)
    part = fillet(part.edges().filter_by(Axis.Z), 4.0)
    part = chamfer(part.edges().group_by(Axis.Z)[0], 0.4)
    for a in adds:
        part = part + a
    for cut in cuts:
        part = part - cut
    part.label = "test_coupon"
    return part


if __name__ == "__main__":
    out = Path(__file__).parent / "exports"
    out.mkdir(parents=True, exist_ok=True)
    c = coupon()
    bb = c.bounding_box()
    print(f"test coupon {bb.size.X:.0f} x {bb.size.Y:.0f} x {bb.size.Z:.1f} mm, valid={c.is_valid}, "
          f"{c.volume / 1000:.1f} cm3")
    export_stl(c, str(out / "test_coupon.stl"), tolerance=0.02, angular_tolerance=0.2)
    m = Mesher()
    m.add_shape(c, linear_deflection=0.02, angular_deflection=0.2)
    m.write(str(out / "test_coupon.3mf"))
    print("exported to", out)
