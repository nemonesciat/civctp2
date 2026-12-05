"""HD terrain: the game's tileset redrawn at twice the size.

usage:
  terrain.py build DATA_DIR WORK_DIR [--esrgan EXE] [--model NAME] [--limit N]
  terrain.py install WORK_DIR DATA_DIR
  terrain.py preview TIL_FILE OUT_PNG [--scale 1|2]

build    reads DATA_DIR/default/graphics/tiles/gtset565.til (the map's tiles:
         base tiles, hats, transitions, rivers, tile improvements, mega
         tiles) and writes WORK_DIR/gtset565.til and gtset555.til, the same
         tileset at 2x. The colours are upscaled with Real-ESRGAN when --esrgan
         gives the path of realesrgan-ncnn-vulkan.exe (not bundled; the
         realesrgan-x4plus model is run at 4x, then reduced to 2x with
         Lanczos), else with Lanczos and light sharpening. Shapes are not
         upscaled but redrawn exactly at 2x: the diamonds, transition masks,
         transparency and shadows.
install  copies the HD tilesets into DATA_DIR/hd2x/, where the game loads them
         with UIScale=2 (see doc/HIGHRES.md, "HD terrain").
preview  draws a small test map from a tileset file, to check the HD file
         without the game (tiles must meet without seams).

The files are made from your own copy of the game: never commit or share
them.

The HD tileset has the layout of the original (gfx/tilesys/tileset.cpp) with
the tile sizes doubled: a base tile is a diamond 190 pixels wide and 96 high
(the original's 94 x 48 at the doubled tile pitch of 192: 2 x 96 - 2), in a
190 x 144 grid with 48 rows of headroom. Overlays (hats, rivers, improvements)
are drawn one column right of exactly 2x so that they stay centred on the
diamond, whose centre moved from 47 to 95.
"""

import argparse
import shutil
import struct
import subprocess
import sys
import tempfile

sys.dont_write_bytecode = True

from pathlib import Path

import numpy as np
from PIL import Image, ImageFilter
from scipy import ndimage

sys.path.insert(0, str(Path(__file__).resolve().parent))
from ctp2_images import decode_16bit  # noqa: E402

# Tile geometry, as in gfx/tilesys/tileset.h (k_TILE_*), at 1x and at 2x.
W1, H1, HEAD1, GRID_H1 = 94, 48, 24, 72
W2, H2, HEAD2, GRID_H2 = 190, 96, 48, 144
SHIFT = 1            # HD column = 2 x original column + SHIFT
NUM_TRANSITIONS = 4

RUN_SKIP, RUN_COPY, RUN_SHADOW, RUN_COLORIZE = 0x0A, 0x0C, 0x0D, 0x0B
EOLN = 0xE000
MAX_RUN = 0xFF

K_SKIP, K_COPY, K_SHADOW, K_COLORIZE = 0, 1, 2, 3
RUN_OF_KIND = {K_SKIP: RUN_SKIP, K_COPY: RUN_COPY, K_SHADOW: RUN_SHADOW, K_COLORIZE: RUN_COLORIZE}
KIND_OF_RUN = {v: k for k, v in RUN_OF_KIND.items()}


# ---------------------------------------------------------------------------
# Tileset file
# ---------------------------------------------------------------------------

class Reader:
    def __init__(self, data):
        self.b = data
        self.o = 0

    def unpack(self, fmt):
        v = struct.unpack_from(fmt, self.b, self.o)
        self.o += struct.calcsize(fmt)
        return v if len(v) > 1 else v[0]

    def raw(self, n):
        v = self.b[self.o:self.o + n]
        self.o += n
        return v

    def words(self, nbytes):
        return np.frombuffer(self.raw(nbytes), "<u2").copy()


