#!/usr/bin/env python3
"""Draws the stage-2 perfboard wiring diagrams as plain SVG files (no dependencies).

    python3 make_wiring.py

writes brain-perfboard.svg, knob-slider-perfboard.svg and button-matrix-perfboard.svg here.

Every board is drawn to scale from the top (the parts side), with the back edge of the
case (where the USB cable leaves) at the top. Holes are named by column and row, counted
from the top-left hole: "C12 R4" is the 13th column, 5th row. The Hardware/cad cases
place the perfboards and connectors the same way.
"""
from __future__ import annotations

from contextlib import contextmanager
from pathlib import Path

HERE = Path(__file__).parent

# Wire colours, shared by all three diagrams (and the Pico simulator diagram)
V5, V33, GND = "#b5179e", "#d62828", "#222222"
SDA, SCL, INT, ADDR, RGB = "#1f6fd1", "#e08a00", "#2a9d3c", "#8a3fd1", "#9a9a9a"
ENC_A, ENC_B, ENC_SW = "#0096c7", "#00b4a0", "#5e60ce"
FADER, LED = "#6a994e", "#ff006e"
ROW, COL = "#9c6644", "#3a86ff"
DISP = "#0f766e"


def esc(t: str) -> str:
    return t.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")


LAYERS = ("board", "bottom", "main", "parts", "labels")   # drawn in this order


class SVG:
    """Plain SVG writer. Everything goes on a layer, so bottom-side wires end up under the
    parts and the hole labels on top of everything, whatever order they're added in."""

    def __init__(self, w: int, h: int):
        self.w, self.h = w, h
        self.layers = {k: [] for k in LAYERS}
        self.layer = "main"

    @contextmanager
    def on(self, layer: str):
        old, self.layer = self.layer, layer
        try:
            yield
        finally:
            self.layer = old

    def add(self, s: str):
        self.layers[self.layer].append(s)

    def text(self, x, y, t, size=13, anchor="start", weight="normal", fill="#222", italic=False, rotate=None,
             halo=False):
        style = ' font-style="italic"' if italic else ""
        rot = f' transform="rotate({rotate} {x:.1f} {y:.1f})"' if rotate is not None else ""
        h = ' stroke="#fff" stroke-width="3.2" stroke-linejoin="round" paint-order="stroke"' if halo else ""
        self.add(f'<text x="{x:.1f}" y="{y:.1f}" font-size="{size}" text-anchor="{anchor}" '
                 f'font-weight="{weight}" fill="{fill}"{style}{rot}{h}>{esc(t)}</text>')

    def line(self, x1, y1, x2, y2, color="#222", w=2.0, dash=None, opacity=1.0, cap="round"):
        d = f' stroke-dasharray="{dash}"' if dash else ""
        self.add(f'<line x1="{x1:.1f}" y1="{y1:.1f}" x2="{x2:.1f}" y2="{y2:.1f}" stroke="{color}" '
                 f'stroke-width="{w}" stroke-linecap="{cap}" stroke-opacity="{opacity}"{d}/>')

    def rect(self, x, y, w, h, fill="none", stroke="#222", sw=1.5, rx=0, opacity=1.0, dash=None):
        d = f' stroke-dasharray="{dash}"' if dash else ""
        self.add(f'<rect x="{x:.1f}" y="{y:.1f}" width="{w:.1f}" height="{h:.1f}" rx="{rx}" fill="{fill}" '
                 f'fill-opacity="{opacity}" stroke="{stroke}" stroke-width="{sw}"{d}/>')

    def circle(self, x, y, r, fill="#fff", stroke="#222", sw=1.0):
        self.add(f'<circle cx="{x:.1f}" cy="{y:.1f}" r="{r}" fill="{fill}" stroke="{stroke}" stroke-width="{sw}"/>')

    def path(self, d, color, w=2.5, dash=None, opacity=1.0):
        da = f' stroke-dasharray="{dash}"' if dash else ""
        self.add(f'<path d="{d}" fill="none" stroke="{color}" stroke-width="{w}" stroke-linecap="round" '
                 f'stroke-opacity="{opacity}"{da}/>')

    def save(self, path: Path):
        head = (f'<svg xmlns="http://www.w3.org/2000/svg" width="{self.w}" height="{self.h}" '
                f'viewBox="0 0 {self.w} {self.h}" font-family="Helvetica, Arial, sans-serif">'
                f'<rect width="{self.w}" height="{self.h}" fill="#fff"/>')
        body = [item for k in LAYERS for item in self.layers[k]]
        path.write_text(head + "\n".join(body) + "</svg>\n")
        print("wrote", path.name)


def curve(p0, p1, bulge=0.0) -> str:
    """Smooth S-curve from p0 to p1 (leaves and arrives along the longer axis)."""
    (x0, y0), (x1, y1) = p0, p1
    if abs(y1 - y0) >= abs(x1 - x0):
        my = (y0 + y1) / 2
        c1, c2 = (x0 + bulge, my), (x1 + bulge, my)
    else:
        mx = (x0 + x1) / 2
        c1, c2 = (mx, y0 + bulge), (mx, y1 + bulge)
    return f"M{x0:.1f},{y0:.1f} C{c1[0]:.1f},{c1[1]:.1f} {c2[0]:.1f},{c2[1]:.1f} {x1:.1f},{y1:.1f}"


