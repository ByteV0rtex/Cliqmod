"""Collision check and preview renders for the brain enclosure.

    .venv/bin/python check_fit.py               # both versions: check + previews/<version>/*.png
    .venv/bin/python check_fit.py oled --check  # one version, check only

Looks for any overlap between printed parts and the stand-in parts from dummies.py,
prints the gaps that matter, and exits non-zero if anything collides.
"""
from __future__ import annotations

import itertools
import sys
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np
from build123d import Box, Part, Pos

import brain_case as bc
import dummies
from render import mesh, render

HERE = Path(__file__).parent
PREVIEWS = HERE / "previews"

COLORS = {
    "shell": (0.80, 0.82, 0.86), "base_plate": (0.56, 0.60, 0.67),
    "bracket_left": (0.96, 0.62, 0.25), "bracket_right": (0.96, 0.62, 0.25),
    "plunger_left": (0.90, 0.32, 0.30), "plunger_right": (0.90, 0.32, 0.30),
    "knob": (0.30, 0.30, 0.33),
    "breadboard": (0.97, 0.97, 0.93), "devkit": (0.16, 0.22, 0.48),
    "lcd": (0.22, 0.58, 0.32), "lcd_pins": (0.22, 0.58, 0.32),
    "oled": (0.22, 0.58, 0.32), "oled_pins": (0.22, 0.58, 0.32),
    "ky040": (0.22, 0.42, 0.85), "ky040_nut": (0.72, 0.72, 0.74),
    "switch_left": (0.12, 0.12, 0.12), "switch_right": (0.12, 0.12, 0.12),
}

# Gaps worth knowing about: (a, b, what it means). Pairs whose parts aren't in the
# current version are skipped.
CLEARANCES = [
    ("lcd", "devkit", "LCD backpack above the DevKit (no wires fit in here)"),
    ("lcd_pins", "shell", "LCD backpack pins (cut short) to the shell"),
    ("lcd", "ky040", "LCD to encoder board"),
    ("oled", "devkit", "OLED above the DevKit"),
    ("oled_pins", "devkit", "OLED's pins (cut short) above the DevKit's USB-C ports"),
    ("oled", "ky040", "OLED to encoder board"),
    ("ky040", "devkit", "encoder board above the DevKit"),
    ("ky040", "bracket_right", "encoder board to a button bracket"),
    ("switch_right", "breadboard", "button switch legs above the breadboard (flat wires go here)"),
    ("devkit", "shell", "DevKit to shell (USB-C ports sit in the back opening)"),
    ("breadboard", "shell", "breadboard to walls"),
    ("knob", "shell", "knob above the top surface"),
    ("knob", "ky040_nut", "knob to encoder nut"),
    ("plunger_right", "shell", "plunger flange below the top plate at rest"),
]


def _bbox_overlap(a, b, eps=1e-6) -> bool:
    A, B = a.bounding_box(), b.bounding_box()
    return (A.min.X < B.max.X - eps and B.min.X < A.max.X - eps and
            A.min.Y < B.max.Y - eps and B.min.Y < A.max.Y - eps and
            A.min.Z < B.max.Z - eps and B.min.Z < A.max.Z - eps)


def check(parts: dict[str, Part], dums: dict[str, Part]) -> int:
    named = {**parts, **dums}
    hits = []
    for a, b in itertools.combinations(named, 2):
        A, B = named[a], named[b]
        if not _bbox_overlap(A, B):
            continue
        common = A & B
        vol = common.volume if common is not None else 0.0
        if vol > 1e-3:
            bb = common.bounding_box()
            hits.append((a, b, vol, bb))
    print("Collisions:")
    if not hits:
        print("  none")
    for a, b, vol, bb in hits:
        if bb is None:
            continue
        print(f"  {a} x {b}: {vol:.2f} mm3 around "
              f"x {bb.min.X:.1f}..{bb.max.X:.1f}, y {bb.min.Y:.1f}..{bb.max.Y:.1f}, z {bb.min.Z:.1f}..{bb.max.Z:.1f}")
    print("Clearances:")
    for a, b, what in CLEARANCES:
        if a in named and b in named:
            print(f"  {named[a].distance_to(named[b]):6.2f} mm  {what}")
    usb_gap = bc.IN_Y - named["devkit"].bounding_box().max.Y
    print(f"  {usb_gap:6.2f} mm  USB-C ports to the inside of the back wall, which they pass "
          f"while the plate goes in")
    if usb_gap < 0.3:
        hits.append(("devkit", "shell (during assembly)", 0.0, None))
    return len(hits)


# ------------------------------------------------------------------------------ previews
def _items(named: dict[str, Part], cut_x=None, keep=None):
    out = []
    for name, part in named.items():
        if keep is not None and name not in keep:
            continue
        p = part
        if cut_x is not None:
            p = part & (Pos(cut_x - 500, 0, 0) * Box(1000, 1000, 1000))
            if p is None or p.volume < 1e-6:
                continue
        v, t = mesh(p)
        out.append((v, t, COLORS.get(name, (0.7, 0.7, 0.7)), cut_x) if cut_x is not None
                   else (v, t, COLORS.get(name, (0.7, 0.7, 0.7))))
    return out


