"""Extract Call to Power II UI art to PNG files.

usage: extract.py DATA_DIR OUT_DIR [--lang english] [--list FILE]

DATA_DIR is the game's ctp2_data folder. Writes OUT_DIR/pictures/*.png,
OUT_DIR/patterns/*.png and OUT_DIR/cursors/*.png (lower-case names), from the
loose TGA files and the pic565/pat565 archives of the language folder (the
art with words on it: button captions, titles) and of default/, found in the
same order as the game finds them. --list limits it to the names in a file
(one a line, no extension, as audit.py --missing writes). Keep OUT_DIR out of
git: the images are Activision's art from your own copy of the game.
"""

import argparse
import collections
import sys
from pathlib import Path

sys.dont_write_bytecode = True

from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parent))   # also works with python -I
import ctp2_images  # noqa: E402


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("data")
    ap.add_argument("out")
    ap.add_argument("--lang", default="english", help="the game's language folder")
    ap.add_argument("--list", help="only the names in this file")
    a = ap.parse_args()

    only = None
    if a.list:
        only = {line.strip().lower() for line in open(a.list, encoding="utf-8") if line.strip()}
    out = Path(a.out)
    counts = collections.Counter()
    pixels = 0
    for name, source, rgb in ctp2_images.load_ui_images(a.data, a.lang, only):
        path = out / (name + ".png")
        path.parent.mkdir(parents=True, exist_ok=True)
        Image.fromarray(rgb).save(path)
        counts[source] += 1
        pixels += rgb.shape[0] * rgb.shape[1]
    print(f"extracted {sum(counts.values())} images "
          f"({counts['tga']} TGA, {counts['rim']} from archives), "
          f"{pixels / 1e6:.1f} megapixels -> {out}")


if __name__ == "__main__":
    main()