class Board:
    """A perfboard drawn to scale. Holes are (column, row) from the top-left hole."""

    def __init__(self, svg: SVG, x: float, y: float, w_mm: float, l_mm: float, cols: int, rows: int,
                 px_per_mm: float, label: str, hole_inset: float = 2.5, hole_d: float = 1.9):
        self.s, self.x, self.y = svg, x, y
        self.w_mm, self.l_mm, self.cols, self.rows, self.k = w_mm, l_mm, cols, rows, px_per_mm
        self.mx = (w_mm - (cols - 1) * 2.54) / 2
        self.my = (l_mm - (rows - 1) * 2.54) / 2
        self.label = label
        self.hole_inset, self.hole_d = hole_inset, hole_d
        self.used: set[tuple[int, int]] = set()

    @property
    def pitch(self) -> float:
        return 2.54 * self.k

    def mm(self, xm, ym):
        return self.x + xm * self.k, self.y + ym * self.k

    def h(self, c, r):
        return self.mm(self.mx + c * 2.54, self.my + r * 2.54)

    def draw(self):
        with self.s.on("board"):
            self._draw()

    def _draw(self):
        s = self.s
        x1, y1 = self.mm(self.w_mm, self.l_mm)
        s.rect(self.x, self.y, x1 - self.x, y1 - self.y, fill="#e8c98a", stroke="#9b7b3e", sw=2, rx=6)
        i = self.hole_inset
        for xm, ym in ((i, i), (self.w_mm - i, i), (i, self.l_mm - i), (self.w_mm - i, self.l_mm - i)):
            cx, cy = self.mm(xm, ym)
            s.circle(cx, cy, self.hole_d / 2 * self.k, fill="#fff", stroke="#9b7b3e", sw=1.5)
        for c in range(self.cols):
            for r in range(self.rows):
                hx, hy = self.h(c, r)
                s.circle(hx, hy, 2.4, fill="#c9a35c", stroke="#b08a45", sw=0.6)
        # column / row numbers every 5, on top of the wires
        with s.on("labels"):
            for c in range(0, self.cols, 5):
                hx, _ = self.h(c, 0)
                s.text(hx, y1 + 13, f"C{c}", 10, anchor="middle", fill="#8a6d32", weight="bold")
            for r in range(0, self.rows, 5):
                _, hy = self.h(0, r)
                s.text(self.x - 5, hy + 3.5, f"R{r}", 10, anchor="end", fill="#8a6d32", weight="bold", halo=True)
        s.text(self.x + (x1 - self.x) / 2, y1 + 32, self.label, 12, anchor="middle", fill="#6b5326", italic=True)

    def tag(self, c, r, text, color, size=9.5):
        """A name just above row r, centred on column c (fractions allowed)."""
        x, y = self.h(c, r)
        with self.s.on("labels"):
            self.s.text(x, y - 6, text, size, anchor="middle", fill=color if color != RGB else "#666",
                        weight="bold", halo=True)

    def hole(self, c, r, color="#222", ring=True):
        """A used hole: a soldered joint."""
        hx, hy = self.h(c, r)
        if ring:
            self.s.circle(hx, hy, 3.4, fill="#d9d9d9", stroke=color, sw=1.6)
        self.used.add((c, r))

    def bridge(self, a, b, color):
        """Solder bridge or bare wire on the bottom side, straight along a row or column."""
        (x0, y0), (x1, y1) = self.h(*a), self.h(*b)
        self.s.line(x0, y0, x1, y1, color, w=7, opacity=0.35, cap="round")
        self.s.line(x0, y0, x1, y1, color, w=1.6, opacity=0.9)
        for c, r in _cells(a, b):
            self.hole(c, r, color)

    def jumper(self, a, b, color, bottom=False, bulge=0.0):
        """Insulated wire between two holes. Dashed: run it on the bottom side."""
        p0, p1 = self.h(*a), self.h(*b)
        d = curve(p0, p1, bulge * self.pitch)
        with self.s.on("bottom" if bottom else "main"):
            self.s.path(d, "#fff", w=5.5)
            self.s.path(d, color, w=2.6, dash="6 4" if bottom else None)
        self.hole(*a, color)
        self.hole(*b, color)

    def header(self, c, r0, r1, labels: dict[int, str], fill="#333", text="#fff", female=True):
        """Header strip along a column, socket names printed on it."""
        with self.s.on("parts"):
            self._header(c, r0, r1, labels, fill, text, female)

    def _header(self, c, r0, r1, labels, fill, text, female):
        (x0, y0), (_, y1) = self.h(c, r0), self.h(c, r1)
        p = self.pitch
        self.s.rect(x0 - p * 0.5, y0 - p * 0.5, p, y1 - y0 + p, fill=fill, stroke="#111", sw=1.2, rx=2)
        for r in range(r0, r1 + 1):
            hx, hy = self.h(c, r)
            name = labels.get(r)
            if name is None:
                continue
            if female:
                self.s.rect(hx - 3, hy - 3, 6, 6, fill="#111", stroke="#111", sw=0.5)
            size = 8.6 if len(name) <= 3 else 7.4
            self.s.text(hx, hy + 3.2 if female else hy + 3.2, name, size, anchor="middle", weight="bold", fill=text)
            self.used.add((c, r))

    def male_pins(self, c, r0, r1, labels: dict[int, str]):
        """Male header pins for wires (Dupont ends) from parts that aren't on the board."""
        with self.s.on("parts"):
            self._male_pins(c, r0, r1, labels)

    def _male_pins(self, c, r0, r1, labels):
        p = self.pitch
        (x0, y0), (_, y1) = self.h(c, r0), self.h(c, r1)
        self.s.rect(x0 - p * 0.5, y0 - p * 0.5, p, y1 - y0 + p, fill="#5a4a1e", stroke="#111", sw=1, rx=1.5)
        for r in range(r0, r1 + 1):
            hx, hy = self.h(c, r)
            if r not in labels:
                self.s.text(hx, hy + 3, "×", 9, anchor="middle", fill="#bbb")
                continue
            name = labels[r]
            self.s.text(hx, hy + 3.2, name, 8.6 if len(name) <= 3 else 7.4, anchor="middle", weight="bold",
                        fill="#ffe08a")
            self.used.add((c, r))

    def resistor(self, a, b, value, along="row"):
        (x0, y0), (x1, y1) = self.h(*a), self.h(*b)
        self.s.line(x0, y0, x1, y1, "#777", w=1.6)
        mx, my = (x0 + x1) / 2, (y0 + y1) / 2
        length = max(abs(x1 - x0), abs(y1 - y0)) * 0.58
        if abs(x1 - x0) >= abs(y1 - y0):
            self.s.rect(mx - length / 2, my - 4.5, length, 9, fill="#f1e3c6", stroke="#6b5326", sw=1.1, rx=3)
            self.s.text(mx, my + 3.4, value, 8.5, anchor="middle", weight="bold")
        else:
            self.s.rect(mx - 4.5, my - length / 2, 9, length, fill="#f1e3c6", stroke="#6b5326", sw=1.1, rx=3)
            self.s.text(mx + 7, my + 3, value, 9, weight="bold")
        self.hole(*a, "#6b5326")
        self.hole(*b, "#6b5326")

    def diode(self, anode, cathode, name):
        """Diode lying along a column (its legs bent to the hole spacing). The band marks the cathode."""
        (x0, y0), (x1, y1) = self.h(*anode), self.h(*cathode)
        self.s.line(x0, y0, x1, y1, "#777", w=1.6)
        my = (y0 + y1) / 2
        length = 6.0 * self.k
        top, bot = my - length / 2, my + length / 2
        self.s.rect(x0 - 4.5, top, 9, length, fill="#333", stroke="#111", sw=1, rx=2)
        band_y = top if y1 < y0 else bot - 4
        self.s.rect(x0 - 4.5, band_y, 9, 4, fill="#ddd", stroke="#111", sw=0.6)
        self.s.text(x0 + 8, my + 4, name, 10, weight="bold", halo=True)
        self.hole(*anode, "#333")
        self.hole(*cathode, "#333")

    def landing(self, c, rows: dict[int, tuple[str, str]], side="left"):
        """Holes where a connector's flying leads are soldered in. rows: row -> (name, colour)."""
        for r, (name, color) in rows.items():
            self.hole(c, r, color)
            hx, hy = self.h(c, r)
            self.s.circle(hx, hy, 3.6, fill=color, stroke="#fff", sw=1.2)


