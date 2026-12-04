"""Extract Call to Power II UI art to PNG files.

usage: extract.py DATA_DIR OUT_DIR

DATA_DIR is the game's ctp2_data folder. Writes OUT_DIR/pictures/*.png and
OUT_DIR/patterns/*.png (lower-case names). Keep OUT_DIR out of git: the images
are Activision's art from your own copy of the game.
"""

import collections
import sys
from pathlib import Path

from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parent))   # also works with python -I
import ctp2_images  # noqa: E402


def main(data_dir, out_dir):
    out = Path(out_dir)
    counts = collections.Counter()
    pixels = 0
    for name, source, rgb in ctp2_images.load_ui_images(data_dir):
        path = out / (name + ".png")
        path.parent.mkdir(parents=True, exist_ok=True)
        Image.fromarray(rgb).save(path)
        counts[source] += 1
        pixels += rgb.shape[0] * rgb.shape[1]
    print(f"extracted {sum(counts.values())} images "
          f"({counts['tga']} TGA, {counts['rim']} from archives), "
          f"{pixels / 1e6:.1f} megapixels -> {out}")


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
