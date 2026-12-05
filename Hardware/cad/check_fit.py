"""Collision check and preview renders for the brain and module enclosures.

    .venv/bin/python check_fit.py                         # everything: check + previews/<version>/*.png
    .venv/bin/python check_fit.py oled perfboard --check  # one brain version, check only
    .venv/bin/python check_fit.py modules                 # both modules ("fader" / "buttons" for one)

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
from build123d import Box, Part, Pos, Rot

import brain_case as bc
import dummies
from render import mesh, render
from shared import _box

HERE = Path(__file__).parent
PREVIEWS = HERE / "previews"

COLORS = {
    "shell": (0.80, 0.82, 0.86), "base_plate": (0.56, 0.60, 0.67),
    "bracket_left": (0.96, 0.62, 0.25), "bracket_right": (0.96, 0.62, 0.25),
    "plunger_left": (0.90, 0.32, 0.30), "plunger_right": (0.90, 0.32, 0.30),
    "knob": (0.30, 0.30, 0.33),
    "breadboard": (0.97, 0.97, 0.93), "devkit": (0.16, 0.22, 0.48),
    "perfboard": (0.86, 0.70, 0.36), "conn_left": (0.85, 0.68, 0.20), "conn_right": (0.85, 0.68, 0.20),
    "magnets": (0.62, 0.64, 0.70),
    "lcd": (0.22, 0.58, 0.32), "lcd_pins": (0.22, 0.58, 0.32),
    "oled": (0.22, 0.58, 0.32), "oled_pins": (0.22, 0.58, 0.32),
    "ky040": (0.22, 0.42, 0.85), "ky040_nut": (0.72, 0.72, 0.74),
    "switch_left": (0.12, 0.12, 0.12), "switch_right": (0.12, 0.12, 0.12),
    # modules
    "knob_left": (0.30, 0.30, 0.33), "knob_right": (0.30, 0.30, 0.33),
    "fader_left": (0.80, 0.16, 0.14), "fader_right": (0.80, 0.16, 0.14),
    "encoder_left": (0.22, 0.42, 0.85), "encoder_right": (0.22, 0.42, 0.85),
    "nut_left": (0.72, 0.72, 0.74), "nut_right": (0.72, 0.72, 0.74),
    "leds_left": (0.98, 0.98, 0.96), "leds_right": (0.98, 0.98, 0.96),
    "zero": (0.12, 0.12, 0.12), "switches": (0.20, 0.20, 0.22), "keycaps": (0.93, 0.93, 0.90),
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
    ("switch_right", "perfboard", "button switch legs above the perfboard"),
    ("devkit", "shell", "DevKit to shell (USB-C ports sit in the back opening)"),
    ("breadboard", "shell", "breadboard to walls"),
    ("perfboard", "shell", "perfboard to walls"),
    ("perfboard", "conn_right", "perfboard to the right connector's solder tails"),
    ("devkit", "lcd", "DevKit below the LCD backpack"),
    ("conn_left", "lcd", "left connector to the LCD"),
    ("knob", "shell", "knob above the top surface"),
    ("knob", "ky040_nut", "knob to encoder nut"),
    ("plunger_right", "shell", "plunger flange below the top plate at rest"),
]


def _bbox_overlap(a, b, eps=1e-6) -> bool:
    A, B = a.bounding_box(), b.bounding_box()
    return (A.min.X < B.max.X - eps and B.min.X < A.max.X - eps and
            A.min.Y < B.max.Y - eps and B.min.Y < A.max.Y - eps and
            A.min.Z < B.max.Z - eps and B.min.Z < A.max.Z - eps)


MODULE_CLEARANCES = {
    "fader": [
        ("fader_left", "encoder_left", "fader board to the encoder behind it"),
        ("fader_left", "leds_left", "LED strip to the fader body"),
        ("fader_right", "leds_right", "right fader's header pins to the LED strip"),
        ("fader_left", "conn_left", "left fader's header pins to the left connector"),
        ("knob_left", "fader_left", "knob to the fader cap (cap at the back end of its travel)"),
        ("knob_left", "nut_left", "knob to the encoder nut"),
        ("knob_left", "shell", "knob to the top"),
        ("encoder_right", "perfboard", "encoder legs to the Zero's perfboard"),
        ("perfboard", "fader_right", "Zero's perfboard to the faders"),
        ("zero", "fader_right", "Zero to the faders' screw heads"),
        ("zero", "shell", "Zero to the shell (USB-C in the back opening)"),
        ("perfboard", "conn_right", "perfboard to the right connector's solder tails"),
    ],
    "buttons": [
        ("switches", "zero", "switch pins + diodes above the Zero (wires go here)"),
        ("switches", "perfboard", "switch pins + diodes above the perfboard"),
        ("switches", "conn_left", "switches to the left connector"),
        ("keycaps", "shell", "keycaps above the top"),
        ("zero", "shell", "Zero to the shell (USB-C in the back opening)"),
        ("perfboard", "conn_right", "perfboard to the right connector's solder tails"),
    ],
}


def check(parts: dict[str, Part], dums: dict[str, Part], clearances=None, usb=("devkit", None)) -> int:
    """usb: (stand-in whose back end must pass the back wall, inside of the back wall)."""
    clearances = CLEARANCES if clearances is None else clearances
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
    for a, b, what in clearances:
        if a in named and b in named:
            print(f"  {named[a].distance_to(named[b]):6.2f} mm  {what}")
    usb_part, wall_y = usb
    usb_gap = (bc.IN_Y if wall_y is None else wall_y) - named[usb_part].bounding_box().max.Y
    print(f"  {usb_gap:6.2f} mm  USB-C to the inside of the back wall, which it passes "
          f"while the plate goes in")
    if usb_gap < 0.3:
        hits.append((usb_part, "shell (during assembly)", 0.0, None))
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
    out = PREVIEWS / bc.VERSION
    out.mkdir(parents=True, exist_ok=True)
    display = "LCD" if bc.DISPLAY == "lcd" else "OLED"
    version = f"{display}, {bc.BOARD}"
    everything = {**parts, **dums}
    outside = ["shell", "base_plate", "knob", "plunger_left", "plunger_right", "conn_left", "conn_right",
               "magnets"]

    # 1. outside
    imgs = [render(_items(everything, keep=outside), az=-58, el=28, size=(900, 760)),
            render(_items(everything, keep=outside), az=125, el=24, size=(900, 760))]
    _save(imgs, ["front right", "back left (USB-C)"], out / "1_outside.png",
          f"Cliqmod brain prototype case, {version} version: "
          f"{bc.CASE_W:g} x {bc.CASE_D:g} x {bc.CASE_H:g} mm")

    # 2. sections
    img_a = render(_items(everything, cut_x=0.0), az=0, el=8, size=(1000, 720))
    img_b = render(_items(everything, cut_x=bc.BTN_X), az=0, el=8, size=(1000, 720))
    _save([img_a, img_b], ["cut through the encoder (x = 0), seen from the right",
                           f"cut through the right button (x = {bc.BTN_X:.0f})"],
          out / "2_sections.png", f"Sections with the stand-in parts ({version} version)",
          f"green {'LCD + backpack' if bc.DISPLAY == 'lcd' else 'OLED'}, blue encoder, navy DevKit "
          + ("on the white breadboard" if bc.BOARD == "breadboard" else "on the tan perfboard, gold connectors")
          + ", black 12x12 switch, orange bracket, red plunger. Back of the case is on the right.")

    # 3. inside the shell, upside down: what gets mounted before the base plate goes on
    top_side = ["shell", "lcd", "lcd_pins", "oled", "oled_pins", "ky040", "bracket_left",
                "bracket_right", "switch_left", "switch_right", "plunger_left", "plunger_right"]
    img = render(_items(everything, keep=top_side), az=-120, el=-62, size=(1000, 820))
    bottom = ["base_plate", "breadboard", "perfboard", "devkit"]
    img2 = render(_items(everything, keep=bottom), az=-58, el=40, size=(1000, 820))
    _save([img, img2], [f"top half from below: {display}, encoder, buttons", f"base plate: {bc.BOARD} + DevKit"],
          out / "3_assembly.png", f"What mounts where ({version} version)")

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
          out / "4_print_layout.png", f"Print plate ({version} version)")


def module_previews(mc, parts: dict[str, Part], dums: dict[str, Part]):
    out = PREVIEWS / mc.MODULE
    out.mkdir(parents=True, exist_ok=True)
    title = mc.MODULES[mc.MODULE]
    everything = {**parts, **dums}
    fader = mc.MODULE == "fader"
    size = (1000, 760) if fader else (900, 700)

    # 1. outside
    hidden = {"perfboard", "zero"}
    outside = [n for n in everything if n not in hidden]
    imgs = [render(_items(everything, keep=outside), az=-58, el=24, size=size),
            render(_items(everything, keep=outside), az=125, el=24, size=size)]
    _save(imgs, ["front right", "back left (USB-C)"], out / "1_outside.png",
          f"Cliqmod {title} prototype case: {mc.CASE_W:g} x {mc.CASE_D:g} x {mc.CASE_H:g} mm")

    # 2. sections
    if fader:
        cuts = [(-mc.COL_X, f"cut through the left channel strip (x = -{mc.COL_X:g})"),
                (-mc.LED_X, f"cut through the left LED strip (x = -{mc.LED_X:g})")]
        notes = ("red slide-pot module on its standoffs, blue EC11 encoder, white LED strip in its recess, "
                 "black RP2040-Zero on the tan perfboard. Front of the case (where you sit) is on the left.")
    else:
        cuts = [(-mc.MX_PITCH / 2, f"cut through a switch column (x = -{mc.MX_PITCH / 2:.2f})"),
                (0.0, "cut through the Zero (x = 0)")]
        notes = ("MX switches in the 1.5 mm plate, pins and diodes below; black RP2040-Zero on the tan "
                 "perfboard; gold connector. Front of the case is on the left.")
    imgs = [render(_items(everything, cut_x=x), az=0, el=8, size=(1100, 560) if fader else (1000, 620))
            for x, _ in cuts]
    _save(imgs, [t for _, t in cuts], out / "2_sections.png", f"Sections with the stand-in parts ({title})", notes)

    # 3. what mounts where
    if fader:
        top_side = ["shell", "fader_left", "fader_right", "encoder_left", "encoder_right", "leds_left", "leds_right",
                    "conn_left", "conn_right", "magnets"]
        img = render(_items(everything, keep=top_side), az=-120, el=-62, size=(1000, 900))
        label = "inside the shell from below: faders, encoders, LED strips"
    else:
        top_side = ["shell", "switches", "conn_left", "conn_right", "magnets"]
        img = render(_items(everything, keep=top_side), az=-120, el=-62, size=(1000, 820))
        label = "inside the shell from below: switch plate, ribs, connectors"
    bottom = ["base_plate", "perfboard", "zero"]
    img2 = render(_items(everything, keep=bottom), az=-58, el=40, size=img.size)
    _save([img, img2], [label, "base plate: perfboard + RP2040-Zero"], out / "3_assembly.png",
          f"What mounts where ({title})")

    # 4. print layout
    items = []
    color_of = {"shell": "shell", "base_plate": "base_plate", "knob": "knob", "keycap": "keycaps"}
    for name, (part, count) in mc.print_layout().items():
        for x, y in mc.PRINT_SPOTS[name][:count]:
            v, t = mesh(Pos(x, y, 0) * part)
            items.append((v, t, COLORS[color_of[name]]))
    img = render(items, az=-70, el=48, size=(1100, 800))
    _save([img], ["every part in its print orientation (shell prints upside down)"],
          out / "4_print_layout.png", f"Print plate ({title})")

    # 5. one keycap, close up
    if not fader:
        cap = mc.keycap()
        x, y = mc.MX_GRID[0]
        seated = {"keycaps": Pos(0, 0, mc.KEY_Z) * cap, "switches": Pos(-x, -y, 0) * mc.mx_switch(x, y)}
        lo = mc.MX_Z_TOP - 3.0
        plate = {"shell": _box(30.0, 30.0, mc.MX_PLATE_T, at=(0, 0, mc.MX_Z_TOP - mc.MX_PLATE_T))
                 - _box(mc.MX_CUT, mc.MX_CUT, 5.0, at=(0, 0, lo))}
        scene = {**plate, **seated}
        img_a = render(_items(scene, cut_x=0.0), az=0, el=6, size=(700, 620))
        img_b = render(_items({"keycaps": cap}), az=-60, el=-55, size=(700, 620))
        printed = Pos(0, 0, mc.KEY_H) * Rot(180, 0, 0) * cap
        img_c = render(_items({"keycaps": printed}), az=-60, el=40, size=(700, 620))
        _save([img_a, img_b, img_c],
              ["section: cross in the socket, stem on the slider", "from below: stem and cross socket",
               "print orientation: top face on the bed"],
              out / "5_keycap.png", f"Printed keycap: {mc.KEY_BASE:g} mm 1u, {mc.KEY_H:g} mm tall, flat top",
              f"Cross socket {mc.KEY_CROSS_L:g} x {mc.KEY_CROSS_W:g} mm (KEY_CROSS_W, from the KEY row of the "
              f"test coupon). No supports: the sides lean out ~20 deg and the stem grows straight up.")


def run_modules(names: list[str], only_check: bool) -> int:
    import module_case as mc
    n = 0
    for name in names:
        mc.use(name)
        print(f"=== {name} module")
        print(mc.summary())
        parts, dums = mc.printed_parts(), mc.stand_ins()
        n += check(parts, dums, MODULE_CLEARANCES[name], usb=("zero", mc.IN_Y))
        if not only_check:
            print("Previews:")
            module_previews(mc, parts, dums)
    return n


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
    module_names = ["fader", "buttons"]
    wanted = [a for a in args if a in module_names] or (module_names if "modules" in args or not args else [])
    brain_args = [a for a in args if a not in module_names and a != "modules"]
    n = run_modules(wanted, only_check) if wanted else 0
    brain_versions = bc.versions(brain_args) if brain_args or not args else []
    for display, board in brain_versions:
        bc.use(display, board)
        print(f"=== {bc.VERSION} version")
        print(bc.summary())
        parts, dums = bc.printed_parts(), dummies.all_dummies()
        n += check(parts, dums)
        if not only_check:
            print("Previews:")
            previews(parts, dums)
    if not only_check and not args:
        coupon_preview()
    sys.exit(1 if n else 0)
