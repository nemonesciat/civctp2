"""Upscale Call to Power II UI art for high-resolution interfaces.

usage: upscale.py SRC_DIR OUT_DIR [--scale 2] [--tga] [--only NAME ...]
                  [--list FILE] [--esrgan EXE [--model NAME]]

SRC_DIR holds PNGs extracted by extract.py (folders pictures/, patterns/).
For every image this writes OUT_DIR/<folder>/<name>.png, and with --tga a
24-bit TGA the engine can load. --only and --list (a file of names, one a
line, as audit.py --missing writes) limit it to some images.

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
    crispness of bevels and text baked into the art. With --esrgan (the path
    of realesrgan-ncnn-vulkan.exe, not bundled) the colours are upscaled
    with Real-ESRGAN instead (realesrgan-x4plus at 4x on the GPU, reduced to
    2x with Lanczos, as terrain.py and sprites.py do), all images in one batch.
  * Visible pixels that land exactly on the key colour are nudged one step
    so they don't turn transparent in the engine's 16-bit blitter.
"""

import argparse
import sys
from pathlib import Path

sys.dont_write_bytecode = True

import numpy as np
from PIL import Image, ImageFilter
from scipy import ndimage

sys.path.insert(0, str(Path(__file__).resolve().parent))   # also works with python -I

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


PAD = 4


def prepare(rgb, key):
    """-> (colours with keyed pixels filled from the nearest visible one,
    key mask or None); (None, mask) when everything is keyed."""
    src = rgb
    mask = None
    if key is not None:
        mask = np.all(rgb == key, axis=-1)
        if mask.all():
            return None, mask
        if mask.any():
            _, (iy, ix) = ndimage.distance_transform_edt(mask, return_indices=True)
            src = rgb[iy, ix]
    return src, mask


def lanczos(src, scale, tile):
    mode = "wrap" if tile else "edge"
    out = np.stack([resample(src[..., c].astype(np.float32), scale, PAD, mode)
                    for c in range(3)], axis=-1)
    out = np.clip(out, 0, 255).astype(np.uint8)
    sharpened = Image.fromarray(out).filter(
        ImageFilter.UnsharpMask(radius=1.2 * scale / 2, percent=55, threshold=2))
    return np.asarray(sharpened).copy()


def finish(out, mask, key, scale):
    """Re-key the upscaled colours exactly: the key mask enlarged with smooth
    outlines, and no visible pixel left on the key colour."""
    if mask is not None and mask.any():
        m = resample(mask.astype(np.float32), scale, PAD, "edge") > 0.5
        hit = np.all(out == key, axis=-1) & ~m
        out[hit] = np.clip(out[hit].astype(int) + (8, 4, 8) if key == BLACK
                           else out[hit].astype(int) - (8, 0, 8), 0, 255)
        out[m] = key
    return out


def upscale(rgb, scale, tile, key):
    """Lanczos upscale of one image (see the module notes)."""
    h, w, _ = rgb.shape
    src, mask = prepare(rgb, key)
    if src is None:
        out = np.empty((h * scale, w * scale, 3), np.uint8)
        out[:] = key
        return out
    return finish(lanczos(src, scale, tile), mask, key, scale)


def esrgan_upscale_all(items, exe, model):
    """items: {name: (rgb, tile, key)} -> {name: 2x RGB}, Real-ESRGAN colours.

    Tiles are wrapped by WRAP pixels first, so the upscaler sees them repeat
    and the 2x tile still joins seamlessly; Upscaler pads the rest itself."""
    import terrain                                       # noqa: E402 (Upscaler)
    wrap = 8
    up = terrain.Upscaler(exe, model)
    prepared = {}
    for name, (rgb, tile, key) in items.items():
        src, mask = prepare(rgb, key)
        prepared[name] = (src, mask, tile, key, rgb.shape)
        if src is not None:
            up.add(name, np.pad(src, ((wrap, wrap), (wrap, wrap), (0, 0)), mode="wrap") if tile else src)
    big = up.run() if up.images else {}
    result = {}
    for name, (src, mask, tile, key, (h, w, _)) in prepared.items():
        if src is None:
            out = np.empty((h * 2, w * 2, 3), np.uint8)
            out[:] = key
        else:
            out = np.array(big[name])
            if tile:
                out = out[wrap * 2:wrap * 2 + h * 2, wrap * 2:wrap * 2 + w * 2].copy()
            out = finish(out, mask, key, 2)
        result[name] = out
    return result


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("src")
    ap.add_argument("out")
    ap.add_argument("--scale", type=int, default=2)
    ap.add_argument("--tga", action="store_true")
    ap.add_argument("--only", nargs="*", help="limit to these file names")
    ap.add_argument("--list", help="limit to the names in this file (one a line, no extension)")
    ap.add_argument("--esrgan", help="path of realesrgan-ncnn-vulkan.exe (2x only)")
    ap.add_argument("--model", default="realesrgan-x4plus")
    a = ap.parse_args()
    if a.esrgan and a.scale != 2:
        ap.error("--esrgan makes 2x art only")

    src, out = Path(a.src), Path(a.out)
    files = sorted(src.rglob("*.png"))
    if a.only:
        wanted = {n.lower() for n in a.only}
        files = [f for f in files if f.name.lower() in wanted]
    if a.list:
        wanted = {line.strip().lower() for line in open(a.list, encoding="utf-8") if line.strip()}
        files = [f for f in files if f.stem.lower() in wanted]

    def load(f):
        folder = f.parent.name
        rgb = np.asarray(Image.open(f).convert("RGB"))
        # Mouse cursors are always keyed on black (aui_Cursor).
        key = BLACK if folder == "cursors" else key_colour(rgb)
        return rgb, is_tile(folder, f.stem), key

    def save(f, hd):
        dst = out / f.parent.name / f.name
        dst.parent.mkdir(parents=True, exist_ok=True)
        Image.fromarray(hd).save(dst)
        if a.tga:
            Image.fromarray(hd).save(dst.with_suffix(".tga"))

    if a.esrgan:
        items = {f"{f.parent.name}__{f.stem}": (f, load(f)) for f in files}
        hd = esrgan_upscale_all({n: v[1] for n, v in items.items()}, a.esrgan, a.model)
        for n, (f, _) in items.items():
            save(f, hd[n])
    else:
        for i, f in enumerate(files, 1):
            rgb, tile, key = load(f)
            save(f, upscale(rgb, a.scale, tile, key))
            if i % 200 == 0:
                print(f"{i}/{len(files)}")
    print(f"done: {len(files)} images at {a.scale}x"
          f"{' (Real-ESRGAN ' + a.model + ')' if a.esrgan else ''} -> {out}")


if __name__ == "__main__":
    main()
