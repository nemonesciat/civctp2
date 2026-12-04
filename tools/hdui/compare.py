"""Side-by-side comparison: original at 2x (nearest), today's bilinear stretch, HD.

usage: compare.py OUT.png ORIG_DIR HD_DIR SCALE NAME [NAME ...] [--view ZOOM]
--view enlarges the whole sheet with nearest-neighbour, for close inspection.
"""

import sys
from pathlib import Path

from PIL import Image, ImageDraw


def find(folder, name):
    return next(Path(folder).rglob(name), None)


def main(argv):
    view = 1
    if "--view" in argv:
        i = argv.index("--view"); view = int(argv[i + 1]); del argv[i:i + 2]
    out, orig_dir, hd_dir, scale, names = argv[0], argv[1], argv[2], int(argv[3]), argv[4:]
    rows = []
    for n in names:
        o, h = find(orig_dir, n), find(hd_dir, n)
        if not o or not h:
            print("missing", n); continue
        o = Image.open(o).convert("RGB")
        size = (o.width * scale, o.height * scale)
        rows.append((n, o.resize(size, Image.NEAREST), o.resize(size, Image.BILINEAR),
                     Image.open(h).convert("RGB")))
    pad, label = 10, 16
    colw = max((r[1].width for r in rows), default=0)
    width = pad + 3 * (colw + pad)
    height = label + pad + sum(r[1].height + label + pad for r in rows)
    sheet = Image.new("RGB", (width, height), (70, 70, 70))
    d = ImageDraw.Draw(sheet)
    for c, t in enumerate(["original (pixels doubled)", "today: blurry stretch", "HD 2x"]):
        d.text((pad + c * (colw + pad), 2), t, fill=(255, 255, 255))
    y = label + pad
    for n, *ims in rows:
        d.text((pad, y), n, fill=(255, 255, 0))
        for c, im in enumerate(ims):
            sheet.paste(im, (pad + c * (colw + pad), y + label))
        y += ims[0].height + label + pad
    if view > 1:
        sheet = sheet.resize((sheet.width * view, sheet.height * view), Image.NEAREST)
    sheet.save(out)
    print(out, sheet.size)


if __name__ == "__main__":
    main(sys.argv[1:])
