"""HD sprites: the map's sprite files (.spr) redrawn at twice the size.

usage:
  sprites.py info SPR...
  sprites.py roundtrip SPR...                      (decode + encode at 1x, compare)
  sprites.py build DATA_DIR WORK_DIR [--kinds GC,GG,...] [--only NAMES]
                   [--esrgan EXE] [--model NAME] [--batch N] [--sheets]
  sprites.py install WORK_DIR DATA_DIR
  sprites.py dump SPR OUT_DIR [--max N]           (frames as PNG, for checking)

build    reads DATA_DIR/default/graphics/sprites/G*.SPR and writes
         WORK_DIR/sprites/<same name>, the same sprite file at 2x: frames twice
         the size, hot points, shield points and move deltas doubled. The
         colours are upscaled with Real-ESRGAN when --esrgan gives the path of
         realesrgan-ncnn-vulkan.exe (not bundled; realesrgan-x4plus is run at
         4x, then reduced to 2x with Lanczos), else with Lanczos and light
         sharpening. The outline (alpha) is enlarged smoothly (bilinear) and
         becomes feathered pixels at the edge, the shadow is enlarged with
         smooth outlines. Finished files are skipped, so a build can be stopped
         and restarted. The mini frames of an HD file (half its size, drawn at
         the smallest zoom) are the original full size frames.
install  copies WORK_DIR/sprites/*.SPR to DATA_DIR/hd2x/sprites/, where the
         game loads them with UIScale=2 and the HD tileset (see doc/HIGHRES.md,
         "HD sprites").

The files are made from your own copy of the game: never commit or share
them.

File format (gfx/spritesys/spritefile.cpp): a header (tag 'SPRF', version,
for version 2.1 a compression word, the file type), then by type: unit and
city files (type 4 and 8): 17 offsets (16 actions and the shield points), the
sprite and animation of every action present, in order, shield points for 5
actions x 5 facings, has-death and has-directional flags; goods (type 7): one
offset, a present flag, sprite, animation; effects (type 6): two of (present
flag, sprite, anim-present flag, animation).
A sprite is normal (type 0: width, height, hot point, first frame, frame
count, size tables, frames, mini frames) or faced (type 1: 5 facings, a hot
point per facing). Frames are compressed with LZW1 in version 2.1 (each with
its uncompressed size in front), mini frames are not compressed.
A frame: [height][row table: offset of each row in words, 0xFFFF empty]
[rows of runs]. A run is a tag (kind << 8 | length) and, for copy and
feathered runs, pixels: 0x0A transparent, 0x0C copy (565 pixels), 0x0E
shadow, 0x0F one feathered pixel (alpha in the low byte). The last run of a
row has 0xF000 set.
"""

import argparse
import shutil
import struct
import subprocess
import sys
import tempfile
import time

sys.dont_write_bytecode = True

from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))

SPRF_TAG = 0x53505246
V0, V1, V2 = 0x00010003, 0x00020000, 0x00020001
TYPE_EFFECT, TYPE_GOOD, TYPE_UNIT, TYPE_CITY = 6, 7, 4, 8
ACTION_MAX = 16
UNITACTION_MAX = 5
NUM_FACINGS = 5
SPRITE_NORMAL, SPRITE_FACED = 0, 1

RUN_SKIP, RUN_COPY, RUN_SHADOW, RUN_FEATHER = 0x0A, 0x0C, 0x0E, 0x0F
EOLN = 0xF000
EMPTY_ROW = 0xFFFF
MAX_RUN = 0xFF

# pixel kinds in a decoded frame
K_NONE, K_COPY, K_SHADOW, K_FEATHER = 0, 1, 2, 3


# ---------------------------------------------------------------------------
# LZW1 (SpriteFile::CompressData_LZW1 / DeCompressData_LZW1)
# ---------------------------------------------------------------------------

def lzw1_decompress(src, actual):
    if src[0] == 1:
        return bytes(src[4:4 + actual])
    out = bytearray()
    p, n = 4, len(src)
    ctl = bits = 0
    while p < n:
        if bits == 0:
            ctl = src[p] | (src[p + 1] << 8)
            p += 2
            bits = 16
        if ctl & 1:
            off = ((src[p] & 0xF0) << 4) + src[p + 1]
            ln = 1 + (src[p] & 0x0F)
            p += 2
            s = len(out) - off
            for k in range(ln):
                out.append(out[s + k])
        else:
            out.append(src[p])
            p += 1
        ctl >>= 1
        bits -= 1
    if len(out) != actual:
        raise ValueError(f"LZW1: {len(out)} bytes decoded, {actual} expected")
    return bytes(out)