def _cells(a, b):
    (c0, r0), (c1, r1) = a, b
    if c0 == c1:
        return [(c0, r) for r in range(min(r0, r1), max(r0, r1) + 1)]
    if r0 == r1:
        return [(c, r0) for c in range(min(c0, c1), max(c0, c1) + 1)]
    raise ValueError("bridges run along a row or a column")


# ------------------------------------------------------------------------------ off-board parts
class Block:
    """A part that isn't on the perfboard, with named pins (anchors for flying leads).
    first_y: height of the first pin. gap: pin spacing; the board pitch lines the pins up
    with board rows. A None in pins leaves that slot empty."""

    def __init__(self, svg: SVG, x, w, title, pins: list, first_y, gap=19.0, side="right", fill="#f3f5fa"):
        self.s = svg
        self.anchors = {}
        top = first_y - 27
        last = first_y + gap * (len(pins) - 1)
        svg.rect(x, top, w, last + 11 - top, fill=fill, stroke="#444", sw=1.5, rx=7)
        svg.text(x + 9, top + 16, title, 12, weight="bold")
        for i, pin in enumerate(pins):
            if pin is None:
                continue
            name, color = pin
            py = first_y + i * gap
            px = x + w if side == "right" else x
            svg.circle(px, py, 4, fill="#fff", stroke=color, sw=2)
            if side == "right":
                svg.text(px - 9, py + 4, name, 11, anchor="end", weight="bold", fill=color)
            else:
                svg.text(px + 9, py + 4, name, 11, weight="bold", fill=color)
            self.anchors[name] = (px, py)
        self.bottom = last + 11

    def lead(self, pin, target, color, dash=None):
        p0 = self.anchors[pin]
        d = curve(p0, target)
        self.s.path(d, "#fff", w=5)
        self.s.path(d, color, w=2.4, dash=dash)


