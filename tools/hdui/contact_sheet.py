"""Make a contact sheet of named images, for eyeballing extraction and upscaling.

usage: contact_sheet.py OUT.png ZOOM DIR NAME [NAME ...]
Each image is drawn at ZOOM x with nearest-neighbour, on a grey checker so
black chroma-key areas stay visible.
"""

import sys
from pathlib import Path

from PIL import Image, ImageDraw


def main(out, zoom, folder, names):
    zoom = int(zoom)
    tiles = []
    for n in names:
        p = Path(folder) / n
        if not p.exists():
            p = next(Path(folder).rglob(n), None)
        if p is None:
            print("missing", n)
            continue
        im = Image.open(p).convert("RGB")
        im = im.resize((im.width * zoom, im.height * zoom), Image.NEAREST)
        tiles.append((n, im))
    pad, label = 8, 14
    width = 1600
    rows, row, x, rh = [], [], 0, 0
    for n, im in tiles:
        if row and x + im.width + pad > width:
            rows.append((row, rh)); row, x, rh = [], 0, 0
        row.append((n, im)); x += im.width + pad; rh = max(rh, im.height + label)
    if row:
        rows.append((row, rh))
    height = sum(h + pad for _, h in rows) + pad
    sheet = Image.new("RGB", (width, max(height, 1)), (96, 96, 96))
    d = ImageDraw.Draw(sheet)
    y = pad
    for row, rh in rows:
        x = pad
        for n, im in row:
            d.text((x, y), n, fill=(255, 255, 0))
            sheet.paste(im, (x, y + label))
            x += im.width + pad
        y += rh + pad
    sheet.save(out)
    print(out, sheet.size)


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2], sys.argv[3], sys.argv[4:])