def lzw1_compress(src):
    """The engine's compressor (Ross Williams' LZRW1), output byte for byte.
    The engine leaves its hash table uninitialised; here it starts empty,
    which is what the original files show."""
    src = bytes(src)
    n = len(src)
    out = bytearray(b"\0\0\0\0\0\0")       # flag (4 bytes), first control word
    p_control = 4
    control = 0
    control_bits = 0
    hash_ = {}
    p = 0
    max1 = n - 16
    limit = n                               # p_dst_post: overrun if the output passes the input size
    while True:
        if len(out) > limit:
            return b"\x01\0\0\0" + src
        if p == n:
            break
        literal = True
        if p <= max1:
            index = ((40543 * ((((src[p] << 4) ^ src[p + 1]) << 4) ^ src[p + 2])) >> 4) & 0xFFF
            q = hash_.get(index)
            hash_[index] = p
            if q is not None:
                offset = p - q
                if 0 < offset <= 4095 and src[q] == src[p] and src[q + 1] == src[p + 1] and src[q + 2] == src[p + 2]:
                    ln = 3
                    while ln < 16 and src[q + ln] == src[p + ln]:
                        ln += 1
                    out.append(((offset & 0xF00) >> 4) + (ln - 1))
                    out.append(offset & 0xFF)
                    p += ln
                    control = (control >> 1) | 0x8000
                    control_bits += 1
                    literal = False
        if literal:
            out.append(src[p])
            p += 1
            control >>= 1
            control_bits += 1
        if control_bits == 16:
            out[p_control] = control & 0xFF
            out[p_control + 1] = control >> 8
            p_control = len(out)
            out += b"\0\0"
            control = control_bits = 0
    control >>= 16 - control_bits
    out[p_control] = control & 0xFF
    out[p_control + 1] = (control >> 8) & 0xFF
    if p_control + 2 == len(out):
        del out[-2:]
    return bytes(out)


def lzw1_store(src):
    """Stored without compression (flag 1): the engine copies it as it is."""
    return b"\x01\0\0\0" + bytes(src)


# ---------------------------------------------------------------------------
# Reading and writing .spr files
# ---------------------------------------------------------------------------

class Reader:
    def __init__(self, data):
        self.b = data
        self.o = 0

    def u16(self):
        v = struct.unpack_from("<H", self.b, self.o)[0]
        self.o += 2
        return v

    def u32(self):
        v = struct.unpack_from("<I", self.b, self.o)[0]
        self.o += 4
        return v

    def i32(self):
        v = struct.unpack_from("<i", self.b, self.o)[0]
        self.o += 4
        return v

    def u32s(self, n):
        v = list(struct.unpack_from(f"<{n}I", self.b, self.o))
        self.o += 4 * n
        return v

    def raw(self, n):
        if self.o + n > len(self.b):
            raise ValueError("file ends early")
        v = self.b[self.o:self.o + n]
        self.o += n
        return v


class Writer:
    def __init__(self):
        self.b = bytearray()

    def u16(self, v):
        self.b += struct.pack("<H", v)

    def u32(self, v):
        self.b += struct.pack("<I", v & 0xFFFFFFFF)

    def i32(self, v):
        self.b += struct.pack("<i", v)

    def raw(self, v):
        self.b += v

    def pos(self):
        return len(self.b)


class Sprite:
    """kind SPRITE_NORMAL or SPRITE_FACED; frames[f][i] / minis[f][i]: frame
    data as uint16 arrays (f: facing, one for normal sprites); hot: hot
    points, one per facing."""

    def __init__(self):
        self.kind = SPRITE_NORMAL
        self.width = self.height = 0
        self.hot = []
        self.first = 0
        self.frames = []
        self.minis = []

    @property
    def num_frames(self):
        return len(self.frames[0]) if self.frames else 0


class Anim:
    def __init__(self):
        self.type = 0
        self.playback = 0
        self.delay = 0
        self.frames = []
        self.deltas = []
        self.transp = []


