"""Tiny orthographic z-buffer renderer for build123d shapes (preview images only).

Flat shading, outlines where depth, part or surface direction jumps, 2x supersampling.
Correct occlusion, unlike matplotlib's 3D axes, and needs only numpy + Pillow.
"""
from __future__ import annotations

import math

import numpy as np
from PIL import Image


def mesh(shape, tol: float = 0.05, ang: float = 0.2):
    verts, tris = shape.tessellate(tol, ang)
    if not tris:
        return np.zeros((0, 3)), np.zeros((0, 3), int)
    v = np.array([(p.X, p.Y, p.Z) for p in verts], float)
    return v, np.array(tris, int)


def _camera(az: float, el: float):
    a, e = math.radians(az), math.radians(el)
    d = np.array([math.cos(e) * math.cos(a), math.cos(e) * math.sin(a), math.sin(e)])  # toward camera
    up = np.array([0.0, 0.0, 1.0]) if abs(el) < 89 else np.array([0.0, 1.0, 0.0])
    r = np.cross(up, d)
    r /= np.linalg.norm(r)
    u = np.cross(d, r)
    return np.stack([r, u, d])                      # rows: right, up, toward-camera


def render(items, az: float, el: float, size=(1200, 900), ss: int = 2, margin: float = 0.05,
           bounds=None) -> Image.Image:
    """items: list of (vertices, triangles, rgb[, cut_x]). Returns a PIL image.

    cut_x: if given, triangles lying in the plane x = cut_x are drawn darker (section faces).
    """
    R = _camera(az, el)
    W, H = size[0] * ss, size[1] * ss
    proj = [(v @ R.T) for v, _, _, *_ in items]
    pts = np.concatenate([p for p in proj if len(p)]) if bounds is None else bounds @ R.T
    lo, hi = pts[:, :2].min(0), pts[:, :2].max(0)
    span = np.maximum(hi - lo, 1e-6)
    scale = min(W * (1 - 2 * margin) / span[0], H * (1 - 2 * margin) / span[1])
    mid = (lo + hi) / 2

    zbuf = np.full((H, W), -np.inf)
    idbuf = np.full((H, W), -1, np.int32)
    col = np.ones((H, W, 3))
    nbuf = np.zeros((H, W, 3))
    light = np.array([-0.35, 0.55, 0.75]) @ R          # in world coords, from the upper left
    light /= np.linalg.norm(light)

    for k, (item, p) in enumerate(zip(items, proj)):
        v, t, rgb = item[0], item[1], np.array(item[2], float)
        cut_x = item[3] if len(item) > 3 else None
        if not len(t):
            continue
        px = (p[:, 0] - mid[0]) * scale + W / 2
        py = H / 2 - (p[:, 1] - mid[1]) * scale
        pz = p[:, 2]
        n = np.cross(v[t[:, 1]] - v[t[:, 0]], v[t[:, 2]] - v[t[:, 0]])
        nl = np.linalg.norm(n, axis=1)
        ok = nl > 1e-12
        n[ok] /= nl[ok, None]
        shade = 0.38 + 0.62 * np.abs(n @ light)
        if cut_x is not None:
            on_cut = np.all(np.abs(v[t][:, :, 0] - cut_x) < 1e-3, axis=1)
        else:
            on_cut = np.zeros(len(t), bool)
        for i in np.nonzero(ok)[0]:
            a, b, c = t[i]
            xs, ys = np.array([px[a], px[b], px[c]]), np.array([py[a], py[b], py[c]])
            x0, x1 = max(int(np.floor(xs.min())), 0), min(int(np.ceil(xs.max())), W - 1)
            y0, y1 = max(int(np.floor(ys.min())), 0), min(int(np.ceil(ys.max())), H - 1)
            if x0 > x1 or y0 > y1:
                continue
            area = (xs[1] - xs[0]) * (ys[2] - ys[0]) - (xs[2] - xs[0]) * (ys[1] - ys[0])
            if abs(area) < 1e-9:
                continue
            gx, gy = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(y0, y1 + 1) + 0.5)
            w0 = ((xs[1] - gx) * (ys[2] - gy) - (xs[2] - gx) * (ys[1] - gy)) / area
            w1 = ((xs[2] - gx) * (ys[0] - gy) - (xs[0] - gx) * (ys[2] - gy)) / area
            w2 = 1 - w0 - w1
            inside = (w0 >= -1e-6) & (w1 >= -1e-6) & (w2 >= -1e-6)
            if not inside.any():
                continue
            z = w0 * pz[a] + w1 * pz[b] + w2 * pz[c]
            sub = zbuf[y0:y1 + 1, x0:x1 + 1]
            upd = inside & (z > sub)
            if not upd.any():
                continue
            sub[upd] = z[upd]
            idbuf[y0:y1 + 1, x0:x1 + 1][upd] = k
            c_rgb = rgb * (0.55 if on_cut[i] else shade[i])
            col[y0:y1 + 1, x0:x1 + 1][upd] = c_rgb
            nbuf[y0:y1 + 1, x0:x1 + 1][upd] = n[i]

    # Outlines: part changes, depth jumps, creases
    edge = np.zeros((H, W), bool)
    zbuf[~np.isfinite(zbuf)] = -1e9
    for dy, dx in ((0, 1), (1, 0)):
        a_id, b_id = idbuf[: H - dy, : W - dx], idbuf[dy:, dx:]
        a_z, b_z = zbuf[: H - dy, : W - dx], zbuf[dy:, dx:]
        a_n, b_n = nbuf[: H - dy, : W - dx], nbuf[dy:, dx:]
        both = (a_id >= 0) & (b_id >= 0)
        e = (a_id != b_id)
        e |= both & (np.abs(a_z - b_z) > 0.6)
        e |= both & (np.abs(np.sum(a_n * b_n, axis=2)) < 0.82)
        edge[: H - dy, : W - dx] |= e
    col[edge] *= 0.22

    img = (np.clip(col, 0, 1) * 255).astype(np.uint8)
    out = Image.fromarray(img).resize(size, Image.LANCZOS)
    return out
