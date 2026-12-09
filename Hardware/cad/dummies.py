"""Stand-ins for the bought parts, placed where brain_case.py expects them.

Not printed. check_fit.py uses them to look for collisions and to draw the previews.
They are blocky on purpose: overall envelopes from typical datasheet sizes (the MEASURE
values in brain_case.py). Jumper wires are not modelled.

Everything reads brain_case at call time, so they follow brain_case.use(display, board).
"""
from __future__ import annotations

from build123d import Part

import brain_case as bc
import shared
from shared import C, MAX, _box, _cyl, _union


def breadboard() -> Part:
    return _box(bc.BB_W, bc.BB_L, bc.BB_H, at=(0, bc.BB_CY, bc.PLATE_T))


def perfboard() -> Part:
    """The 60 x 80 perfboard, plus the two 22-pin female headers the DevKit plugs into."""
    y_mid = bc.DK_BACK_Y - bc.DK_L / 2
    headers = [_box(2.54, 22 * 2.54, bc.FEMALE_H, at=(bc.DK_X + sx * bc.DK_ROW_PITCH / 2, y_mid, bc.PB_TOP))
               for sx in (-1, 1)]
    return _union([shared.perfboard_dummy(0, bc.PB_CY, bc.PB_W, bc.PB_L, bc.PB_TOP, bc.PB_T), *headers])


def devkit() -> Part:
    """ESP32-S3 board (DevKitC-1 style, wider), USB end toward the back (the USB-C shells overhang the PCB by
    about 1 mm). On the breadboard its pin-header plastic sits between it and the board;
    in the perfboard version its pins go into the female headers."""
    z0 = bc.DK_Z                                           # PCB underside
    y_back = bc.DK_BACK_Y
    y_mid = y_back - bc.DK_L / 2
    x0 = bc.DK_X
    parts = [
        _box(bc.DK_W, bc.DK_L, 1.6, at=(x0, y_mid, z0)),                               # PCB
        _box(18.0, 25.5, 3.2, at=(x0, y_back - bc.DK_L + 25.5 / 2, z0 + 1.6)),         # module + antenna
        *[_box(8.94, 7.35, 3.26, at=(x0 + x, y_back + bc.DK_USB_OVERHANG - 7.35 / 2, z0 + 1.6))
          for x in (-7.0, 7.0)],                                                        # USB-C
    ]
    if bc.BOARD == "breadboard":
        parts += [_box(2.54, 55.9, bc.DK_HEADER_GAP, at=(x0 + sx * bc.DK_ROW_PITCH / 2, y_mid, z0),
                       align=(C, C, MAX))
                  for sx in (-1, 1)]                                                    # header plastic
    return _union(parts)


# ------------------------------------------------------------------------------ lcd version
def _backpack_y() -> float:
    header_y = bc.LCD_CY + bc.LCD_PCB_D / 2 - 2.5          # 16-pin header along the top edge
    return header_y + 1.5 - 19.5 / 2                       # backpack hangs toward the front


def lcd() -> Part:
    """1602 LCD with its bezel seated in the pocket, plus the I2C backpack behind it."""
    pcb_bot = bc.Z_LCD_PCB_TOP - 1.6
    parts = [
        _box(bc.LCD_PCB_W, bc.LCD_PCB_D, 1.6, at=(0, bc.LCD_CY, pcb_bot)),
        _box(bc.LCD_FRAME_W, bc.LCD_FRAME_D, bc.LCD_FRAME_HEIGHT, at=(0, bc.LCD_CY, bc.Z_LCD_PCB_TOP)),
        _box(56.0, 18.0, 1.6, at=(0, bc.LCD_CY, pcb_bot), align=(C, C, MAX)),                 # chip blobs
        _box(42.0, 19.5, 9.5, at=(-13.0, _backpack_y(), pcb_bot - 2.5), align=(C, C, MAX)),  # PCF8574 + pot
    ]
    return _union(parts)


def lcd_backpack_pins() -> Part:
    """The backpack's 4 I2C pins, cut to ~3 mm with wires soldered on. They point at the
    left wall; bent down instead, they'd hit the back-left corner post."""
    pcb_bot = bc.Z_LCD_PCB_TOP - 1.6
    return _box(3.0, 10.2, 2.5, at=(-35.5, _backpack_y(), pcb_bot - 2.5), align=(C, C, MAX))


