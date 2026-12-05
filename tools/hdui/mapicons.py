"""HD map icons: the icons the map draws (heralds, flags, brackets, city icons).

usage:
  mapicons.py build DATA_DIR OUT_DIR [--esrgan EXE] [--model NAME] [--lang english]
  mapicons.py install OUT_DIR DATA_DIR [--force]
  mapicons.py preview DATA_DIR OUT_DIR SHEET.png [--from OTHER_OUT_DIR ...]

build   writes OUT_DIR/mapicons/<name>.png for every picture in the map icon
        database (MAPICON_* records, concepticon.txt), at twice the size.
install writes them to DATA_DIR/hd2x/mapicons/<name>.tga (16-bit 555, lower
        case), where the game loads them at UIScale 2 (TileSet::LoadMapIcons):
        the HD tileset draws them instead of enlarging the originals, and the
        interface and the map labels draw them pixel for pixel. Existing files
        are kept unless --force.
preview draws every icon as the game does (player colour, shadow) on a
        plain background: the original enlarged pixel for pixel, then OUT_DIR's
        HD icons and those of any --from folders, side by side.

Map icons are not keyed like the interface art: in their 16-bit 555 values,
0x0000 (black) is transparent, 0x7C1F (magenta) is a shadow that darkens the
map under it, and 0x03FF (cyan) takes the player's colour (tileutils.cpp,
tileset.h). So the HD art keeps those three classes of pixels exact:
  * the visible colours are filled outward over the other pixels (so the
    upscaler sees no edges there), padded and upscaled: Real-ESRGAN
    (realesrgan-x4plus at 4x, then Lanczos to 2x) with --esrgan, otherwise
    Lanczos with light sharpening (terrain.Upscaler, as terrain.py);
  * the four classes (visible, transparent, shadow, player colour) are each
    enlarged bilinearly and every 2x pixel takes the class that covers it
    most, which gives smooth outlines; transparent, shadow and player colour
    pixels get their exact values;
  * visible pixels that would land on one of the three values in 555 are
    nudged one step off it.
The files are made from your own copy of the game: never commit or share them.
"""

import argparse
import re
import sys
from pathlib import Path

sys.dont_write_bytecode = True

import numpy as np
from PIL import Image
from scipy import ndimage

sys.path.insert(0, str(Path(__file__).resolve().parent))   # also works with python -I
import ctp2_images  # noqa: E402
import install  # noqa: E402
import terrain  # noqa: E402

SKIP, SHADOW, COLORIZE = 0x0000, 0x7C1F, 0x03FF
CLASS_RGB = {1: (0, 0, 0), 2: (255, 0, 255), 3: (0, 255, 255)}   # class -> exact colour
RECORD = re.compile(r'^\s*(MAPICON_\w+)\s+"([^"]+)"')


def icon_names(data, lang):
    """[(record, picture name)] from the map icon database (gamefile.txt slot)."""
    for root in (lang, "default"):
        path = Path(data) / root / "gamedata" / "concepticon.txt"
        if path.exists():
            text = path.read_text(encoding="latin-1")
            return [m.groups() for m in map(RECORD.match, text.splitlines()) if m]
    raise SystemExit("concepticon.txt not found")


def to_555(rgb):
    return install.to_555(rgb).astype(np.uint32)


def classes(rgb):
    """0 visible, 1 transparent, 2 shadow, 3 player colour, as the engine reads
    them in 555 (written as install.py writes it; exact for the originals)."""
    v = to_555(rgb)
    k = np.zeros(v.shape, np.uint8)
    k[v == SKIP] = 1
    k[v == SHADOW] = 2
    k[v == COLORIZE] = 3
    return k


def classes_2x(k):
    """Each class enlarged bilinearly; every pixel takes the class covering it most."""
    h, w = k.shape
    stack = []
    for c in range(4):
        m = Image.fromarray((k == c).astype(np.uint8) * 255).resize((w * 2, h * 2), Image.BILINEAR)
        stack.append(np.asarray(m).astype(np.int16) * 4 - c)   # ties: the lower class wins
    return np.argmax(np.stack(stack), axis=0).astype(np.uint8)


def finish(up, k2):
    """Upscaled colours + 2x classes -> the HD icon with exact special pixels."""
    out = up.copy() if up is not None else np.zeros(k2.shape + (3,), np.uint8)
    vis = k2 == 0
    v = to_555(out)
    for value, step in ((SKIP, (8, 8, 8)), (SHADOW, (-8, 0, -8)), (COLORIZE, (0, -8, -8))):
        hit = vis & (v == value)
        out[hit] = np.clip(out[hit].astype(int) + step, 0, 255)
    for c, rgb in CLASS_RGB.items():
        out[k2 == c] = rgb
    return out