def legend(svg: SVG, x, y, extra: list[tuple[str, str]] = ()):
    items = [("5V", V5), ("3V3", V33), ("GND", GND), ("SDA", SDA), ("SCL", SCL), ("INT", INT), ("ADDR", ADDR),
             ("RGB", RGB), *extra]
    svg.text(x, y, "Wire colours", 13, weight="bold")
    for i, (name, c) in enumerate(items):
        cx = x + (i % 5) * 92
        cy = y + 20 + (i // 5) * 19
        svg.line(cx, cy - 4, cx + 22, cy - 4, c, w=3)
        svg.text(cx + 27, cy, name, 11)
    yy = y + 20 + ((len(items) + 4) // 5) * 19 + 4
    svg.line(x, yy - 4, x + 22, yy - 4, "#444", w=2.6)
    svg.text(x + 27, yy, "insulated wire on the top side", 11)
    svg.line(x + 220, yy - 4, x + 242, yy - 4, "#444", w=2.6, dash="6 4")
    svg.text(x + 247, yy, "insulated wire on the bottom side", 11)
    yy += 19
    svg.line(x, yy - 4, x + 22, yy - 4, "#444", w=7, opacity=0.35)
    svg.line(x, yy - 4, x + 22, yy - 4, "#444", w=1.6)
    svg.text(x + 27, yy, "solder bridge or bare wire on the bottom, joining a row or column of holes", 11)
    return yy + 6


def table(svg: SVG, x, y, title, rows: list[tuple[str, str, str]], col2=150, size=11.5, gap=17):
    """rows: (what, where, colour). A row with where == '' is a sub-heading."""
    svg.text(x, y, title, 13, weight="bold")
    y += 6
    for a, b, c in rows:
        y += gap
        if not b:
            svg.text(x, y + 2, a, 11.5, weight="bold", fill="#555")
            continue
        svg.line(x, y - 4, x + 14, y - 4, c, w=3)
        svg.text(x + 20, y, a, size, weight="bold", fill=c if c not in (GND, RGB) else "#333")
        svg.text(x + col2, y, b, size)
    return y


def notes(svg: SVG, x, y, lines: list[str], width_chars=74, size=11.5, title="Notes"):
    svg.text(x, y, title, 13, weight="bold")
    for line in lines:
        out, cur = [], ""
        for w in line.split():
            if cur and len(cur) + len(w) + 1 > width_chars:
                out.append(cur)
                cur = w
            else:
                cur = f"{cur} {w}".strip()
        out.append(cur)
        for i, o in enumerate(out):
            y += 16
            svg.text(x + (0 if i == 0 else 10), y, ("• " if i == 0 else "") + o, size)
        y += 3
    return y


def connector_blocks(s: SVG, b: Board, first_row: int, top_pin: int, left_col: int, right_col: int,
                     xl=40, xr=830, w=175):
    """Both connectors' 7 leads, lined up with their landing rows. top_pin 7: ADDR in the
    top row; top_pin 1: 5V in the top row."""
    pins = [("1 5V", V5), ("2 GND", GND), ("3 SDA", SDA), ("4 SCL", SCL), ("5 INT", INT), ("6 RGB", RGB),
            ("7 ADDR", ADDR)]
    if top_pin == 7:
        pins = pins[::-1]
    y = b.h(0, first_row)[1]
    L = Block(s, xl, w, "LEFT connector (pads)", pins, y, b.pitch, side="right")
    R = Block(s, xr, w, "RIGHT connector (pins)", pins, y, b.pitch, side="left")
    for i, (name, c) in enumerate(pins):
        L.lead(name, b.h(left_col, first_row + i), c)
        R.lead(name, b.h(right_col, first_row + i), c)
    return L, R


# ================================================================================ brain
def brain():
    W, H = 1720, 1060
    s = SVG(W, H)
    s.text(30, 38, "Cliqmod brain, stage 2: perfboard wiring (OLED version)", 21, weight="bold")
    s.text(30, 60, "6 × 8 cm perfboard (22 × 27 holes) seen from the parts side, its back edge (USB-C) at the top. "
           "The ESP32-S3 board plugs into two 22-pin female headers (dashed outline),", 12.5, fill="#555")
    s.text(30, 77, "10 holes apart, so everything under it is soldered first. Holes: C = column, R = row, counted from the "
           "top-left hole.",
           12.5, fill="#555")

    b = Board(s, 300, 125, 60.0, 80.0, 22, 27, 8.2, "6 × 8 cm perfboard on the four posts of the base plate",
              hole_inset=2.35, hole_d=2.7)
    b.draw()

    J1 = {0: "GND", 1: "5V", 2: "14", 3: "13", 4: "12", 5: "11", 6: "10", 7: "9", 8: "46", 9: "3", 10: "8",
          11: "18", 12: "17", 13: "16", 14: "15", 15: "7", 16: "6", 17: "5", 18: "4", 19: "RST", 20: "3V3", 21: "3V3"}
    J3 = {0: "GND", 1: "GND", 2: "19", 3: "20", 4: "21", 5: "47", 6: "48", 7: "45", 8: "0", 9: "35", 10: "36",
          11: "37", 12: "38", 13: "39", 14: "40", 15: "41", 16: "42", 17: "2", 18: "1", 19: "RX", 20: "TX", 21: "GND"}

    # under the DevKit: 3V3 rail and the six pull-ups
    b.bridge((11, 3), (11, 21), V33)
    b.bridge((11, 21), (15, 21), V33)
    for r, val, c in ((3, "4k7", SCL), (4, "4k7", SDA), (5, "4k7", SCL), (6, "4k7", SDA), (12, "10k", INT), (13, "10k", INT)):
        b.resistor((14, r), (11, r), val)
        b.bridge((14, r), (15, r), c)
    # GND rail along the front, fed from the DevKit's GND (J3 pin 1). Row 25 keeps it out from
    # under the antenna, which overhangs rows 22-24: copper there would detune the WiFi.
    b.bridge((3, 25), (18, 25), GND)
    b.bridge((5, 21), (5, 25), GND)

    # OLED header (left): five signals straight onto the DevKit, plus 3V3 and GND
    for r in range(13, 18):
        b.bridge((3, r), (5, r), DISP)
    b.bridge((3, 18), (4, 18), V33)
    b.jumper((4, 18), (10, 18), V33, bottom=True)
    b.bridge((10, 18), (11, 18), V33)
    b.bridge((3, 19), (3, 25), GND)
    b.male_pins(3, 13, 19, {13: "D0", 14: "D1", 15: "CS", 16: "DC", 17: "RES", 18: "VCC", 19: "GND"})

    # controls header (right): encoder and buttons straight onto the DevKit
    for r in range(14, 19):
        b.bridge((15, r), (18, r), ENC_A if r >= 16 else ROW)
    b.bridge((18, 19), (18, 25), GND)
    b.male_pins(18, 14, 20, {14: "BR", 15: "BL", 16: "SW", 17: "B", 18: "A", 19: "GND", 20: "GND"})

    # connector landings (pin 7 ADDR in R5 … pin 1 5V in R11), and pads beside the DevKit
    land = {5 + i: p for i, p in enumerate([("ADDR", ADDR), ("RGB", RGB), ("INT", INT), ("SCL", SCL), ("SDA", SDA),
                                            ("GND", GND), ("5V", V5)])}
    b.landing(1, land)
    b.landing(20, land)
    b.bridge((15, 0), (17, 0), GND)
    b.bridge((15, 1), (17, 1), V5)
    for r, c in ((3, SCL), (4, SDA), (5, SCL), (6, SDA), (11, ADDR), (12, INT), (13, INT)):
        b.bridge((15, r), (16, r), c)
    b.bridge((4, 1), (5, 1), GND)
    b.bridge((4, 4), (5, 4), ADDR)
    # right port: GPIO 12 / 13 / 17 / 21
    b.jumper((20, 11), (17, 1), V5)
    b.jumper((20, 10), (17, 0), GND)
    b.jumper((20, 9), (16, 4), SDA)
    b.jumper((20, 8), (16, 3), SCL)
    b.jumper((20, 7), (16, 12), INT)
    b.jumper((20, 5), (4, 4), ADDR, bottom=True, bulge=0.6)
    # left port: GPIO 10 / 11 / 16 / 18
    b.jumper((1, 11), (16, 1), V5, bottom=True, bulge=-1.2)
    b.jumper((1, 10), (4, 1), GND)
    b.jumper((1, 9), (16, 6), SDA, bottom=True, bulge=1.0)
    b.jumper((1, 8), (16, 5), SCL, bottom=True, bulge=0.4)
    b.jumper((1, 7), (16, 13), INT, bottom=True, bulge=-0.3)
    b.jumper((1, 5), (16, 11), ADDR, bottom=True, bulge=-0.8)

    # the DevKit on top, and its female headers (socket names printed on them)
    # 28.2 x 63.2 board centred on column 10, its USB end 2.0 mm behind its first pins (row 0)
    x0, y0 = b.mm(b.mx + 10 * 2.54 - 28.2 / 2, b.my - 2.0)
    x1, y1 = b.mm(b.mx + 10 * 2.54 + 28.2 / 2, b.my - 2.0 + 63.2)
    with s.on("parts"):
        s.rect(x0, y0, x1 - x0, y1 - y0, fill="#26357a", stroke="#26357a", sw=2, rx=4, opacity=0.12, dash="8 5")
    with s.on("labels"):
        s.text((x0 + x1) / 2, y0 - 6, "DevKit's USB-C end", 11, anchor="middle",
               weight="bold", fill="#26357a", halo=True)
        s.text((x0 + x1) / 2, y1 - 6, "DevKit outline (antenna end)", 10.5, anchor="middle", fill="#26357a",
               halo=True)
    b.header(5, 0, 21, J3)
    b.header(15, 0, 21, J1)

    # off-board parts, pins lined up with their rows
    connector_blocks(s, b, 5, 7, 1, 20)
    p = b.pitch
    O = Block(s, 40, 175, "1.3\" OLED (on the top)", [("D0", DISP), ("D1", DISP), ("CS", DISP), ("DC", DISP),
                                                       ("RES", DISP), ("VCC", V33), ("GND", GND)],
              b.h(3, 13)[1], p, side="right")
    for i, name in enumerate(["D0", "D1", "CS", "DC", "RES", "VCC", "GND"]):
        O.lead(name, b.h(3, 13 + i), ([DISP] * 5 + [V33, GND])[i])
    E = Block(s, 830, 175, "Encoder + buttons (top)", [("button right", ROW), ("button left", ROW), ("encoder SW", ENC_A),
                                                        ("encoder B", ENC_A), ("encoder A", ENC_A), ("encoder C + SW2", GND),
                                                        ("buttons' other pins", GND)],
              b.h(18, 14)[1], p, side="left")
    for i, name in enumerate(["button right", "button left", "encoder SW", "encoder B", "encoder A",
                              "encoder C + SW2", "buttons' other pins"]):
        E.lead(name, b.h(18, 14 + i), ([ROW] * 2 + [ENC_A] * 3 + [GND] * 2)[i])

    tx = 1060
    rows = [
        ("Each port: the connector's 7 leads", "", ""),
        ("pin 1  5V", "DevKit 5V, both ports", V5),
        ("pin 2  GND", "GND", GND),
        ("pin 3  SDA", "left GPIO 10, right GPIO 12, each + 4k7 to 3V3", SDA),
        ("pin 4  SCL", "left GPIO 11, right GPIO 13, each + 4k7 to 3V3", SCL),
        ("pin 5  INT", "left GPIO 16, right GPIO 17, each + 10k to 3V3", INT),
        ("pin 6  RGB", "not connected (reserved)", RGB),
        ("pin 7  ADDR", "left GPIO 18, right GPIO 21", ADDR),
        ("Top half: Dupont wires onto the male pins", "", ""),
        ("encoder A / B / SW", "GPIO 4 / 5 / 6. C and SW2 to GND.", ENC_A),
        ("button left / right", "GPIO 7 / 15. Their other pins to GND.", ROW),
        ("OLED D0 D1 CS DC RES", "GPIO 39 / 40 / 41 / 42 / 2", DISP),
        ("OLED VCC / GND", "3V3 / GND", V33),
    ]
    yy = table(s, tx, 125, "Connections", rows, col2=175)
    yy = legend(s, tx, yy + 32, extra=[("encoder", ENC_A), ("buttons", ROW), ("display", DISP)])
    yy = notes(s, tx, yy + 26, [
        "Order: the 3V3 rail, the six pull-ups and the dashed (bottom-side) wires first, then the female headers.",
        "Each 22-socket header is a 16 plus a 6: cut an 8 through its 7th socket with the flush cutters (that "
        "socket is lost), sand the cut end flat, and stand the two pieces end to end. Solder them with the DevKit "
        "plugged in, so they line up with its pins.",
        "Both female headers start in the first row (R0). That puts the DevKit's USB-C ports where the opening in "
        "the back wall expects them, about 5 mm in from the board's back edge.",
        "Pull-ups go to 3V3, never to 5V: the ESP32-S3's pins aren't 5 V tolerant.",
        "Keep rows R22-R24 between the headers free of wire: the DevKit's antenna hangs over them, and copper "
        "underneath weakens the WiFi. That's why the GND rail runs along R25.",
        "Pin 1 (5V) of both connectors is at the front of the case. Solder both halves' leads in the same order.",
        "LCD version: LCD VCC to 5V, GND to GND, SDA / SCL through the BSS138 level shifter to the left port's "
        "SDA / SCL (GPIO 10 / 11). It shares that bus with the left-hand modules.",
        "DevKit clones differ: check the socket names against your board's silkscreen before soldering.",
        "Encoder: a bare EC11 has three legs on one side (A, C, B, with C in the middle) and two switch legs on "
        "the other. If it counts backwards, swap A and B.",
    ], width_chars=78)
    s.h = max(s.h, int(yy) + 30)
    s.save(HERE / "brain-perfboard.svg")


# ================================================================================ modules
ZL, ZR = 2, 8   # the Zero's two header columns (15.24 mm apart)
ZERO_L = {0: "5V", 1: "GND", 2: "3V3", 3: "29", 4: "28", 5: "27", 6: "26", 7: "15", 8: "14"}
ZERO_R = {r: str(r) for r in range(9)}


def module_board(s: SVG, extra_left: dict, extra_right: dict, power_pads: bool = False) -> Board:
    """Shared by both modules: the Zero, connector landings, bus rows, the taps and D1.
    extra_left / extra_right: Zero pin row -> colour, for the module's own pins (pads in C1 / C9).
    power_pads: GND pads in C0 / C1 R1 and 3V3 pads in C0 / C1 R2, for the controls."""
    b = Board(s, 300, 135, 40.0, 60.0, 14, 20, 11.0, "4 × 6 cm perfboard on the four posts of the base plate")
    b.draw()

    # Connector landings in the connector's own pin order: pin 7 (ADDR) in R11 at the back,
    # pin 1 (5V) in R17 at the front. R12-R17 run straight across; ADDR is split at C8.
    pins = [("ADDR", ADDR), ("RGB", RGB), ("INT", INT), ("SCL", SCL), ("SDA", SDA), ("GND", GND), ("5V", V5)]
    rows = {11 + i: p for i, p in enumerate(pins)}
    for r, (name, c) in rows.items():
        if name != "ADDR":
            b.bridge((0, r), (13, r), c)
            b.tag(7, r, "RGB (unused)" if name == "RGB" else f"{name} bus", c)
    b.bridge((0, 11), (7, 11), ADDR)
    b.bridge((9, 11), (13, 11), ADDR)
    b.tag(8, 11, "ADDR split", ADDR)
    b.landing(0, rows)
    b.landing(13, rows)

    # pads beside the Zero's pins
    b.bridge((ZL, 0), (4, 0), V5)                  # 5V pin, inward under the Zero
    b.bridge((0 if power_pads else ZL, 1), (3, 1), GND)   # GND pin, inward (and out to C0 / C1)
    if power_pads:
        b.bridge((0, 2), (ZL, 2), V33)
    for r, c in extra_left.items():
        b.bridge((1, r), (ZL, r), c)
    for r, c in extra_right.items():
        b.bridge((ZR, r), (9, r), c)
    # SDA / SCL / INT / ADDR pads, stepped so each tap runs straight down its own column
    b.bridge((ZR, 4), (12, 4), SDA)
    b.bridge((ZR, 5), (11, 5), SCL)
    b.bridge((ZR, 6), (10, 6), INT)
    b.bridge((7, 7), (ZR, 7), ADDR)                 # inward, under the Zero
    b.bridge((ZR, 8), (9, 8), ADDR)

    # under the Zero: solder these before the Zero goes on
    b.jumper((3, 1), (3, 16), GND)
    b.jumper((4, 0), (4, 9), V5)
    b.bridge((4, 9), (4, 10), V5)
    b.jumper((7, 7), (7, 11), ADDR)
    b.diode((4, 17), (4, 10), "D1")                 # anode on the 5V bus, band toward the Zero
    # taps from the bus rows
    b.jumper((9, 8), (9, 11), ADDR)
    b.jumper((10, 6), (10, 13), INT)
    b.jumper((11, 5), (11, 14), SCL)
    b.jumper((12, 4), (12, 15), SDA)

    # the Zero on top
    x0, y0 = b.mm(b.mx + ZL * 2.54 - 1.38, b.my - 1.6 - 0.6)
    x1, y1 = b.mm(b.mx + ZR * 2.54 + 1.38, b.my - 1.6 + 23.5)
    with s.on("parts"):
        s.rect(x0, y0, x1 - x0, y1 - y0, fill="#111", stroke="#111", sw=2, rx=4, opacity=0.14, dash="7 4")
    with s.on("labels"):
        cx, cy = b.h(5.5, 3.2)
        s.text((x0 + x1) / 2, y0 - 6, "Zero's USB-C", 11, anchor="middle", weight="bold", fill="#111", halo=True)
        s.text(cx, cy, "RP2040-Zero", 11, anchor="middle", weight="bold", fill="#111", halo=True)
        s.text(cx, cy + 14, "on 9-pin", 10, anchor="middle", fill="#111", halo=True)
        s.text(cx, cy + 27, "male headers", 10, anchor="middle", fill="#111", halo=True)
    b.header(ZL, 0, 8, ZERO_L, fill="#2b2b2b")
    b.header(ZR, 0, 8, ZERO_R, fill="#2b2b2b")
    connector_blocks(s, b, 11, 7, 0, 13)
    return b


def module_notes() -> list[str]:
    return [
        "Order: the bridges, then the three wires that run under the Zero (C3 R1 → C3 R16 GND, C4 R0 → C4 R9 5V, "
        "C7 R7 → C7 R11 left ADDR), then the Zero on its two 9-pin male headers, then everything else.",
        "Bus rows R12–R17: one bare tinned wire along each row on the bottom side joins the left and right connector "
        "leads, so RGB, INT, SCL, SDA, GND and 5V pass on down the chain. ADDR (R11) is split at C8: left → GP7, "
        "right → GP8.",
        "The taps (C3, C4, C7, C9–C12) are insulated wires on the top. They cross the bus rows and only join a row "
        "where a ring is drawn.",
        "D1 is a 1N5817 Schottky lying over the bus rows, from the 5V bus (C4 R17) to C4 R10, band toward the Zero. "
        "The chain's 5V reaches the Zero through it, so the Zero's own USB can't push 5V back onto the chain. "
        "Without D1, never plug in the Zero's USB while it's snapped on.",
        "Both connectors' leads land in pin order, ADDR (pin 7) at the back and 5V (pin 1) at the front, like the "
        "pins in the side wall, so the leads don't cross.",
        "The Zero's first pins go in the board's first row (R0). The case puts its USB-C just behind the back-wall "
        "opening.",
    ]


def led_block(s: SVG, b: Board):
    S = Block(s, 830, 175, "LED strip (optional)", [("GND", GND), ("5V", V5)], b.h(13, 19)[1] + 40, 22, side="left")
    S.lead("5V", b.h(11, 17), V5)
    S.lead("GND", b.h(12, 16), GND)


def fader():
    W, H = 1600, 1100
    s = SVG(W, H)
    s.text(30, 38, "Cliqmod Knob + Slider, stage 2: perfboard wiring", 21, weight="bold")
    s.text(30, 60, "4 × 6 cm perfboard (14 × 20 holes) seen from the parts side, its back edge (the Zero's USB-C) at the top. "
           "The module lies flat, two channel strips on top:", 12.5, fill="#555")
    s.text(30, 77, "encoder 1 behind fader 1 on the left, encoder 2 behind fader 2 on the right. "
           "Holes: C = column, R = row, counted from the top-left hole.", 12.5, fill="#555")
    left = {4: ENC_SW, 5: FADER, 6: FADER, 7: ENC_B, 8: ENC_A}
    right = {0: ENC_A, 1: ENC_B, 2: ENC_SW, 3: LED}
    b = module_board(s, left, right, power_pads=True)
    b.resistor((9, 3), (13, 3), "330")
    p = b.pitch

    A = Block(s, 40, 175, "Encoder 2, both faders", [("GND: encoders, faders", GND), ("faders' VCC", V33), None,
                                                     ("enc 2 SW", ENC_SW), ("fader 2 OTA", FADER),
                                                     ("fader 1 OTA", FADER), ("enc 2 B", ENC_B), ("enc 2 A", ENC_A)],
              b.h(0, 1)[1], p, side="right")
    A.lead("GND: encoders, faders", b.h(0, 1), GND)
    A.lead("faders' VCC", b.h(0, 2), V33)
    for name, r, c in (("enc 2 SW", 4, ENC_SW), ("fader 2 OTA", 5, FADER), ("fader 1 OTA", 6, FADER),
                       ("enc 2 B", 7, ENC_B), ("enc 2 A", 8, ENC_A)):
        A.lead(name, b.h(1, r), c)
    E = Block(s, 830, 175, "Encoder 1, LED strip", [("enc 1 A", ENC_A), ("enc 1 B", ENC_B), ("enc 1 SW", ENC_SW),
                                                   ("LED DIN", LED)], b.h(9, 0)[1], p, side="left")
    for name, r, c in (("enc 1 A", 0, ENC_A), ("enc 1 B", 1, ENC_B), ("enc 1 SW", 2, ENC_SW)):
        E.lead(name, b.h(9, r), c)
    E.lead("LED DIN", b.h(13, 3), LED)
    led_block(s, b)

    tx = 1060
    rows = [
        ("RP2040-Zero pins", "", ""),
        ("GP0 / GP1 / GP2", "encoder 1 (left strip) A / B / SW", ENC_A),
        ("GP14 / GP15 / GP28", "encoder 2 (right strip) A / B / SW", ENC_B),
        ("GP26 / GP27", "fader 1 / fader 2 wiper (OTA)", FADER),
        ("3V3", "C0 / C1 R2: the faders' VCC. Never 5V: the ADC tops out at 3.3 V.", V33),
        ("GP3", "330 Ω → LED strip DIN (optional)", LED),
        ("GP4 / GP5 / GP6", "SDA / SCL / INT, from the bus rows", SDA),
        ("GP7 / GP8", "ADDR from the left / right connector", ADDR),
        ("5V / GND", "5V bus through D1 / GND bus", V5),
        ("On the parts", "", ""),
        ("encoder C and SW2", "GND: C0 / C1 R1 (join C and SW2 at the encoder)", GND),
        ("fader GND", "GND: C0 / C1 R1. OTB stays free.", GND),
    ]
    yy = table(s, tx, 125, "Connections", rows, col2=165)
    yy = legend(s, tx, yy + 32, extra=[("enc A", ENC_A), ("enc B", ENC_B), ("enc SW", ENC_SW), ("fader", FADER),
                                       ("LED", LED)])
    yy = notes(s, tx, yy + 26, module_notes() + [
        "Four GND wires (two encoders, two faders) share C0 R1 and C1 R1: two per hole, or twist pairs together.",
        "Encoder 1 is the left strip, but its pins are on the Zero's right side (and encoder 2's on the left), so "
        "their wires cross over the Zero. Keep them that way round: the web UI calls the left knob Enc1.",
        "The slide-pot module's pins are named on its silkscreen (often OTA, OTB, VCC, GND): check yours. OTA and OTB "
        "both carry the same position; use one.",
        "LED strip: 3.3 V data works on short wires. If the first LED flickers, add a 74AHCT125 between GP3 and DIN.",
    ], width_chars=72)
    s.h = max(s.h, int(yy) + 30)
    s.save(HERE / "knob-slider-perfboard.svg")


def buttons():
    W, H = 1600, 1160
    s = SVG(W, H)
    s.text(30, 38, "Cliqmod Button Matrix, stage 2: perfboard and matrix wiring", 21, weight="bold")
    s.text(30, 60, "Left: the 4 × 6 cm perfboard (14 × 20 holes) from the parts side, back edge (the Zero's USB-C) at "
           "the top. Right: the 16 MX switches,", 12.5, fill="#555")
    s.text(30, 77, "hand-wired under the switch plate, drawn as seen from above. Holes: C = column, R = row, counted "
           "from the top-left hole.", 12.5, fill="#555")
    left = {4: ROW, 5: COL, 6: COL, 7: COL, 8: COL}
    right = {0: ROW, 1: ROW, 2: ROW, 3: LED}
    b = module_board(s, left, right)
    b.resistor((9, 3), (13, 3), "330")
    p = b.pitch

    A = Block(s, 40, 175, "From the switches", [("ROW 4", ROW), ("COL 4", COL), ("COL 3", COL), ("COL 2", COL),
                                                ("COL 1", COL)], b.h(1, 4)[1], p, side="right")
    for i, name in enumerate(["ROW 4", "COL 4", "COL 3", "COL 2", "COL 1"]):
        A.lead(name, b.h(1, 4 + i), ROW if i == 0 else COL)
    B = Block(s, 830, 175, "From the switches", [("ROW 1", ROW), ("ROW 2", ROW), ("ROW 3", ROW), ("LED DIN", LED)],
              b.h(9, 0)[1], p, side="left")
    for i, name in enumerate(["ROW 1", "ROW 2", "ROW 3"]):
        B.lead(name, b.h(9, i), ROW)
    B.lead("LED DIN", b.h(13, 3), LED)
    led_block(s, b)

    # the matrix, seen from above
    mx0, my0, q = 1120, 150, 108
    s.text(mx0 - 60, my0 - 30, "The switch matrix, seen from above (back of the case at the top)", 13, weight="bold")
    for r in range(4):
        y_row = my0 + r * q + 68
        s.line(mx0 - 24, y_row, mx0 + 3 * q + 86, y_row, ROW, w=3)
        s.text(mx0 - 30, y_row + 4, f"ROW {r + 1}", 11.5, anchor="end", weight="bold", fill=ROW)
    for c in range(4):
        x_col = mx0 + c * q + 18
        s.line(x_col, my0 - 10, x_col, my0 + 3 * q + 84, COL, w=3)
        s.text(x_col, my0 + 3 * q + 100, f"COL {c + 1}", 11.5, anchor="middle", weight="bold", fill=COL)
    for r in range(4):
        for c in range(4):
            x, y = mx0 + c * q, my0 + r * q
            s.rect(x + 28, y + 6, 58, 44, fill="#f4f4f4", stroke="#555", sw=1.4, rx=5)
            s.text(x + 57, y + 25, f"Key{r * 4 + c + 1}", 11, anchor="middle", weight="bold")
            s.text(x + 57, y + 40, f"r{r + 1} c{c + 1}", 9.5, anchor="middle", fill="#666")
            s.line(x + 18, y + 20, x + 28, y + 20, COL, w=2)
            s.circle(x + 18, y + 20, 3, fill=COL, stroke=COL)
            dx = x + 74
            s.line(dx, y + 50, dx, y + 68, "#777", w=1.5)
            s.rect(dx - 4, y + 52, 8, 13, fill="#333", stroke="#111", sw=0.8, rx=1.5)
            s.rect(dx - 4, y + 61, 8, 3, fill="#ddd", stroke="#111", sw=0.4)
            s.circle(dx, y + 68, 3, fill=ROW, stroke=ROW)
    yy = my0 + 4 * q + 36
    for i, line in enumerate([
        "Each switch: one pin to its column wire, and a 1N4148 from the other pin to its row wire,",
        "band (cathode) toward the row. 16 switches, 16 diodes.",
        "Seen from below, where you solder, left and right swap: Key1 is the back-left key from",
        "above and the back-right one from below.",
    ]):
        s.text(mx0 - 60, yy + i * 16, line, 11.5)

    tx = 1060
    rows = [
        ("RP2040-Zero pins", "", ""),
        ("GP0 / GP1 / GP2 / GP28", "row 1 / 2 / 3 / 4", ROW),
        ("GP14 / GP15 / GP26 / GP27", "column 1 / 2 / 3 / 4", COL),
        ("GP3", "330 Ω → LED strip DIN (optional)", LED),
        ("GP4 / GP5 / GP6", "SDA / SCL / INT, from the bus rows", SDA),
        ("GP7 / GP8", "ADDR from the left / right connector", ADDR),
        ("5V / GND", "5V bus through D1 / GND bus", V5),
    ]
    yy = table(s, tx, yy + 100, "Connections", rows, col2=200)
    yy = legend(s, tx, yy + 30, extra=[("rows", ROW), ("columns", COL), ("LED", LED)])
    yy = notes(s, tx, yy + 24, module_notes() + [
        "The row wires can be the diode legs themselves, bent along the row. Keep row and column wires from "
        "touching: insulated wire or sleeving for the columns.",
    ], width_chars=76)
    s.h = max(s.h, int(yy) + 30)
    s.save(HERE / "button-matrix-perfboard.svg")


if __name__ == "__main__":
    brain()
    fader()
    buttons()
