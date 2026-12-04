"""Redraw CTP2's bronze-framed button at any resolution, in the game's style.

usage: remaster.py OUT_DIR [--scale 2] [--size 73x48] [--compare ORIG_DIR HD_DIR]

Upscaling the 2000-era art can only go so far. The most common button frame
(b1_*_nodule) is simple geometry, so this draws it fresh from a model of the
original, measured from b1_up/hilite/down_nodule (73x48):

  rim, outside to inside, each band 1 pixel at 1x:
    edge     pale on the lit sides (top, left), near-black on the shadow sides
    accent   lit gold in the up state; glowing orange (255,172,0) on every
             side when highlighted or pressed
    inner    dark bronze
  a 1-pixel near-black line
  the face: cream (230,230,205), a soft pillow bevel lit from the top left;
            pressed, it glows white in the middle
  a 1-pixel dark drop shadow along the bottom and right

Each band's colour depends on which way that part of the rim faces, relative
to a light at the top left, so corners shade smoothly. Shapes are rounded
rectangles (signed distance functions), rendered at 4x and box-filtered down
for anti-aliased edges. The output is new drawing, not derived pixels.
"""

import argparse
from pathlib import Path

import numpy as np
from PIL import Image

SUPERSAMPLE = 4
LIGHT_DIR = np.array([-0.62, -0.78])          # towards the light: up and to the left

# Band colours as (shadow side, side-on, lit side), measured from the originals.
EDGE = [(36, 30, 26), (150, 140, 104), (255, 255, 244)]
ACCENT_UP = [(150, 138, 92), (168, 156, 106), (255, 255, 131)]
ACCENT_GLOW = [(255, 172, 0), (255, 172, 0), (255, 186, 40)]
INNER = [(57, 49, 41), (139, 123, 98), (70, 54, 8)]
LINE_COLOUR = (16, 20, 22)
SHADOW = (28, 28, 32)

FACE = (230, 230, 205)
FACE_LIT = (252, 252, 250)                    # top-left edge of the pillow
FACE_SHADE = (132, 132, 112)                  # bottom-right edge of the pillow
FACE_GLOW = (255, 255, 252)                   # pressed: middle of the face
FACE_GLOW_EDGE = (250, 238, 200)
FACE_HILITE = (238, 236, 212)


def rounded_rect_sdf(px, py, x0, y0, x1, y1, radius):
    """Signed distance to a rounded rectangle (negative inside)."""
    cx, cy = (x0 + x1) / 2, (y0 + y1) / 2
    hx, hy = (x1 - x0) / 2 - radius, (y1 - y0) / 2 - radius
    qx, qy = np.abs(px - cx) - hx, np.abs(py - cy) - hy
    outside = np.hypot(np.maximum(qx, 0), np.maximum(qy, 0))
    inside = np.minimum(np.maximum(qx, qy), 0)
    return outside + inside - radius


def facing(px, py, rect, radius, eps=0.25):
    """How much the outward direction of the rectangle's edge faces the light, -1..1."""
    gx = rounded_rect_sdf(px + eps, py, *rect, radius) - rounded_rect_sdf(px - eps, py, *rect, radius)
    gy = rounded_rect_sdf(px, py + eps, *rect, radius) - rounded_rect_sdf(px, py - eps, *rect, radius)
    n = np.hypot(gx, gy) + 1e-9
    return (gx * LIGHT_DIR[0] + gy * LIGHT_DIR[1]) / n


def three_way(f, colours):
    """Blend (shadow, side-on, lit) colours by facing f in -1..1."""
    s, m, l = (np.array(c, float) for c in colours)
    f = f[..., None]
    return np.where(f < 0, m + (m - s) * f, m + (l - m) * f)