class TileSet:
    """All of a .til file; pixel data as uint16 arrays, the rest as bytes."""

    def __init__(self, data):
        r = Reader(data)
        n = r.unpack("<H")
        self.transforms = struct.pack("<H", n) + r.raw(n * 30)
        count, size = r.unpack("<II")
        self.transitions = []          # (from, to, [4 arrays])
        for _ in range(count):
            frm, to = r.unpack("<hh")
            self.transitions.append((frm, to, [r.words(size) for _ in range(NUM_TRANSITIONS)]))
        self.tiles = []                # (num, base type, flags, data, hat or None)
        for _ in range(r.unpack("<I")):
            num, btype, flags, ln = r.unpack("<HBBH")
            data = r.words(ln)
            hl = r.unpack("<H")
            self.tiles.append((num, btype, flags, data, r.words(hl) if hl else None))
        self.rivers = []               # (transform bytes, data or None)
        for _ in range(r.unpack("<H")):
            transform = r.raw(20)
            ln = r.unpack("<I")
            self.rivers.append((transform, r.words(ln) if ln else None))
        self.improvements = []         # (num, data or None)
        for _ in range(r.unpack("<H")):
            num, ln = r.unpack("<HI")
            self.improvements.append((num, r.words(ln) if ln else None))
        self.megatiles = r.raw(len(r.b) - r.o)

    def write(self, path):
        out = [self.transforms]
        size = max((a.size for _, _, arrs in self.transitions for a in arrs), default=0) * 2
        out.append(struct.pack("<II", len(self.transitions), size))
        for frm, to, arrs in self.transitions:
            out.append(struct.pack("<hh", frm, to))
            for a in arrs:
                buf = np.zeros(size // 2, "<u2")
                buf[:a.size] = a
                out.append(buf.tobytes())
        out.append(struct.pack("<I", len(self.tiles)))
        for num, btype, flags, data, hat in self.tiles:
            hat_bytes = hat.astype("<u2").tobytes() if hat is not None else b""
            if data.size * 2 > 0xFFFF or len(hat_bytes) > 0xFFFF:
                raise ValueError(f"tile {num}: data too large for the tileset format")
            out.append(struct.pack("<HBBH", num, btype, flags, data.size * 2))
            out.append(data.astype("<u2").tobytes())
            out.append(struct.pack("<H", len(hat_bytes)))
            out.append(hat_bytes)
        out.append(struct.pack("<H", len(self.rivers)))
        for transform, data in self.rivers:
            b = data.astype("<u2").tobytes() if data is not None else b""
            out.append(transform + struct.pack("<I", len(b)) + b)
        out.append(struct.pack("<H", len(self.improvements)))
        for num, data in self.improvements:
            b = data.astype("<u2").tobytes() if data is not None else b""
            out.append(struct.pack("<HI", num, len(b)) + b)
        out.append(self.megatiles)
        Path(path).write_bytes(b"".join(out))


# ---------------------------------------------------------------------------
# Geometry
# ---------------------------------------------------------------------------

def start_pixel(y, head):
    """First pixel of diamond row y, as StartPixel in tiledraw.cpp."""
    return 2 * ((head - 1) - y) if y < head else 2 * (y - head)


def diamond(width, height, head):
    """(ys, xs) of a base tile's pixels in data order (rows of the diamond)."""
    ys, xs = [], []
    for y in range(height):
        s = start_pixel(y, head)
        for x in range(s, width - s):
            ys.append(y)
            xs.append(x)
    return np.array(ys), np.array(xs)


D1Y, D1X = diamond(W1, H1, HEAD1)
D2Y, D2X = diamond(W2, H2, HEAD2)


def hd_to_1x_index():
    """For each HD diamond pixel, the original diamond pixel it comes from."""
    index = -np.ones((H1, W1), int)
    index[D1Y, D1X] = np.arange(D1Y.size)
    y1 = D2Y // 2
    x1 = (D2X - SHIFT) // 2
    rows = np.array([(start_pixel(y, HEAD1), W1 - start_pixel(y, HEAD1)) for y in range(H1)])
    x1 = np.clip(x1, rows[y1, 0], rows[y1, 1] - 1)
    result = index[y1, x1]
    assert (result >= 0).all()
    return result


MAP_2_TO_1 = hd_to_1x_index()


# ---------------------------------------------------------------------------
# Pixels
# ---------------------------------------------------------------------------

def to_rgb(words, is_565):
    return decode_16bit(np.asarray(words, np.uint32), is_565)


def to_16(rgb, is_565):
    rgb = np.asarray(rgb, np.float32)
    r = np.clip(np.rint(rgb[..., 0] * 31 / 255), 0, 31).astype(np.uint32)
    b = np.clip(np.rint(rgb[..., 2] * 31 / 255), 0, 31).astype(np.uint32)
    if is_565:
        g = np.clip(np.rint(rgb[..., 1] * 63 / 255), 0, 63).astype(np.uint32)
        return ((r << 11) | (g << 5) | b).astype(np.uint16)
    g = np.clip(np.rint(rgb[..., 1] * 31 / 255), 0, 31).astype(np.uint32)
    return ((r << 10) | (g << 5) | b).astype(np.uint16)


def fill_holes(rgb, known):
    """Gives unknown pixels the colour of the nearest known one, so that the
    upscaler sees no edges where the art has transparency."""
    if known.all() or not known.any():
        return rgb
    idx = ndimage.distance_transform_edt(~known, return_distances=False, return_indices=True)
    return rgb[idx[0], idx[1]]


def mask_2x(mask):
    """A 1x mask at 2x with smooth outlines (bilinear, then threshold)."""
    h, w = mask.shape
    m = Image.fromarray(mask.astype(np.uint8) * 255).resize((w * 2, h * 2), Image.BILINEAR)
    return np.asarray(m) >= 128


# ---------------------------------------------------------------------------
# Overlays (hats, rivers, improvements): run-length encoded rows
# ---------------------------------------------------------------------------

def overlay_decode(words):
    """-> (kinds, colours): (rows, width) arrays from row 0 to the last row."""
    start, end = int(words[0]), int(words[1])
    table = words[2:2 + end - start + 1]
    data = words[2 + end - start + 1:]
    rows = []
    width = 0
    for j in range(start, end + 1):
        offset = int(table[j - start])
        runs = []
        if offset != 0xFFFF:
            r = offset
            while True:
                tag = int(data[r])
                r += 1
                kind = KIND_OF_RUN.get((tag >> 8) & 0x0F)
                n = tag & 0xFF
                if kind is None:
                    raise ValueError(f"unknown run type {tag:#06x}")
                if kind == K_COPY:
                    runs.append((kind, data[r:r + n]))
                    r += n
                else:
                    runs.append((kind, n))
                if tag & 0xF000:
                    break
        rows.append(runs)
        width = max(width, sum(len(v) if k == K_COPY else v for k, v in runs))
    kinds = np.zeros((end + 1, width), np.uint8)
    colours = np.zeros((end + 1, width), np.uint16)
    for j, runs in enumerate(rows, start):
        x = 0
        for kind, v in runs:
            n = len(v) if kind == K_COPY else v
            kinds[j, x:x + n] = kind
            if kind == K_COPY:
                colours[j, x:x + n] = v
            x += n
    return kinds, colours


def overlay_encode(kinds, colours, min_width):
    """The engine's encoding (tileutils_EncodeTile16): a row table from the
    first to the last non-empty row, -1 for empty rows; each row runs to the
    full width, the last run marked as the end of the line."""
    height, width = kinds.shape
    if width < min_width:
        kinds = np.pad(kinds, ((0, 0), (0, min_width - width)))
        colours = np.pad(colours, ((0, 0), (0, min_width - width)))
        width = min_width
    nonempty = np.nonzero((kinds != K_SKIP).any(axis=1))[0]
    if nonempty.size == 0:
        return None
    first, last = int(nonempty[0]), int(nonempty[-1])
    table, data = [], []
    for j in range(first, last + 1):
        row = kinds[j]
        if not (row != K_SKIP).any():
            table.append(0xFFFF)
            continue
        table.append(len(data))
        if len(data) >= 0xFFFF:
            raise ValueError("overlay too large for the row table")
        x = 0
        while x < width:
            kind = int(row[x])
            n = 1
            while x + n < width and row[x + n] == kind and n < MAX_RUN:
                n += 1
            tag = (RUN_OF_KIND[kind] << 8) | n
            if x + n >= width:
                tag |= EOLN
            data.append(tag)
            if kind == K_COPY:
                data.extend(int(c) for c in colours[j, x:x + n])
            x += n
    return np.array([first, last] + table + data, np.uint16)


# ---------------------------------------------------------------------------
# Upscaling
# ---------------------------------------------------------------------------

PAD = 8


class Upscaler:
    """Collects images (RGB, no holes), upscales them 2x in one batch."""

    def __init__(self, esrgan=None, model="realesrgan-x4plus", work=None):
        self.esrgan = Path(esrgan) if esrgan else None
        self.model = model
        self.work = Path(work) if work else None
        self.images = {}

    def add(self, name, rgb):
        self.images[name] = np.ascontiguousarray(rgb, np.uint8)

    def run(self, limit=None):
        names = sorted(self.images)
        if limit:
            names = names[:limit]
        if self.esrgan:
            return self._esrgan(names)
        return {n: self._lanczos(self.images[n]) for n in names}

    @staticmethod
    def _lanczos(rgb):
        h, w = rgb.shape[:2]
        p = np.pad(rgb, ((PAD, PAD), (PAD, PAD), (0, 0)), mode="edge")
        im = Image.fromarray(p).resize((p.shape[1] * 2, p.shape[0] * 2), Image.LANCZOS)
        im = im.filter(ImageFilter.UnsharpMask(radius=1.2, percent=60, threshold=2))
        return np.asarray(im)[PAD * 2:PAD * 2 + h * 2, PAD * 2:PAD * 2 + w * 2]

    def _esrgan(self, names):
        tmp = Path(tempfile.mkdtemp(prefix="hdterrain-", dir=self.work))
        src, dst = tmp / "in", tmp / "out"
        src.mkdir()
        dst.mkdir()
        try:
            for n in names:
                p = np.pad(self.images[n], ((PAD, PAD), (PAD, PAD), (0, 0)), mode="edge")
                Image.fromarray(p).save(src / f"{n}.png")
            models = self.esrgan.parent / "models"
            cmd = [str(self.esrgan), "-i", str(src), "-o", str(dst), "-n", self.model,
                   "-s", "4", "-f", "png", "-m", str(models)]
            print("running", " ".join(cmd[:1]), f"on {len(names)} images ...", flush=True)
            done = subprocess.run(cmd, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, cwd=tmp)
            if done.returncode != 0:
                sys.stderr.write(done.stderr.decode("utf-8", "replace")[-2000:])
                raise RuntimeError("Real-ESRGAN failed")
            result = {}
            for n in names:
                h, w = self.images[n].shape[:2]
                big = Image.open(dst / f"{n}.png").convert("RGB")
                big = big.crop((PAD * 4, PAD * 4, PAD * 4 + w * 4, PAD * 4 + h * 4))
                result[n] = np.asarray(big.resize((w * 2, h * 2), Image.LANCZOS))
            return result
        finally:
            shutil.rmtree(tmp, ignore_errors=True)


# ---------------------------------------------------------------------------
# Building the HD tileset
# ---------------------------------------------------------------------------

class Builder:
    def __init__(self, tileset, is_565):
        self.ts = tileset
        self.is_565 = is_565
        self.tiles = {num: (data, hat) for num, _, _, data, hat in tileset.tiles}
        self.regions = self._transition_regions()
        # HD positions of each transition region, in data order
        self.regions_2x = [np.nonzero(np.isin(MAP_2_TO_1, r))[0] for r in self.regions]

    def _transition_regions(self):
        """The pixels a base tile marks with 0..3 to take from transition k.
        DrawTransitionTile reads transition k's pixels in order, so every
        tile marks the same pixels; a few tiles have stray dark pixels < 4,
        which are not regions and stay colours here."""
        size = max((a.size for _, _, arrs in self.ts.transitions for a in arrs), default=0)
        regions = []
        for k in range(NUM_TRANSITIONS):
            found = None
            for data, _ in self.tiles.values():
                pos = np.nonzero(data == k)[0]
                if pos.size == size:
                    if found is not None and not np.array_equal(found, pos):
                        raise ValueError(f"transition {k}: tiles mark different pixels")
                    found = pos
            regions.append(found if found is not None else np.zeros(0, int))
        return regions

    # -- collecting images to upscale --------------------------------------

    def base_canvas(self, num):
        """A base tile's colours on its 94 x 48 diamond: transition pixels
        show the tile set's fill tile (x99), as when no transition is drawn."""
        data, _ = self.tiles[num]
        fill = self.tiles.get((num // 100) * 100 + 99, (None,))[0]
        values = data.astype(np.uint32).copy()
        known = np.ones(values.size, bool)
        low = values < NUM_TRANSITIONS
        if fill is not None and fill.size == values.size:
            values[low] = fill[low]
            known[low & (fill < NUM_TRANSITIONS)] = False
        else:
            known[low] = False
        rgb = np.zeros((H1, W1, 3), np.uint8)
        mask = np.zeros((H1, W1), bool)
        rgb[D1Y, D1X] = to_rgb(values, self.is_565)
        mask[D1Y, D1X] = known
        return fill_holes(rgb, mask)

    def transition_canvas(self, arr, k):
        rgb = np.zeros((H1, W1, 3), np.uint8)
        mask = np.zeros((H1, W1), bool)
        pos = self.regions[k]
        n = min(pos.size, arr.size)
        rgb[D1Y[pos[:n]], D1X[pos[:n]]] = to_rgb(arr[:n], self.is_565)
        mask[D1Y[pos[:n]], D1X[pos[:n]]] = True
        return fill_holes(rgb, mask)

    def overlay_canvas(self, words):
        kinds, colours = overlay_decode(words)
        copy = kinds == K_COPY
        rgb = to_rgb(colours, self.is_565)
        return kinds, fill_holes(rgb, copy) if copy.any() else None

    def collect(self, up):
        for num, (data, hat) in self.tiles.items():
            up.add(f"b{num:05d}", self.base_canvas(num))
            if hat is not None:
                _, rgb = self.overlay_canvas(hat)
                if rgb is not None:
                    up.add(f"h{num:05d}", rgb)
        for i, (frm, to, arrs) in enumerate(self.ts.transitions):
            for k, a in enumerate(arrs):
                if self.regions[k].size:
                    up.add(f"t{i:04d}_{k}", self.transition_canvas(a, k))
        for i, (_, data) in enumerate(self.ts.rivers):
            if data is not None:
                _, rgb = self.overlay_canvas(data)
                if rgb is not None:
                    up.add(f"r{i:04d}", rgb)
        for i, (_, data) in enumerate(self.ts.improvements):
            if data is not None:
                _, rgb = self.overlay_canvas(data)
                if rgb is not None:
                    up.add(f"i{i:04d}", rgb)

    # -- assembling the HD tileset -----------------------------------------

    def hd_base(self, num, up):
        """HD diamond data: transition marks where the original has them,
        the upscaled colours elsewhere (never below 4, which would read as a
        mark)."""
        data, _ = self.tiles[num]
        rgb = up[f"b{num:05d}"]                     # 96 x 188
        cols = np.clip(D2X - SHIFT, 0, rgb.shape[1] - 1)
        values = to_16(rgb[D2Y, cols], self.is_565).astype(np.uint16)
        values = np.maximum(values, NUM_TRANSITIONS)
        src = data[MAP_2_TO_1]
        for k, region in enumerate(self.regions):
            marked = (src == k) & np.isin(MAP_2_TO_1, region)
            values[marked] = k
        return values

    def hd_transition(self, i, k, up):
        rgb = up[f"t{i:04d}_{k}"]
        pos = self.regions_2x[k]
        cols = np.clip(D2X[pos] - SHIFT, 0, rgb.shape[1] - 1)
        return to_16(rgb[D2Y[pos], cols], self.is_565)

    def hd_overlay(self, words, name, up):
        kinds, colours = overlay_decode(words)
        h, w = kinds.shape
        copy = mask_2x(kinds == K_COPY)
        shadow = mask_2x(kinds == K_SHADOW) & ~copy
        colorize = mask_2x(kinds == K_COLORIZE) & ~copy & ~shadow
        k2 = np.zeros((h * 2, w * 2 + SHIFT), np.uint8)
        c2 = np.zeros(k2.shape, np.uint16)
        sl = (slice(None), slice(SHIFT, SHIFT + w * 2))
        k2[sl][shadow] = K_SHADOW
        k2[sl][colorize] = K_COLORIZE
        k2[sl][copy] = K_COPY
        if name in up:
            c2[sl] = to_16(up[name], self.is_565)
        else:
            k2[k2 == K_COPY] = K_SKIP
        return overlay_encode(k2, c2, W2)

    def build(self, up, is_565_out):
        """The HD tileset, pixels in 565 or 555."""
        same = is_565_out == self.is_565

        def px(values):
            if same:
                return values
            return to_16(to_rgb(values, self.is_565), is_565_out)

        out = TileSet.__new__(TileSet)
        out.transforms = self.ts.transforms
        out.transitions = []
        for i, (frm, to, arrs) in enumerate(self.ts.transitions):
            hd = []
            for k in range(NUM_TRANSITIONS):
                if self.regions[k].size:
                    hd.append(px(self.hd_transition(i, k, up)))
                else:
                    hd.append(np.zeros(0, np.uint16))
            out.transitions.append((frm, to, hd))
        out.tiles = []
        for num, btype, flags, data, hat in self.ts.tiles:
            base = self.hd_base(num, up)
            if not same:
                colour = base >= NUM_TRANSITIONS
                base = base.copy()
                base[colour] = np.maximum(px(base[colour]), NUM_TRANSITIONS)
            hd_hat = self.hd_overlay(hat, f"h{num:05d}", up) if hat is not None else None
            if hd_hat is not None and not same:
                hd_hat = self.convert_overlay(hd_hat, is_565_out)
            out.tiles.append((num, btype, flags, base, hd_hat))
        out.rivers = []
        for i, (transform, data) in enumerate(self.ts.rivers):
            hd = self.hd_overlay(data, f"r{i:04d}", up) if data is not None else None
            if hd is not None and not same:
                hd = self.convert_overlay(hd, is_565_out)
            out.rivers.append((transform, hd))
        out.improvements = []
        for i, (num, data) in enumerate(self.ts.improvements):
            hd = self.hd_overlay(data, f"i{i:04d}", up) if data is not None else None
            if hd is not None and not same:
                hd = self.convert_overlay(hd, is_565_out)
            out.improvements.append((num, hd))
        out.megatiles = self.ts.megatiles
        return out

    def convert_overlay(self, words, is_565_out):
        kinds, colours = overlay_decode(words)
        copy = kinds == K_COPY
        colours = colours.copy()
        colours[copy] = to_16(to_rgb(colours[copy], self.is_565), is_565_out)
        return overlay_encode(kinds, colours, W2)


def check_layout(path):
    """Walks the file as TileSet::QuickLoadMapped does; the engine only takes
    an HD tileset that ends exactly where the walk does."""
    b = Path(path).read_bytes()
    r = Reader(b)

    def skip(n):
        r.o += n

    skip(r.unpack("<H") * 30)
    count, size = r.unpack("<II")
    skip(count * (4 + 4 * size))
    for _ in range(r.unpack("<I")):
        skip(4)
        skip(r.unpack("<H"))
        skip(r.unpack("<H"))
    for _ in range(r.unpack("<H")):
        skip(20)
        skip(r.unpack("<I"))
    for _ in range(r.unpack("<H")):
        skip(2)
        skip(r.unpack("<I"))
    for _ in range(r.unpack("<H")):
        skip(4 * r.unpack("<H"))
    if r.o != len(b):
        raise ValueError(f"{path}: layout ends at {r.o}, file has {len(b)} bytes")


def tiles_dir(data):
    return Path(data) / "default" / "graphics" / "tiles"


def cmd_build(args):
    src = tiles_dir(args.data) / "gtset565.til"
    work = Path(args.work)
    work.mkdir(parents=True, exist_ok=True)
    ts = TileSet(src.read_bytes())
    builder = Builder(ts, is_565=True)
    print(f"{src}: {len(ts.tiles)} base tiles, {len(ts.transitions)} transitions,"
          f" {len(ts.rivers)} river pieces, {len(ts.improvements)} improvements;"
          f" transition regions {[r.size for r in builder.regions]} pixels"
          f" -> {[r.size for r in builder.regions_2x]} at 2x")
    up = Upscaler(args.esrgan, args.model, work)
    builder.collect(up)
    print(f"upscaling {len(up.images)} images"
          f" ({'Real-ESRGAN ' + args.model if args.esrgan else 'Lanczos'}) ...", flush=True)
    result = up.run(args.limit)
    if args.limit:
        for n in up.images:
            result.setdefault(n, Upscaler._lanczos(up.images[n]))
    for name, is_565 in (("gtset565.til", True), ("gtset555.til", False)):
        hd = builder.build(result, is_565)
        hd.write(work / name)
        check_layout(work / name)
        print("wrote", work / name, (work / name).stat().st_size, "bytes")
    return 0


def cmd_install(args):
    out = Path(args.data) / "hd2x"
    out.mkdir(parents=True, exist_ok=True)
    for name in ("gtset565.til", "gtset555.til"):
        shutil.copyfile(Path(args.work) / name, out / name)
        print("installed", out / name)
    return 0


# ---------------------------------------------------------------------------
# Preview: a small map drawn from a tileset file, as the engine draws it
# ---------------------------------------------------------------------------

def draw_overlay(canvas, words, x, y, is_565):
    kinds, colours = overlay_decode(words)
    h, w = kinds.shape
    h = min(h, canvas.shape[0] - y)
    w = min(w, canvas.shape[1] - x)
    k = kinds[:h, :w]
    region = canvas[y:y + h, x:x + w]
    rgb = to_rgb(colours[:h, :w], is_565)
    region[k == K_SHADOW] = region[k == K_SHADOW] // 2
    region[k == K_COPY] = rgb[k == K_COPY]


def cmd_preview(args):
    data = Path(args.til).read_bytes()
    ts = TileSet(data)
    is_565 = "565" in Path(args.til).name
    scale = args.scale
    w, h, head = (W1, H1, HEAD1) if scale == 1 else (W2, H2, HEAD2)
    dy, dx = diamond(w, h, head)
    pitch_x, pitch_y = 96 * scale, 24 * scale
    tiles = {num: (d, hat) for num, _, _, d, hat in ts.tiles}
    by_set = {}
    for num in tiles:
        if num % 100 not in (99,) and num < 2400:
            by_set.setdefault(num // 100, []).append(num)
    layout = ["OOOOOOOO", "OOCCCOOO", "OCPGGCOO", "CPGFFGCO", "CGMMFGPC",
              "PGMMGDDC", "GGFGPDDO", "SSGGPPCO", "SSPGGCOO", "OCCCOOOO"]
    sets = {"G": 4, "P": 9, "F": 7, "M": 8, "D": 5, "S": 6, "O": 10, "C": 13}
    rng = np.random.default_rng(7)
    cols, rows = len(layout[0]), len(layout)
    canvas = np.zeros((rows * pitch_y + 72 * scale, cols * pitch_x + pitch_x, 3), np.uint8)
    placed = []
    for r, line in enumerate(layout):
        for c, ch in enumerate(line):
            # tiles without transition marks, so that no transitions are needed
            choices = [n for n in by_set.get(sets[ch], []) if (tiles[n][0] >= 4).all()]
            if not choices:
                continue
            num = int(rng.choice(choices))
            x = c * pitch_x + (r % 2) * pitch_x // 2
            y = r * pitch_y
            canvas[y + head + dy, x + dx] = to_rgb(tiles[num][0], is_565)
            placed.append((num, x, y))
    for num, x, y in placed:                   # hats over all ground, back to front
        hat = tiles[num][1]
        if hat is not None:
            draw_overlay(canvas, hat, x, y, is_565)
    Image.fromarray(canvas).save(args.out)
    print("wrote", args.out, canvas.shape[1], "x", canvas.shape[0])
    return 0


def main():
    p = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    sub = p.add_subparsers(dest="cmd", required=True)
    b = sub.add_parser("build")
    b.add_argument("data")
    b.add_argument("work")
    b.add_argument("--esrgan", help="path of realesrgan-ncnn-vulkan.exe")
    b.add_argument("--model", default="realesrgan-x4plus")
    b.add_argument("--limit", type=int, help="upscale only the first N images with --esrgan (testing)")
    i = sub.add_parser("install")
    i.add_argument("work")
    i.add_argument("data")
    v = sub.add_parser("preview")
    v.add_argument("til")
    v.add_argument("out")
    v.add_argument("--scale", type=int, default=1, choices=(1, 2))
    args = p.parse_args()
    return {"build": cmd_build, "install": cmd_install, "preview": cmd_preview}[args.cmd](args)


if __name__ == "__main__":
    sys.exit(main())