# ------------------------------------------------------------------------------ oled version
def oled() -> Part:
    """1.3" OLED module with its glass seated in the pocket."""
    pcb_top = bc.Z_OLED_PCB_TOP
    pcb_bot = pcb_top - bc.OLED_PCB_T
    parts = [
        _box(bc.OLED_PCB_W, bc.OLED_PCB_D, bc.OLED_PCB_T, at=(0, bc.OLED_CY, pcb_bot)),
        _box(bc.OLED_GLASS_W, bc.OLED_GLASS_D, bc.OLED_GLASS_HEIGHT, at=(0, bc.OLED_GLASS_CY, pcb_top)),
        _box(26.0, 20.0, 2.0, at=(0, bc.OLED_CY - 2.0, pcb_bot), align=(C, C, MAX)),   # parts on the back
    ]
    return _union(parts)


def oled_pins() -> Part:
    """7-pin header on the back, along the edge facing the back wall, pins cut to ~3 mm
    with wires soldered on."""
    pcb_bot = bc.Z_OLED_PCB_TOP - bc.OLED_PCB_T
    y = bc.OLED_CY + bc.OLED_PCB_D / 2 - 1.6
    return _box(7 * 2.54, 2.6, 2.5 + 3.0, at=(0, y, pcb_bot), align=(C, C, MAX))


# ------------------------------------------------------------------------------ controls
def ky040() -> Part:
    """EC11 on a KY-040 board, body in its pocket. The 5 header pins (they stick out
    sideways toward the back) are cut to ~3 mm with wires soldered on."""
    bw, bd, bh = bc.ENC_BODY
    y = bc.CONTROLS_Y
    pcb_top = bc.ENC_MOUNT_Z - bh
    board_back = y + 5.0 + 16.0
    shaft_len = bc.ENC_SHAFT_L - bc.ENC_BUSHING_L
    shaft = bc.encoder_shaft(0, y, bc.ENC_MOUNT_Z + bc.ENC_BUSHING_L, shaft_len)
    parts = [
        _box(bw, bd, bh, at=(0, y, bc.ENC_MOUNT_Z), align=(C, C, MAX)),
        _cyl(7.0, bc.ENC_BUSHING_L, at=(0, y, bc.ENC_MOUNT_Z)),
        shaft,
        bc.encoder_tab(0, y, bc.ENC_MOUNT_Z),
        _box(19.0, 32.0, 1.6, at=(0, y + 5.0, pcb_top), align=(C, C, MAX)),
        _box(19.0, 32.0, 1.5, at=(0, y + 5.0, pcb_top - 1.6), align=(C, C, MAX)),   # solder joints
        _box(12.7, 2.5 + 3.0, 2.5, at=(0, board_back - 2.5 + (2.5 + 3.0) / 2, pcb_top)),  # header, cut
    ]
    return _union(parts)


def ky040_nut() -> Part:
    """M7 washer + nut on top of the case (a ring round the bushing)."""
    y = bc.CONTROLS_Y
    return _cyl(11.0, 2.5, at=(0, y, bc.CASE_H)) - _cyl(7.0, 3.0, at=(0, y, bc.CASE_H - 0.25))


def tact_switch(sx: int) -> Part:
    x, y = sx * bc.BTN_X, bc.CONTROLS_Y
    bottom = bc.Z_SW_TOP - bc.SW_HEIGHT
    parts = [
        _box(bc.SW_SIZE, bc.SW_SIZE, 3.6, at=(x, y, bottom)),
        _box(3.8, 3.8, bc.SW_HEIGHT - 3.6, at=(x, y, bottom + 3.6)),
        *[_box(0.8, 0.8, 3.5, at=(x + lx * bc.SW_LEG_X, y + ly * 2.5, bottom), align=(C, C, MAX))
          for lx in (-1, 1) for ly in (-1, 1)],
    ]
    return _union(parts)


def all_dummies() -> dict[str, Part]:
    if bc.BOARD == "breadboard":
        d = {"breadboard": breadboard(), "devkit": devkit()}
    else:
        d = {"perfboard": perfboard(), "devkit": devkit(),
             "conn_left": shared.connector_dummy(-1, bc.CASE_W),
             "conn_right": shared.connector_dummy(1, bc.CASE_W),
             "magnets": shared.magnet_dummies(bc.CASE_W)}
    if bc.DISPLAY == "lcd":
        d.update(lcd=lcd(), lcd_pins=lcd_backpack_pins())
    else:
        d.update(oled=oled(), oled_pins=oled_pins())
    d.update(ky040=ky040(), ky040_nut=ky040_nut(),
             switch_left=tact_switch(-1), switch_right=tact_switch(1))
    for name, p in d.items():
        p.label = name
    return d
