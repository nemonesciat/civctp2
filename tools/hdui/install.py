"""Install generated HD interface art where the game loads it.

usage: install.py HD_DIR DATA_DIR [--keep]

HD_DIR is the output of upscale.py (PNG files in subfolders, at 2x).
DATA_DIR is the game's data folder (ctp2_data). The art is written to
DATA_DIR/hd2x/ as uncompressed 16-bit (555) Targa files, the format the
game's Targa reader expects, one flat folder named like the originals.
With --keep, HD files already there are left as they are (only the missing
ones are added).

With UIScale=2 in userprofile.txt the game then draws each interface image
from its HD version when one exists (see doc/HIGHRES.md). The files are
made from your own copy of the game: never commit or share them.
"""

import struct
import sys
from pathlib import Path

import numpy as np
from PIL import Image


def to_555(rgb):
    """RGB888 array -> 16-bit 555 values (rounded; pure colours stay exact)."""
    c = (rgb.astype(np.uint32) * 31 + 127) // 255
    return ((c[..., 0] << 10) | (c[..., 1] << 5) | c[..., 2]).astype("<u2")


def write_tga16(path, rgb):
    h, w = rgb.shape[:2]
    header = struct.pack("<BBBHHBHHHHBB", 0, 0, 2, 0, 0, 0, 0, 0, w, h, 16, 0)
    pixels = to_555(rgb)[::-1]          # bottom row first, as the game reads it
    with open(path, "wb") as f:
        f.write(header)
        f.write(pixels.tobytes())


def main():
    args = [a for a in sys.argv[1:] if a != "--keep"]
    keep = len(args) != len(sys.argv) - 1
    if len(args) != 2:
        print(__doc__)
        return 2
    src, data = Path(args[0]), Path(args[1])
    out = data / "hd2x"
    out.mkdir(parents=True, exist_ok=True)

    count = kept = 0
    for png in sorted(src.rglob("*.png")):
        if png.parent.name == "mapicons":
            continue                    # mapicons.py install puts these in hd2x/mapicons/
        target = out / (png.stem.lower() + ".tga")
        if keep and target.exists():
            kept += 1
            continue
        rgb = np.asarray(Image.open(png).convert("RGB"))
        write_tga16(target, rgb)
        count += 1
        if keep:
            print(f"  {target.name}")
    print(f"installed {count} HD images in {out}" + (f", kept {kept} existing" if kept else ""))
    return 0


if __name__ == "__main__":
    sys.exit(main())
