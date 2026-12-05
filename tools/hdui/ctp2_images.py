"""Read Call to Power II UI images: ZFS archives, RIM images and TGA files.

The game's interface art is stored as 16-bit RIM records inside ZFS archives
(ctp2_data/default/graphics/pictures/pic565.zfs, patterns/pat565.zfs) and as
loose TGA files next to them. This module reads both into RGB numpy arrays.

Formats, as read by the engine:
  ZFS  gs/fileio/prjfile.cpp   header "ZFS3", tables of 100 entries
                               {name[16], offset, rnum, size, time, flags}
  RIM  ui/aui_ctp2/c3imageformats.cpp, gfx/gfx_utils/rimutils.h
                               header "RIMF", version 1, width, height,
                               pitch, flags (bit 0: 565, else 555), pixels

Only reads the user's own installed game files; never writes into them.
"""

import struct
from pathlib import Path

import numpy as np
from PIL import Image

ZFS_HEADER = struct.Struct("<4s6i")     # tag, version, max_name, max_entries, num, key, dtable_head
ZFS_ENTRY = struct.Struct("<16s5I")     # name, offset, rnum, size, time, flags
ZFS_ENTRIES_PER_TABLE = 100
ZFS_FLAG_DELETED = 0x0001

RIM_HEADER = struct.Struct("<4si4H")    # tag, version, width, height, pitch, flags
RIM_FLAG_565 = 0x0001


def zfs_entries(path):
    """Yield (name, offset, size) for every live record in a ZFS archive."""
    with open(path, "rb") as f:
        tag, version, max_name, max_entries, num, _key, dhead = ZFS_HEADER.unpack(
            f.read(ZFS_HEADER.size))
        if tag != b"ZFS3" or version != 1 or max_name != 16 or max_entries != ZFS_ENTRIES_PER_TABLE:
            raise ValueError(f"{path}: not a CTP2 ZFS archive")
        seen = 0
        while dhead and seen < num:
            f.seek(dhead)
            (dhead,) = struct.unpack("<i", f.read(4))
            for _ in range(ZFS_ENTRIES_PER_TABLE):
                raw = f.read(ZFS_ENTRY.size)
                if len(raw) < ZFS_ENTRY.size:
                    break
                name, offset, _rnum, size, _time, flags = ZFS_ENTRY.unpack(raw)
                name = name.split(b"\0", 1)[0].decode("latin-1")
                if not name:
                    continue
                seen += 1
                if not flags & ZFS_FLAG_DELETED:
                    yield name, offset, size


def zfs_read(path, offset, size):
    with open(path, "rb") as f:
        f.seek(offset)
        return f.read(size)


def decode_16bit(words, is_565):
    """16-bit pixels (uint16 array) -> uint8 RGB array, full-range expansion."""
    if is_565:
        r = (words >> 11) & 0x1F
        g = (words >> 5) & 0x3F
        b = words & 0x1F
        g8 = (g << 2) | (g >> 4)
    else:
        r = (words >> 10) & 0x1F
        g = (words >> 5) & 0x1F
        b = words & 0x1F
        g8 = (g << 3) | (g >> 2)
    r8 = (r << 3) | (r >> 2)
    b8 = (b << 3) | (b >> 2)
    return np.stack([r8, g8, b8], axis=-1).astype(np.uint8)


def rim_decode(data):
    """RIM record bytes -> RGB uint8 array (h, w, 3)."""
    tag, version, w, h, pitch, flags = RIM_HEADER.unpack_from(data)
    if tag != b"RIMF" or version != 1:
        raise ValueError("not a RIM image")
    rows = np.frombuffer(data, dtype="<u2", count=(pitch // 2) * h,
                         offset=RIM_HEADER.size).reshape(h, pitch // 2)
    return decode_16bit(rows[:, :w].astype(np.uint32), bool(flags & RIM_FLAG_565))


def tga_decode(path):
    """Loose TGA (16, 24 or 32 bit) -> RGB uint8 array."""
    with Image.open(path) as im:
        return np.asarray(im.convert("RGB"))


TGA_HEADER = struct.Struct("<BBBHHBHHHHBB")


def tga_size(path):
    """(width, height, bits per pixel) from a TGA header."""
    with open(path, "rb") as f:
        head = f.read(TGA_HEADER.size)
    fields = TGA_HEADER.unpack(head)
    return fields[8], fields[9], fields[10]


def rim_size(data):
    _tag, _version, w, h, _pitch, _flags = RIM_HEADER.unpack_from(data)
    return w, h


# Where the engine finds UI art (CivPaths::FindFile, AddSearchPacks): loose TGA
# files in the localised folder (english/, ...) then default/, then the
# archives in the same order. The localised archives hold the art with words
# on it (button captions, page titles): 91 pictures and 3 patterns in English.
GROUPS = [("pictures", "pic565.zfs"), ("patterns", "pat565.zfs"), ("cursors", None)]


def ui_image_index(data_root, lang="english"):
    """{folder/stem: (source, path, offset, size)} for every UI image, as found.

    source is "tga" (loose file) or "rim" (archive record); path is the file
    or archive. The first place a stem is found wins, as in the engine.
    """
    data_root = Path(data_root)
    roots = [r for r in (lang, "default") if r and (data_root / r).is_dir()]
    index = {}
    for folder, archive in GROUPS:
        names = {}
        for root in roots:
            base = data_root / root / "graphics" / folder
            if not base.is_dir():
                continue
            for p in sorted(base.glob("*")):
                if p.suffix.lower() == ".tga":
                    names.setdefault(p.stem.lower(), ("tga", p, 0, 0))
        for root in roots:
            zfs = data_root / root / "graphics" / folder / archive if archive else None
            if zfs and zfs.exists():
                for name, off, size in zfs_entries(zfs):
                    if name.lower().endswith(".rim"):
                        names.setdefault(name.rsplit(".", 1)[0].lower(), ("rim", zfs, off, size))
        for stem, entry in names.items():
            index.setdefault(f"{folder}/{stem}", entry)
    return index


def decode_entry(entry):
    source, path, off, size = entry
    if source == "rim":
        return rim_decode(zfs_read(path, off, size))
    return tga_decode(path)


def load_ui_images(data_root, lang="english", only=None):
    """Yield (name, source, rgb) for UI pictures, patterns and mouse cursors.

    Loose TGA files win over archive records of the same name, as in the
    engine (TargaImageFormat::Load tries the file, then the RIM record), and
    the localised folder (lang) over default/. only: a set of lower-case
    stems to limit the output to.
    """
    for name, entry in sorted(ui_image_index(data_root, lang).items()):
        if only is not None and name.split("/", 1)[1] not in only:
            continue
        try:
            yield name, entry[0], decode_entry(entry)
        except Exception as e:                           # noqa: BLE001
            print(f"skip {name}: {e}")
