"""Stand-ins for the bought parts, placed where brain_case.py expects them.

Not printed. check_fit.py uses them to look for collisions and to draw the previews.
They are blocky on purpose: overall envelopes from typical datasheet sizes (the MEASURE
values in brain_case.py). Jumper wires are not modelled.
"""
from __future__ import annotations

from build123d import *

from brain_case import *  # noqa: F403  (parameters and helpers)
from brain_case import _box, _cyl, _union


def breadboard() -> Part:
    return _box(BB_W, BB_L, BB_H, at=(0, BB_CY, PLATE_T))


def devkit() -> Part:
    """ESP32-S3-DevKitC-1 on the breadboard, USB end flush with the breadboard's back end
    (the USB-C shells overhang the PCB by about 1 mm)."""
    z0 = PLATE_T + BB_H + DK_HEADER_GAP          # PCB underside
    y_back = BB_BACK_Y
    y_mid = y_back - DK_L / 2
    parts = [
        _box(DK_W, DK_L, 1.6, at=(0, y_mid, z0)),                                   # PCB
        _box(18.0, 25.5, 3.2, at=(0, y_back - DK_L + 25.5 / 2, z0 + 1.6)),          # module + antenna
        *[_box(8.94, 7.35, 3.26, at=(x, y_back + 1.0 - 7.35 / 2, z0 + 1.6)) for x in (-7.0, 7.0)],  # USB-C
        *[_box(2.54, 55.9, DK_HEADER_GAP, at=(sx * 11.43, y_mid, z0), align=(C, C, MAX))
          for sx in (-1, 1)],                                                       # header plastic
    ]
    return _union(parts)


def lcd() -> Part:
    """1602 LCD with its bezel seated in the pocket, plus the I2C backpack behind it."""
    pcb_bot = Z_LCD_PCB_TOP - 1.6
    header_y = LCD_CY + LCD_PCB_D / 2 - 2.5                 # 16-pin header along the top edge
    bp_y = header_y + 1.5 - 19.5 / 2                         # backpack hangs toward the front
    parts = [
        _box(LCD_PCB_W, LCD_PCB_D, 1.6, at=(0, LCD_CY, pcb_bot)),
        _box(LCD_FRAME_W, LCD_FRAME_D, LCD_FRAME_HEIGHT, at=(0, LCD_CY, Z_LCD_PCB_TOP)),
        _box(56.0, 18.0, 1.6, at=(0, LCD_CY, pcb_bot), align=(C, C, MAX)),          # chip blobs
        _box(42.0, 19.5, 9.5, at=(-13.0, bp_y, pcb_bot - 2.5), align=(C, C, MAX)),  # PCF8574 + pot
    ]
    return _union(parts)


def lcd_backpack_pins() -> Part:
    """The backpack's 4 I2C pins, cut to ~3 mm with wires soldered on. They point at the
    left wall; bent down instead, they'd hit the back-left corner post."""
    pcb_bot = Z_LCD_PCB_TOP - 1.6
    bp_y = LCD_CY + LCD_PCB_D / 2 - 2.5 + 1.5 - 19.5 / 2
    return _box(3.0, 10.2, 2.5, at=(-35.5, bp_y, pcb_bot - 2.5), align=(C, C, MAX))


def ky040() -> Part:
    """EC11 on a KY-040 board, body in its pocket, header pins bent down."""
    bw, bd, bh = ENC_BODY
    pcb_top = ENC_MOUNT_Z - bh
    shaft_len = ENC_SHAFT_L - ENC_BUSHING_L
    shaft = _cyl(6.0, shaft_len, at=(0, CONTROLS_Y, ENC_MOUNT_Z + ENC_BUSHING_L))
    flat = _box(6.0, 6.0, 7.0, at=(1.5 + 3.0, CONTROLS_Y, SHAFT_TOP - 7.0))   # D-flat, top 7 mm
    parts = [
        _box(bw, bd, bh, at=(0, CONTROLS_Y, ENC_MOUNT_Z), align=(C, C, MAX)),
        _cyl(7.0, ENC_BUSHING_L, at=(0, CONTROLS_Y, ENC_MOUNT_Z)),
        shaft - flat,
        _box(19.0, 32.0, 1.6, at=(0, CONTROLS_Y + 5.0, pcb_top), align=(C, C, MAX)),
        _box(12.7, 2.5, 8.0, at=(0, CONTROLS_Y + 5.0 + 16.0 - 1.5, pcb_top - 1.6), align=(C, C, MAX)),
    ]
    return _union(parts)


def ky040_nut() -> Part:
    """M7 washer + nut on top of the case (a ring round the bushing)."""
    return _cyl(11.0, 2.5, at=(0, CONTROLS_Y, CASE_H)) - _cyl(7.0, 3.0, at=(0, CONTROLS_Y, CASE_H - 0.25))


def tact_switch(sx: int) -> Part:
    x = sx * BTN_X
    bottom = Z_SW_TOP - SW_HEIGHT
    parts = [
        _box(SW_SIZE, SW_SIZE, 3.6, at=(x, CONTROLS_Y, bottom)),
        _box(3.8, 3.8, SW_HEIGHT - 3.6, at=(x, CONTROLS_Y, bottom + 3.6)),
        *[_box(0.8, 0.8, 3.5, at=(x + lx * SW_LEG_X, CONTROLS_Y + ly * 2.5, bottom), align=(C, C, MAX))
          for lx in (-1, 1) for ly in (-1, 1)],
    ]
    return _union(parts)


def all_dummies() -> dict[str, Part]:
    d = {
        "breadboard": breadboard(),
        "devkit": devkit(),
        "lcd": lcd(),
        "lcd_pins": lcd_backpack_pins(),
        "ky040": ky040(),
        "ky040_nut": ky040_nut(),
        "switch_left": tact_switch(-1),
        "switch_right": tact_switch(1),
    }
    for name, p in d.items():
        p.label = name
    return d
