"""Compose a mock CTP2 window from the game's own art, at 1x and in HD.

usage: mock_window.py ORIG_DIR HD_DIR FONT_DIR OUT_DIR [--scale 2]

Writes OUT_DIR/mock_today.png (1x window, stretched to scale x with bilinear
filtering, as SDL does today) and OUT_DIR/mock_hd.png (the same window built
from the HD art with text rendered natively at scale x). This is a mockup of
the look, not a screenshot: the real game assembles windows from LDL layouts.
"""

import argparse
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFont

MAGENTA = (255, 0, 255)

# Window recipe in 1x pixels: (image, x, y, w, h, mode). mode: tile, stretch, place.
W, H = 360, 230
PARTS = [
    ("uptg20e.png", 0, 0, W, H, "tile"),            # marble window background
    ("b4_titlebar_up.png", 18, 8, W - 36, 26, "stretch"),
    ("uptg03f.png", 0, 0, 16, H, "tile"),           # bronze border, left
    ("uptg03f.png", W - 16, 0, 16, H, "tile"),      # bronze border, right
    ("upba3010.png", 28, 46, W - 56, 110, "tile"),   # parchment panel
    ("b1_up_nodule.png", 28, 170, 140, 44, "stretch"),
    ("b1_up_nodule.png", W - 168, 170, 140, 44, "stretch"),
    ("upic09.png", 40, 60, 0, 0, "place"),          # gold icon
    ("upic06.png", 40, 100, 0, 0, "place"),         # gear icon
]
# (font, points, position, text, colour). A 2-tuple position is the top-left
# of left-aligned text; a 4-tuple (x, y, w, h) is a box to centre the text in.
TEXT = [
    ("arialbd.ttf", 11, (18, 8, W - 36, 26), "Science Manager", (40, 30, 10)),
    ("arial.ttf", 9, (76, 64), "Treasury: 1,250 gold  (+48 per turn)", (40, 30, 10)),
    ("arial.ttf", 9, (76, 82), "Science rate: 60%", (40, 30, 10)),
    ("arial.ttf", 9, (76, 104), "Researching: Electricity, 4 turns", (40, 30, 10)),
    ("arial.ttf", 9, (76, 122), "Next: Refining, Theory of Gravity", (40, 30, 10)),
    ("arialbd.ttf", 10, (28, 170, 140, 44), "Change Goal", (30, 25, 10)),
    ("arialbd.ttf", 10, (W - 168, 170, 140, 44), "Close", (30, 25, 10)),
]


def draw_text(d, f, pos, text, colour, s, optical):
    """Draw text at scale s. Boxed text is centred.

    Without optical, text is centred on the font's ascent + descent, close to
    what the engine does. Optical centring centres the capital letters: the
    baseline goes half a cap height below the box's middle. For the game's
    fonts the two differ by at most about half a pixel.
    """
    if len(pos) == 2:
        d.text((pos[0] * s, pos[1] * s), text, font=f, fill=colour)
        return
    x, y, w, h = (v * s for v in pos)
    tw = d.textlength(text, font=f)
    cx = x + (w - tw) / 2
    if optical:
        cap = f.getbbox("H", anchor="ls")
        cap_h = cap[3] - cap[1]
        d.text((cx, y + h / 2 + cap_h / 2), text, font=f, fill=colour, anchor="ls")
    else:
        ascent, descent = f.getmetrics()
        d.text((cx, y + (h - (ascent + descent)) / 2), text, font=f, fill=colour)


def load(folder, name):
    return Image.open(next(Path(folder).rglob(name))).convert("RGB")


def paste_keyed(dst, im, pos):
    """Paste with the magenta chroma key transparent, as the engine blits it."""
    a = np.asarray(im)
    keep = ~np.all(a == MAGENTA, axis=-1)
    dst.paste(im, pos, Image.fromarray((keep * 255).astype(np.uint8), "L"))


def build(art_dir, font_dir, s, optical):
    win = Image.new("RGB", (W * s, H * s))
    for name, x, y, w, h, mode in PARTS:
        im = load(art_dir, name)
        if mode == "tile":
            for ty in range(y * s, (y + h) * s, im.height):
                for tx in range(x * s, (x + w) * s, im.width):
                    crop = im.crop((0, 0, min(im.width, (x + w) * s - tx), min(im.height, (y + h) * s - ty)))
                    win.paste(crop, (tx, ty))
        elif mode == "stretch":
            win.paste(im.resize((w * s, h * s), Image.LANCZOS), (x * s, y * s))
        else:
            paste_keyed(win, im, (x * s, y * s))
    d = ImageDraw.Draw(win)
    for font, pt, pos, text, colour in TEXT:
        # The engine renders TrueType at 96 dpi: pixels = pt * 96 / 72.
        f = ImageFont.truetype(str(Path(font_dir) / font), round(pt * 96 / 72 * s))
        draw_text(d, f, pos, text, colour, s, optical)
    return win


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("orig"); ap.add_argument("hd"); ap.add_argument("fonts"); ap.add_argument("out")
    ap.add_argument("--scale", type=int, default=2)
    a = ap.parse_args()
    out = Path(a.out); out.mkdir(parents=True, exist_ok=True)
    today = build(a.orig, a.fonts, 1, optical=False)
    today.resize((W * a.scale, H * a.scale), Image.BILINEAR).save(out / "mock_today.png")
    build(a.hd, a.fonts, a.scale, optical=True).save(out / "mock_hd.png")
    print("wrote", out / "mock_today.png", out / "mock_hd.png")


if __name__ == "__main__":
    main()