def words(raw):
    return np.frombuffer(bytes(raw[:len(raw) // 2 * 2]), "<u2").copy()


class SprFile:
    def __init__(self):
        self.version = V2
        self.compression = 1
        self.ftype = TYPE_UNIT
        self.unit = None      # (offsets, {action: (sprite, anim)}, shield[5][5], has_death, has_directional)
        self.good = None      # (offsets, [(present, sprite, anim)])
        self.effect = None    # [(present, sprite, anim_present, anim)] x 2

    # -- reading ---------------------------------------------------------------

    @classmethod
    def load(cls, path):
        f = cls()
        f.parse(Path(path).read_bytes(), Path(path).name)
        return f

    def parse(self, data, name=""):
        r = Reader(data)
        if r.u32() != SPRF_TAG:
            raise ValueError("not a sprite file")
        self.version = r.u32()
        if self.version not in (V0, V1, V2):
            raise ValueError(f"unsupported sprite file version {self.version:#x}")
        if self.version == V2:
            self.compression = r.u32()
        self.ftype = r.u32()
        # The engine reads a file by the group it loads it for (the name:
        # GU, GC units and cities, GG goods, GX effects), not by its type
        # word, which some goods files have wrong (24).
        group = {"GU": TYPE_UNIT, "GC": TYPE_CITY, "GG": TYPE_GOOD, "GX": TYPE_EFFECT}.get(name[:2].upper(), self.ftype)
        if group in (TYPE_UNIT, TYPE_CITY) and self.version == V0:
            # SpriteFile::ReadFull_v13: 5 offsets, then per unit action a
            # present flag and sprite + animation, then the old fire points
            # and move offsets (kept as they are), shield points, flags.
            offsets = [r.i32() for _ in range(UNITACTION_MAX)]
            actions = {}
            for i in range(UNITACTION_MAX):
                if r.u32():
                    actions[i] = (self.read_sprite(r), self.read_anim(r))
            extra = r.raw(2 + 8 * 8 * NUM_FACINGS + 2 + 8 * 8 * NUM_FACINGS + 8 * NUM_FACINGS)
            shield = [[(r.i32(), r.i32()) for _ in range(NUM_FACINGS)] for _ in range(UNITACTION_MAX)]
            self.unit = (offsets, actions, shield, r.u16(), r.u16(), extra)
        elif group in (TYPE_UNIT, TYPE_CITY):
            offsets = [r.i32() for _ in range(ACTION_MAX + 1)]
            actions = {}
            for i in range(ACTION_MAX):
                if offsets[i] > 0:
                    if r.o != offsets[i]:
                        raise ValueError(f"action {i} at {r.o}, offset says {offsets[i]}")
                    actions[i] = (self.read_sprite(r), self.read_anim(r))
            if r.o != offsets[ACTION_MAX]:
                raise ValueError("shield points not where the offset says")
            shield = [[(r.i32(), r.i32()) for _ in range(NUM_FACINGS)] for _ in range(UNITACTION_MAX)]
            self.unit = (offsets, actions, shield, r.u16(), r.u16(), None)
        elif group == TYPE_GOOD:
            offsets = [r.u32()]
            entries = []
            present = r.u32()
            if present:
                entries.append((present, self.read_sprite(r), self.read_anim(r)))
            else:
                entries.append((present, None, None))
            self.good = (offsets, entries)
        elif group == TYPE_EFFECT:
            entries = []
            for _ in range(2):
                present = r.u32()
                if not present:
                    entries.append((present, None, 0, None))
                    continue
                s = self.read_sprite(r)
                anim_present = r.u32()
                a = self.read_anim(r) if anim_present else None
                entries.append((present, s, anim_present, a))
            self.effect = entries
        else:
            raise ValueError(f"unsupported file type {self.ftype}")
        if r.o != len(data):
            raise ValueError(f"{len(data) - r.o} bytes left over")

    def read_frame(self, r, size):
        if self.version == V2:
            actual = r.u32()
            return words(lzw1_decompress(r.raw(size), actual))
        return words(r.raw(size))

    def read_sprite(self, r):
        s = Sprite()
        s.kind = r.u16()
        s.width, s.height = r.u16(), r.u16()
        nf = NUM_FACINGS if s.kind == SPRITE_FACED else 1
        if s.kind not in (SPRITE_NORMAL, SPRITE_FACED):
            raise ValueError(f"sprite type {s.kind}")
        s.hot = [(r.i32(), r.i32()) for _ in range(nf)]
        s.first = r.u16()
        n = r.u16()
        tables = [(r.u32s(n), r.u32s(n)) for _ in range(nf)]
        if s.kind == SPRITE_NORMAL:
            ss, ms = tables[0]
            s.frames = [[self.read_frame(r, ss[i]) for i in range(n)]]
            s.minis = [[words(r.raw(ms[i])) for i in range(n)]]
        else:
            for ss, ms in tables:
                s.frames.append([self.read_frame(r, ss[i]) for i in range(n)])
                s.minis.append([words(r.raw(ms[i])) for i in range(n)])
        return s

    @staticmethod
    def read_anim(r):
        a = Anim()
        a.type = r.u16()
        n = r.u16()
        a.playback = r.u16()
        a.delay = r.u16()
        a.frames = [r.u16() for _ in range(n)]
        a.deltas = [(r.i32(), r.i32()) for _ in range(n)]
        a.transp = [r.u16() for _ in range(n)]
        return a

    # -- writing ---------------------------------------------------------------

    def sprites(self):
        if self.unit:
            return [s for s, _ in self.unit[1].values()]
        if self.good:
            return [s for _, s, _ in self.good[1] if s]
        return [s for _, s, _, _ in self.effect if s]

    def anims(self):
        if self.unit:
            return [a for _, a in self.unit[1].values()]
        if self.good:
            return [a for _, _, a in self.good[1] if a]
        return [a for _, _, _, a in self.effect if a]

    def serialise(self, compress=lzw1_compress):
        w = Writer()
        w.u32(SPRF_TAG)
        w.u32(self.version)
        if self.version == V2:
            w.u32(self.compression)
        w.u32(self.ftype)
        if self.unit and self.version == V0:
            _, actions, shield, death, directional, extra = self.unit
            start = w.pos()
            offsets = [-1] * UNITACTION_MAX
            w.raw(b"\0" * 4 * UNITACTION_MAX)
            for i in range(UNITACTION_MAX):
                w.u32(1 if i in actions else 0)
                if i in actions:
                    offsets[i] = w.pos()
                    self.write_sprite(w, actions[i][0], compress)
                    self.write_anim(w, actions[i][1])
            w.raw(extra)
            for row in shield:
                for x, y in row:
                    w.i32(x)
                    w.i32(y)
            w.u16(death)
            w.u16(directional)
            w.b[start:start + 4 * UNITACTION_MAX] = struct.pack(f"<{UNITACTION_MAX}i", *offsets)
        elif self.unit:
            _, actions, shield, death, directional, _ = self.unit
            start = w.pos()
            offsets = [-1] * (ACTION_MAX + 1)
            w.raw(b"\0" * 4 * (ACTION_MAX + 1))
            for i in range(ACTION_MAX):
                if i in actions:
                    offsets[i] = w.pos()
                    self.write_sprite(w, actions[i][0], compress)
                    self.write_anim(w, actions[i][1])
            offsets[ACTION_MAX] = w.pos()
            for row in shield:
                for x, y in row:
                    w.i32(x)
                    w.i32(y)
            w.u16(death)
            w.u16(directional)
            w.b[start:start + 4 * (ACTION_MAX + 1)] = struct.pack(f"<{ACTION_MAX + 1}i", *offsets)
        elif self.good:
            # The offset (where the sprite starts, which does not change at
            # 2x) is written back as it was: some tools left it 0.
            offsets, entries = self.good
            w.u32(offsets[0])
            for present, s, a in entries:
                w.u32(present)
                if present:
                    self.write_sprite(w, s, compress)
                    self.write_anim(w, a)
        else:
            for present, s, anim_present, a in self.effect:
                w.u32(present)
                if present:
                    self.write_sprite(w, s, compress)
                    w.u32(anim_present)
                    if anim_present:
                        self.write_anim(w, a)
        return bytes(w.b)

    def write_sprite(self, w, s, compress):
        w.u16(s.kind)
        w.u16(s.width)
        w.u16(s.height)
        for x, y in s.hot:
            w.i32(x)
            w.i32(y)
        w.u16(s.first)
        w.u16(s.num_frames)
        packed = []
        for frames in s.frames:
            out = []
            for fr in frames:
                raw = fr.astype("<u2").tobytes()
                out.append((len(raw), compress(raw) if self.version == V2 else raw))
            packed.append(out)
        for out, minis in zip(packed, s.minis):
            for _, c in out:
                w.u32(len(c))
            for m in minis:
                w.u32(m.size * 2)
        for out, minis in zip(packed, s.minis):
            for actual, c in out:
                if self.version == V2:
                    w.u32(actual)
                w.raw(c)
            for m in minis:
                w.raw(m.astype("<u2").tobytes())

    @staticmethod
    def write_anim(w, a):
        n = len(a.frames)
        w.u16(a.type)
        w.u16(n)
        w.u16(a.playback)
        w.u16(a.delay)
        for v in a.frames:
            w.u16(v)
        for x, y in a.deltas:
            w.i32(x)
            w.i32(y)
        for v in a.transp:
            w.u16(v)


# ---------------------------------------------------------------------------
# Frames: run-length rows <-> pixel arrays
# ---------------------------------------------------------------------------

def decode_frame(fr, width, height):
    """-> (kinds, pixels, alphas): (height, width) arrays. Kinds K_*, pixels
    the 16-bit colours of copy and feathered pixels, alphas of feathered."""
    kinds = np.zeros((height, width), np.uint8)
    pix = np.zeros((height, width), np.uint16)
    alpha = np.zeros((height, width), np.uint8)
    if fr.size == 0:
        return kinds, pix, alpha
    h = int(fr[0])
    table = fr[1:1 + h]
    data = fr[1 + h:]
    for y in range(min(h, height)):
        if table[y] == EMPTY_ROW:
            continue
        r = int(table[y])
        x = 0
        while True:
            tag = int(data[r])
            r += 1
            kind, n = (tag >> 8) & 0x0F, tag & 0xFF
            if kind == RUN_SKIP:
                x += n
            elif kind == RUN_COPY:
                m = max(0, min(n, width - x))
                kinds[y, x:x + m] = K_COPY
                pix[y, x:x + m] = data[r:r + m]
                r += n
                x += n
            elif kind == RUN_SHADOW:
                kinds[y, x:x + n] = K_SHADOW
                x += n
            elif kind == RUN_FEATHER:
                if x < width:
                    kinds[y, x] = K_FEATHER
                    pix[y, x] = data[r]
                    alpha[y, x] = n
                r += 1
                x += 1
            else:
                raise ValueError(f"bad run tag {tag:#06x} in row {y}")
            if tag & EOLN:
                break
    return kinds, pix, alpha


def encode_frame(kinds, pix, alpha):
    """The run-length frame for pixel arrays, as spriteutils_RGB32ToEncoded
    writes it (runs longer than 255 are split, which the original encoder
    never needed). Colours are written as given: the encoder turns 0 into 1
    (0 would read as transparent), callers do that themselves."""
    height, width = kinds.shape
    table = []
    data = []
    for y in range(height):
        k = kinds[y]
        if not k.any():
            table.append(EMPTY_ROW)
            continue
        if len(data) >= EMPTY_ROW:
            raise ValueError("frame too large for 16-bit row offsets")
        table.append(len(data))
        x = 0
        row = []
        while x < width:
            kind = int(k[x])
            if kind == K_FEATHER:
                row.append([(RUN_FEATHER << 8) | int(alpha[y, x]), int(pix[y, x])])
                x += 1
                continue
            end = x + 1
            while end < width and k[end] == kind and end - x < MAX_RUN:
                end += 1
            if kind == K_NONE:
                row.append([(RUN_SKIP << 8) | (end - x)])
            elif kind == K_SHADOW:
                row.append([(RUN_SHADOW << 8) | (end - x)])
            else:
                row.append([(RUN_COPY << 8) | (end - x)] + pix[y, x:end].tolist())
            x = end
        row[-1][0] |= EOLN
        for run in row:
            data.extend(run)
    return np.array([height] + table + data, np.uint16)


# ---------------------------------------------------------------------------
# info, roundtrip
# ---------------------------------------------------------------------------

def items_of(f):
    """(action, sprite, anim) of every sprite in a file."""
    if f.unit:
        return [(i, s, a) for i, (s, a) in sorted(f.unit[1].items())]
    if f.good:
        return [(0, s, a) for _, s, a in f.good[1] if s]
    return [(i, s, a) for i, (_, s, _, a) in enumerate(f.effect) if s]


def expand(paths):
    """Files, and the G*.SPR files of folders."""
    out = []
    for p in map(Path, paths):
        out += sorted(q for q in p.iterdir() if q.suffix.lower() == ".spr") if p.is_dir() else [p]
    return out


def cmd_info(args):
    for p in expand(args.files):
        f = SprFile.load(p)
        print(f"{Path(p).name}: version {f.version:#x} type {f.ftype}")
        if f.unit:
            print("  actions", sorted(f.unit[1]), "death", f.unit[3], "directional", f.unit[4],
                  "shield", f.unit[2][2][:2])
        for i, s, a in items_of(f):
            print(f"  [{i}] {'faced' if s.kind else 'normal'} {s.width}x{s.height} frames {s.num_frames}"
                  f" first {s.first} hot {s.hot[0]}"
                  + (f" anim {len(a.frames)} frames {a.frames[:8]}, deltas {a.deltas[:3]}" if a else ""))


def cmd_roundtrip(args):
    bad = 0
    files = expand(args.files)
    for p in files:
        data = Path(p).read_bytes()
        try:
            f = SprFile()
            f.parse(data, Path(p).name)
            # re-encode every frame from its pixels
            for s in f.sprites():
                for frames, minis in zip(s.frames, s.minis):
                    for lst, (w, h) in ((frames, (s.width, s.height)), (minis, (s.width // 2, s.height // 2))):
                        for i, fr in enumerate(lst):
                            # The original tool left a few words of whatever
                            # was in its buffer after most frames (padding to
                            # 8 words, mostly); the runs must be identical,
                            # that tail is kept as it is.
                            enc = encode_frame(*decode_frame(fr, w, h))
                            if not np.array_equal(enc, fr[:enc.size]):
                                raise ValueError(f"frame re-encoded differently ({fr.size} / {enc.size} words)")
                            lst[i] = np.concatenate([enc, fr[enc.size:]])
            out = f.serialise()
        except ValueError as e:
            print(f"{Path(p).name}: FAILED: {e}")
            bad += 1
            continue
        if out == data:
            print(f"{Path(p).name}: identical ({len(data)} bytes)")
        else:
            diff = next((i for i in range(min(len(out), len(data))) if out[i] != data[i]), min(len(out), len(data)))
            print(f"{Path(p).name}: DIFFERENT ({len(out)} vs {len(data)} bytes, first difference at {diff})")
            bad += 1
    print(f"{len(files) - bad} of {len(files)} identical")
    return 1 if bad else 0


# ---------------------------------------------------------------------------
# 2x
# ---------------------------------------------------------------------------

A_MIN, A_MAX = 20, 235      # alpha at 2x: below is transparent, above opaque, between feathered
CELL_PAD = 8                # pixels between frames on a sheet


def frame_rgba(fr, w, h):
    """A frame as (rgb with holes filled, alpha 0..255, shadow mask)."""
    from terrain import fill_holes, to_rgb
    kinds, pix, alpha = decode_frame(fr, w, h)
    known = (kinds == K_COPY) | (kinds == K_FEATHER)
    a = np.where(kinds == K_COPY, 255, np.where(kinds == K_FEATHER, alpha, 0)).astype(np.uint8)
    rgb = to_rgb(pix, True).reshape(h, w, 3)
    if known.any():
        rgb = fill_holes(rgb, known)
    return rgb, a, kinds == K_SHADOW


def sheet_of(rgbs):
    """Frames of one animation side by side (a grid), each in a cell with
    CELL_PAD pixels of its own edge colours around it, so that the upscaler
    sees all of them at once and draws them alike."""
    h, w = rgbs[0].shape[:2]
    cw, ch = w + 2 * CELL_PAD, h + 2 * CELL_PAD
    cols = max(1, int(np.ceil(np.sqrt(len(rgbs)))))
    rows = (len(rgbs) + cols - 1) // cols
    sheet = np.zeros((rows * ch, cols * cw, 3), np.uint8)
    for i, rgb in enumerate(rgbs):
        y, x = (i // cols) * ch, (i % cols) * cw
        sheet[y:y + ch, x:x + cw] = np.pad(rgb, ((CELL_PAD, CELL_PAD), (CELL_PAD, CELL_PAD), (0, 0)), mode="edge")
    return sheet, cols


def cut_sheet(big, n, cols, w, h):
    cw, ch = 2 * (w + 2 * CELL_PAD), 2 * (h + 2 * CELL_PAD)
    out = []
    for i in range(n):
        y, x = (i // cols) * ch + 2 * CELL_PAD, (i % cols) * cw + 2 * CELL_PAD
        out.append(big[y:y + 2 * h, x:x + 2 * w])
    return out


def frame_2x(rgb2, a1, shadow1):
    """The 2x frame for upscaled colours and the 1x alpha and shadow."""
    from PIL import Image
    from terrain import to_16
    h, w = a1.shape
    a2 = np.asarray(Image.fromarray(a1).resize((2 * w, 2 * h), Image.BILINEAR)).astype(np.int32)
    s2 = np.asarray(Image.fromarray(shadow1.astype(np.uint8) * 255).resize((2 * w, 2 * h), Image.BILINEAR)).astype(np.int32)
    kinds = np.zeros((2 * h, 2 * w), np.uint8)
    kinds[s2 >= 128] = K_SHADOW
    edge = (a2 >= A_MIN) & (a2 <= A_MAX)
    kinds[a2 > A_MAX] = K_COPY
    # the edge between art and ground: feathered; between art and its own
    # shadow: art or shadow, whichever covers more of the pixel
    near_shadow = s2 > 12
    kinds[edge & ~near_shadow] = K_FEATHER
    kinds[edge & near_shadow & (a2 >= s2)] = K_COPY
    kinds[edge & near_shadow & (a2 < s2)] = K_SHADOW
    pix = to_16(rgb2, True)
    pix[pix == 0] = 1
    alpha = np.clip(a2, 0, 255).astype(np.uint8)
    return kinds, pix, alpha


def scale_points(points, k=2):
    return [(x * k, y * k) for x, y in points]


def make_hd(f, upscaled):
    """f (an SprFile) at 2x, in place; upscaled[(sprite index, facing)] is the
    list of 2x RGB frames of that animation."""
    for si, s in enumerate(f.sprites()):
        w, h = s.width, s.height
        new_frames = []
        for fi, frames in enumerate(s.frames):
            out = []
            for i, fr in enumerate(frames):
                _, a1, sh1 = frame_rgba(fr, w, h)
                out.append(encode_frame(*frame_2x(upscaled[(si, fi)][i], a1, sh1)))
            new_frames.append(out)
        # mini frames: half the HD size, which is the original frame
        s.minis = [[fr.copy() for fr in frames] for frames in s.frames]
        s.frames = new_frames
        s.width, s.height = 2 * w, 2 * h
        s.hot = scale_points(s.hot)
    for a in f.anims():
        a.deltas = scale_points(a.deltas)
    if f.unit:
        offsets, actions, shield, death, directional, extra = f.unit
        f.unit = (offsets, actions, [scale_points(row) for row in shield], death, directional, extra)
    return f


def collect(f, key, up, per_frame=False):
    """Adds the sheets of every animation of f to the upscaler (or every
    frame on its own, per_frame); returns what is needed to cut them again."""
    jobs = []
    for si, s in enumerate(f.sprites()):
        for fi, frames in enumerate(s.frames):
            rgbs = [frame_rgba(fr, s.width, s.height)[0] for fr in frames]
            groups = [[i] for i in range(len(rgbs))] if per_frame else [list(range(len(rgbs)))]
            for g in groups:
                sheet, cols = sheet_of([rgbs[i] for i in g])
                name = f"{key}_{si}_{fi}_{g[0]}"
                up.add(name, sheet)
                jobs.append((name, (si, fi), len(g), cols, s.width, s.height))
    return jobs


def cut_all(result, jobs):
    """{(sprite, facing): [2x frames]} from the upscaled sheets, in order."""
    out = {}
    for name, key, n, cols, w, h in jobs:
        out.setdefault(key, []).extend(cut_sheet(result[name], n, cols, w, h))
    return out


def sprites_dir(data):
    return Path(data) / "default" / "graphics" / "sprites"


def cmd_build(args):
    from terrain import Upscaler
    out_dir = Path(args.work) / "sprites"
    out_dir.mkdir(parents=True, exist_ok=True)
    kinds = tuple(k.strip().upper() for k in args.kinds.split(","))
    files = [p for p in expand([sprites_dir(args.data)]) if p.name[:2].upper() in kinds]
    if args.only:
        only = {n.strip().upper() for n in args.only.split(",")}
        files = [p for p in files if p.stem.upper() in only or p.name.upper() in only]
    todo = [p for p in files if not (out_dir / p.name.upper()).exists()
            and not (out_dir / (p.name.upper() + ".skip")).exists()]
    print(f"{len(files)} files, {len(files) - len(todo)} done, {len(todo)} to build"
          f" ({'Real-ESRGAN ' + args.model if args.esrgan else 'Lanczos'})", flush=True)
    t0 = time.time()
    pixels_done = 0
    for b in range(0, len(todo), args.batch):
        batch = todo[b:b + args.batch]
        up = Upscaler(args.esrgan, args.model, args.work)
        loaded = []
        for p in batch:
            try:
                f = SprFile.load(p)
            except ValueError as e:
                print(f"{p.name}: skipped ({e})")
                continue
            loaded.append((p, f, collect(f, p.stem.upper(), up, not args.sheets)))
        pixels = sum(im.shape[0] * im.shape[1] for im in up.images.values())
        t1 = time.time()
        result = up.run()
        t_up = time.time() - t1
        for p, f, jobs in loaded:
            upscaled = cut_all(result, jobs)
            try:
                make_hd(f, upscaled)
            except ValueError as e:
                # no HD version (the game draws the original): noted, so
                # that a new run does not try again
                print(f"{p.name}: no HD version ({e})")
                (out_dir / (p.name.upper() + ".skip")).write_text(f"{e}\n")
                continue
            data = f.serialise(compress=lzw1_store)
            check = SprFile()
            check.parse(data, p.name)
            tmp = out_dir / (p.name.upper() + ".tmp")
            tmp.write_bytes(data)
            tmp.replace(out_dir / p.name.upper())
        pixels_done += pixels
        el = time.time() - t0
        print(f"  {b + len(batch)}/{len(todo)}: {len(loaded)} files, {pixels / 1e6:.2f} Mpixels upscaled in {t_up:.1f} s;"
              f" {el:.0f} s so far, {pixels_done / max(el, 1e-6) / 1e6:.3f} Mpixels/s", flush=True)
    print(f"done in {time.time() - t0:.0f} s")
    return 0


def cmd_install(args):
    src = Path(args.work) / "sprites"
    out = Path(args.data) / "hd2x" / "sprites"
    out.mkdir(parents=True, exist_ok=True)
    n = 0
    for p in sorted(src.glob("*.SPR")):
        shutil.copyfile(p, out / p.name)
        n += 1
    print(f"installed {n} files in {out}")
    return 0


def cmd_dump(args):
    """Frames of a sprite file as PNG (RGBA, shadow as translucent black)."""
    from PIL import Image
    from terrain import to_rgb
    out = Path(args.out)
    out.mkdir(parents=True, exist_ok=True)
    f = SprFile.load(args.file)
    for si, s in enumerate(f.sprites()):
        for fi, frames in enumerate(s.frames):
            for i, fr in enumerate(frames[:args.max]):
                kinds, pix, alpha = decode_frame(fr, s.width, s.height)
                rgba = np.zeros((s.height, s.width, 4), np.uint8)
                rgba[..., :3] = to_rgb(pix, True).reshape(s.height, s.width, 3)
                rgba[..., 3] = np.where(kinds == K_COPY, 255, np.where(kinds == K_FEATHER, alpha, 0))
                rgba[kinds == K_SHADOW] = (0, 0, 0, 96)
                Image.fromarray(rgba, "RGBA").save(out / f"{Path(args.file).stem.lower()}_{si}_{fi}_{i:02d}.png")
    return 0


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)
    p = sub.add_parser("info")
    p.add_argument("files", nargs="+")
    p.set_defaults(func=cmd_info)
    p = sub.add_parser("roundtrip")
    p.add_argument("files", nargs="+")
    p.set_defaults(func=cmd_roundtrip)
    p = sub.add_parser("build")
    p.add_argument("data")
    p.add_argument("work")
    p.add_argument("--kinds", default="GC,GG,GX,GU", help="file name prefixes (default GC,GG,GX,GU)")
    p.add_argument("--only", help="comma separated names (GU005,...)")
    p.add_argument("--esrgan", help="path of realesrgan-ncnn-vulkan.exe")
    p.add_argument("--model", default="realesrgan-x4plus")
    p.add_argument("--batch", type=int, default=20, help="files per upscaler run")
    p.add_argument("--sheets", action="store_true",
                   help="upscale all frames of an animation on one sheet (default: every frame on its own,"
                        " which measured as steady)")
    p.set_defaults(func=cmd_build)
    p = sub.add_parser("install")
    p.add_argument("work")
    p.add_argument("data")
    p.set_defaults(func=cmd_install)
    p = sub.add_parser("dump")
    p.add_argument("file")
    p.add_argument("out")
    p.add_argument("--max", type=int, default=100)
    p.set_defaults(func=cmd_dump)
    args = ap.parse_args()
    return args.func(args) or 0


if __name__ == "__main__":
    sys.exit(main())