def _save(images, titles, path: Path, suptitle: str, notes: str | None = None):
    n = len(images)
    w, h = images[0].size
    fig, axes = plt.subplots(1, n, figsize=(w / 100 * n, h / 100 + (0.9 if notes else 0.5)), dpi=100)
    axes = np.atleast_1d(axes)
    for ax, img, title in zip(axes, images, titles):
        ax.imshow(img)
        ax.set_title(title, fontsize=13)
        ax.axis("off")
    fig.suptitle(suptitle, fontsize=16, fontweight="bold")
    if notes:
        fig.text(0.5, 0.015, notes, ha="center", fontsize=11, color="#444")
    fig.tight_layout(rect=(0, 0.04 if notes else 0, 1, 0.97))
    fig.savefig(path, facecolor="white")
    plt.close(fig)
    print("  wrote", path.relative_to(HERE))


def previews(parts: dict[str, Part], dums: dict[str, Part]):
    out = PREVIEWS / bc.DISPLAY
    out.mkdir(parents=True, exist_ok=True)
    display = "LCD" if bc.DISPLAY == "lcd" else "OLED"
    everything = {**parts, **dums}
    outside = ["shell", "base_plate", "knob", "plunger_left", "plunger_right"]

    # 1. outside
    imgs = [render(_items(parts, keep=outside), az=-58, el=28, size=(900, 760)),
            render(_items(parts, keep=outside), az=125, el=24, size=(900, 760))]
    _save(imgs, ["front right", "back left (USB-C)"], out / "1_outside.png",
          f"Cliqmod brain prototype case, {display} version: "
          f"{bc.CASE_W:.0f} x {bc.CASE_D:.0f} x {bc.CASE_H:.0f} mm")

    # 2. sections
    img_a = render(_items(everything, cut_x=0.0), az=0, el=8, size=(1000, 720))
    img_b = render(_items(everything, cut_x=bc.BTN_X), az=0, el=8, size=(1000, 720))
    _save([img_a, img_b], ["cut through the encoder (x = 0), seen from the right",
                           f"cut through the right button (x = {bc.BTN_X:.0f})"],
          out / "2_sections.png", f"Sections with the stand-in parts ({display} version)",
          f"green {'LCD + backpack' if bc.DISPLAY == 'lcd' else 'OLED'}, blue KY-040 encoder, navy DevKit "
          "on the white breadboard, black 12x12 switch, orange bracket, red plunger. "
          "Back of the case is on the right.")

    # 3. inside the shell, upside down: what gets mounted before the base plate goes on
    top_side = ["shell", "lcd", "lcd_pins", "oled", "oled_pins", "ky040", "bracket_left",
                "bracket_right", "switch_left", "switch_right", "plunger_left", "plunger_right"]
    img = render(_items(everything, keep=top_side), az=-120, el=-62, size=(1000, 820))
    bottom = ["base_plate", "breadboard", "devkit"]
    img2 = render(_items(everything, keep=bottom), az=-58, el=40, size=(1000, 820))
    _save([img, img2], [f"top half from below: {display}, encoder, buttons", "base plate: breadboard + DevKit"],
          out / "3_assembly.png", f"What mounts where ({display} version)")

    # 4. print layout
    layout = bc.print_layout()
    spots = bc.PRINT_SPOTS
    color_of = {"shell": "shell", "base_plate": "base_plate", "button_bracket": "bracket_left",
                "plunger": "plunger_left", "knob": "knob"}
    items = []
    for name, (part, count) in layout.items():
        for x, y in spots[name][:count]:
            v, t = mesh(Pos(x, y, 0) * part)
            items.append((v, t, COLORS[color_of[name]]))
    img = render(items, az=-70, el=48, size=(1100, 800))
    _save([img], ["every part in its print orientation (shell prints upside down)"],
          out / "4_print_layout.png", f"Print plate ({display} version)")


def coupon_preview():
    import test_coupon
    c = test_coupon.coupon()
    v, t = mesh(c, tol=0.03)
    img = render([(v, t, (0.85, 0.80, 0.55))], az=-90, el=62, size=(1300, 1040), margin=0.03)
    img2 = render([(v, t, (0.85, 0.80, 0.55))], az=-60, el=35, size=(1300, 1040), margin=0.03)
    _save([img, img2], ["from the front", "angled"], PREVIEWS / "test_coupon.png", "Fit-test coupon (print first)")


if __name__ == "__main__":
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    only_check = "--check" in sys.argv
    n = 0
    for version in args or list(bc.CASE_H_FOR):
        bc.use(version)
        print(f"=== {version} version")
        print(bc.summary())
        parts, dums = bc.printed_parts(), dummies.all_dummies()
        n += check(parts, dums)
        if not only_check:
            print("Previews:")
            previews(parts, dums)
    if not only_check and not args:
        coupon_preview()
    sys.exit(1 if n else 0)