def render(w, h, scale, state="up"):
    """Render a w x h (1x pixels) button at the given scale; returns uint8 RGB."""
    ss = scale * SUPERSAMPLE
    ys, xs = np.mgrid[0:h * ss, 0:w * ss].astype(float)
    px, py = (xs + 0.5) / ss, (ys + 0.5) / ss                 # 1x pixel coordinates

    # The frame sits 1 pixel in from the bottom and right, leaving room for the shadow.
    frame = (0.0, 0.0, w - 1.0, h - 1.0)
    d = -rounded_rect_sdf(px, py, *frame, 0.8)                # depth inside the frame
    f = facing(px, py, frame, 0.8)

    img = np.empty(px.shape + (3,))
    img[:] = SHADOW
    accent = ACCENT_UP if state == "up" else ACCENT_GLOW
    for lo, colours in [(0, EDGE), (1, accent), (2, INNER)]:
        band = (d >= lo) & (d < lo + 1)
        img[band] = three_way(f, colours)[band]
    img[(d >= 3) & (d < 4)] = LINE_COLOUR

    # Face: a pillow whose edge, within `bevel` pixels, is lit or shaded by facing.
    face_rect = (4.0, 4.0, w - 5.0, h - 5.0)
    dface = -rounded_rect_sdf(px, py, *face_rect, 1.0)
    inside = dface >= 0
    bevel = 2.5
    edge = np.clip(1 - dface / bevel, 0, 1) ** 0.9             # 1 at the edge, 0 inside
    ff = facing(px, py, face_rect, 1.0)
    if state == "down":
        # Pressed: glowing middle, soft warm edge.
        glow = np.clip(dface / (min(w, h) * 0.2), 0, 1) ** 0.7
        base = (np.array(FACE_GLOW_EDGE, float) * (1 - glow[..., None])
                + np.array(FACE_GLOW, float) * glow[..., None])
        face = base
    else:
        base = np.array(FACE_HILITE if state == "hilite" else FACE, float)
        lit = np.where(ff[..., None] > 0,
                       base + (np.array(FACE_LIT, float) - base) * ff[..., None],
                       base + (base - np.array(FACE_SHADE, float)) * ff[..., None])
        face = base + (lit - base) * edge[..., None]
    img[inside] = face[inside]

    img = img.reshape(h * scale, SUPERSAMPLE, w * scale, SUPERSAMPLE, 3).mean(axis=(1, 3))
    return np.clip(np.round(img), 0, 255).astype(np.uint8)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("out")
    ap.add_argument("--scale", type=int, default=2)
    ap.add_argument("--size", default="73x48")
    ap.add_argument("--compare", nargs=2, metavar=("ORIG_DIR", "HD_DIR"))
    a = ap.parse_args()
    w, h = (int(v) for v in a.size.split("x"))
    out = Path(a.out)
    out.mkdir(parents=True, exist_ok=True)
    names = [("up", "b1_up_nodule"), ("hilite", "b1_hilite_nodule"), ("down", "b1_down_nodule")]
    for state, name in names:
        Image.fromarray(render(w, h, a.scale, state)).save(out / f"{name}_remastered.png")
        Image.fromarray(render(w, h, 1, state)).save(out / f"{name}_remastered_1x.png")
    print("wrote remastered buttons to", out)

    if a.compare:
        orig_dir, hd_dir = (Path(p) for p in a.compare)
        rows = []
        for _, name in names:
            o = Image.open(next(orig_dir.rglob(name + ".png"))).convert("RGB")
            hd = Image.open(next(hd_dir.rglob(name + ".png"))).convert("RGB")
            r = Image.open(out / f"{name}_remastered.png")
            size = (o.width * a.scale, o.height * a.scale)
            rows.append([o.resize(size, Image.BILINEAR), hd, r])
        pad = 12
        cw, ch = rows[0][0].size
        sheet = Image.new("RGB", (pad + 3 * (cw + pad), pad + 3 * (ch + pad)), (70, 70, 70))
        for r_i, row in enumerate(rows):
            for c_i, im in enumerate(row):
                sheet.paste(im, (pad + c_i * (cw + pad), pad + r_i * (ch + pad)))
        sheet.save(out / "remaster_compare.png")
        print("rows: up, hilite, down; columns: today, upscaled HD, remastered")


if __name__ == "__main__":
    main()
