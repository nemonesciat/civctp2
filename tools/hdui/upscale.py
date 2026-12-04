"""Upscale Call to Power II UI art for high-resolution interfaces.

usage: upscale.py SRC_DIR OUT_DIR [--scale 2] [--tga]

SRC_DIR holds PNGs extracted by extract.py (folders pictures/, patterns/).
For every image this writes OUT_DIR/<folder>/<name>.png, and with --tga a
24-bit TGA the engine can load.

The art is 2000-era pre-rendered imagery: photographic marble and parchment
tiles, bevelled bronze frames, and sprites on a chroma key (magenta, or black
for some images). Plain resampling smears the key colour into the art and
breaks tiling, so:

  * Chroma-key pixels are masked out. Before resampling, they are filled
    with the colour of the nearest visible pixel, so no key colour bleeds
    into edges. The mask itself is resampled smoothly and thresholded,
    giving clean anti-alias-free silhouettes that still key exactly.
  * Tiling textures are padded with wrap-around before resampling, so the
    upscaled tile still repeats seamlessly. Other images use edge padding.
  * Resampling is Lanczos, followed by a light unsharp mask to restore the
    crispness of bevels and text baked into the art.
  * Visible pixels that land exactly on the key colour are nudged one step
    so they don't turn transparent in the engine's 16-bit blitter.
"""

import argparse
from pathlib import Path

import numpy as np
from PIL import Image, ImageFilter
from scipy import ndimage

MAGENTA = (255, 0, 255)
BLACK = (0, 0, 0)

# Background textures tiled across windows and panels (see the *.ldl layouts).
TILE_PREFIXES = ("upba", "uptg", "upbg", "pattern", "chart")


def key_colour(rgb):
    """Pick the chroma key this image uses, or None."""
    if np.any(np.all(rgb == MAGENTA, axis=-1)):
        return MAGENTA
    corners = rgb[[0, 0, -1, -1], [0, -1, 0, -1]]
    if np.sum(np.all(corners == BLACK, axis=-1)) >= 3:
        return BLACK
    return None


def is_tile(folder, name):
    return folder == "patterns" or name.lower().startswith(TILE_PREFIXES)


def resample(channel, scale, pad, mode):
    """Lanczos-resample one float channel with padding to avoid edge artifacts."""
    padded = np.pad(channel, pad, mode=mode)
    h, w = padded.shape
    im = Image.fromarray(padded.astype(np.float32), mode="F")
    im = im.resize((w * scale, h * scale), Image.LANCZOS)
    out = np.asarray(im)
    p = pad * scale
    return out[p:out.shape[0] - p, p:out.shape[1] - p]


def upscale(rgb, scale, tile, key):
    h, w, _ = rgb.shape
    pad = 4
    mode = "wrap" if tile else "edge"
    src = rgb.astype(np.float32)

    mask = None
    if key is not None:
        mask = np.all(rgb == key, axis=-1)
        if mask.all():
            out = np.empty((h * scale, w * scale, 3), np.uint8)
            out[:] = key
            return out
        if mask.any():
            # Fill keyed pixels with their nearest visible neighbour's colour.
            _, (iy, ix) = ndimage.distance_transform_edt(mask, return_indices=True)
            src = src[iy, ix]

    out = np.stack([resample(src[..., c], scale, pad, mode) for c in range(3)], axis=-1)
    out = np.clip(out, 0, 255).astype(np.uint8)

    sharpened = Image.fromarray(out).filter(
        ImageFilter.UnsharpMask(radius=1.2 * scale / 2, percent=55, threshold=2))
    out = np.asarray(sharpened).copy()

    if mask is not None and mask.any():
        m = resample(mask.astype(np.float32), scale, pad, "edge") > 0.5
        # Keep visible pixels from accidentally matching the key.
        hit = np.all(out == key, axis=-1) & ~m
        out[hit] = np.clip(out[hit].astype(int) + (8, 4, 8) if key == BLACK
                           else out[hit].astype(int) - (8, 0, 8), 0, 255)
        out[m] = key
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("src")
    ap.add_argument("out")
    ap.add_argument("--scale", type=int, default=2)
    ap.add_argument("--tga", action="store_true")
    ap.add_argument("--only", nargs="*", help="limit to these file names")
    a = ap.parse_args()

    src, out = Path(a.src), Path(a.out)
    files = sorted(src.rglob("*.png"))
    if a.only:
        wanted = {n.lower() for n in a.only}
        files = [f for f in files if f.name.lower() in wanted]
    for i, f in enumerate(files, 1):
        folder = f.parent.name
        rgb = np.asarray(Image.open(f).convert("RGB"))
        # Mouse cursors are always keyed on black (aui_Cursor).
        key = BLACK if folder == "cursors" else key_colour(rgb)
        hd = upscale(rgb, a.scale, is_tile(folder, f.stem), key)
        dst = out / folder / f.name
        dst.parent.mkdir(parents=True, exist_ok=True)
        Image.fromarray(hd).save(dst)
        if a.tga:
            Image.fromarray(hd).save(dst.with_suffix(".tga"))
        if i % 200 == 0:
            print(f"{i}/{len(files)}")
    print(f"done: {len(files)} images at {a.scale}x -> {out}")


if __name__ == "__main__":
    main()