def cmd_build(a):
    index = ctp2_images.ui_image_index(a.data, a.lang)
    up = terrain.Upscaler(a.esrgan, a.model)
    icons = {}
    for _record, name in icon_names(a.data, a.lang):
        stem = name.rsplit(".", 1)[0].lower()
        entry = index.get("pictures/" + stem)
        if entry is None or stem in icons:
            continue
        rgb = ctp2_images.decode_entry(entry)
        k = classes(rgb)
        icons[stem] = k
        vis = k == 0
        if vis.any():
            up.add(stem, terrain.fill_holes(rgb, vis))
    print(f"{len(icons)} map icons, {len(up.images)} with colours "
          f"({'Real-ESRGAN ' + a.model if a.esrgan else 'Lanczos'}) ...", flush=True)
    big = up.run()
    out = Path(a.out) / "mapicons"
    out.mkdir(parents=True, exist_ok=True)
    for stem, k in icons.items():
        hd = finish(big.get(stem), classes_2x(k))
        Image.fromarray(hd).save(out / f"{stem}.png")
    print(f"done -> {out}")


def cmd_install(a):
    src = Path(a.out) / "mapicons"
    dst = Path(a.data) / "hd2x" / "mapicons"
    dst.mkdir(parents=True, exist_ok=True)
    done = kept = 0
    for png in sorted(src.glob("*.png")):
        target = dst / (png.stem.lower() + ".tga")
        if target.exists() and not a.force:
            kept += 1
            continue
        install.write_tga16(target, np.asarray(Image.open(png).convert("RGB")))
        done += 1
    print(f"installed {done} HD map icons in {dst}" + (f", kept {kept} existing" if kept else ""))


def render(rgb, scale, player=(200, 40, 40), back=(96, 128, 72)):
    """The icon drawn as the map draws it, on a plain background, enlarged."""
    k = classes(rgb)
    out = np.empty(rgb.shape, np.uint8)
    out[:] = back
    out[k == 0] = rgb[k == 0]
    out[k == 2] = (np.array(back) * 0.5).astype(np.uint8)
    out[k == 3] = player
    return np.kron(out, np.ones((scale, scale, 1), np.uint8)) if scale > 1 else out


def cmd_preview(a):
    index = ctp2_images.ui_image_index(a.data, a.lang)
    folders = [Path(a.out)] + [Path(f) for f in (a.other or [])]
    stems = []
    for _record, name in icon_names(a.data, a.lang):
        stem = name.rsplit(".", 1)[0].lower()
        if stem not in stems and "pictures/" + stem in index:
            stems.append(stem)
    if a.only:
        stems = [s for s in stems if s in {n.lower() for n in a.only}]
    cells = []
    for stem in stems:
        orig = ctp2_images.decode_entry(index["pictures/" + stem])
        row = [render(orig, 2 * a.zoom)]
        for f in folders:
            p = f / "mapicons" / f"{stem}.png"
            row.append(render(np.asarray(Image.open(p).convert("RGB")), a.zoom) if p.exists() else None)
        cells.append(row)
    cw = max(c.shape[1] for row in cells for c in row if c is not None) + 8
    ch = max(c.shape[0] for row in cells for c in row if c is not None) + 8
    per_line = max(1, a.columns)
    groups = len(folders) + 1
    lines = (len(cells) + per_line - 1) // per_line
    sheet = np.full((lines * ch, per_line * (groups * cw + 12), 3), 40, np.uint8)
    for i, row in enumerate(cells):
        y = (i // per_line) * ch + 4
        x0 = (i % per_line) * (groups * cw + 12) + 4
        for j, c in enumerate(row):
            if c is not None:
                sheet[y:y + c.shape[0], x0 + j * cw:x0 + j * cw + c.shape[1]] = c
    Image.fromarray(sheet).save(a.sheet)
    print(f"{len(cells)} icons -> {a.sheet}")


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    sub = ap.add_subparsers(dest="cmd", required=True)
    b = sub.add_parser("build")
    b.add_argument("data")
    b.add_argument("out")
    b.add_argument("--esrgan", help="path of realesrgan-ncnn-vulkan.exe")
    b.add_argument("--model", default="realesrgan-x4plus")
    b.add_argument("--lang", default="english")
    i = sub.add_parser("install")
    i.add_argument("out")
    i.add_argument("data")
    i.add_argument("--force", action="store_true", help="replace existing HD map icons")
    p = sub.add_parser("preview")
    p.add_argument("data")
    p.add_argument("out")
    p.add_argument("sheet")
    p.add_argument("--from", dest="other", nargs="*", help="more build folders to compare")
    p.add_argument("--only", nargs="*", help="only these icons (names without extension)")
    p.add_argument("--zoom", type=int, default=2, help="enlarge the 2x art this much more")
    p.add_argument("--columns", type=int, default=6)
    p.add_argument("--lang", default="english")
    a = ap.parse_args()
    {"build": cmd_build, "install": cmd_install, "preview": cmd_preview}[a.cmd](a)


if __name__ == "__main__":
    main()
