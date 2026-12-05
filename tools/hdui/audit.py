"""Which interface and map images have an HD version, and why not.

usage: audit.py DATA_DIR CODE_DIR [--lang english] [--report FILE] [--missing FILE]

Collects every image the game can load for its interface and map:
  * ldl layouts (DATA_DIR/<lang|default>/uidata/layouts/*.ldl),
  * game data records (DATA_DIR/<lang|default>/gamedata/*.txt: unit, building,
    wonder, advance, government, concept and other icon records with their
    Great Library pictures; concepticon.txt holds the map icons, MAPICON_*),
  * image names in the code (CODE_DIR, string literals; printf patterns
    such as "UPNI%02d.tga" are matched against the game's images),
  * every other picture, pattern and cursor the game has (as "unreferenced"),
and checks DATA_DIR/hd2x/ for an HD version of each one (a 16-bit TGA at
exactly twice the size, which is what the engine accepts). For those without
one it says why: the image is not in the game, it is in an archive or folder
extract.py did not read, the HD file has the wrong size, or it was simply
never made.

--missing writes the stems of the images without HD (one a line), for
`extract.py --only-list`.
"""

import argparse
import collections
import re
import sys
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))   # also works with python -I
import ctp2_images  # noqa: E402

NAME = re.compile(r"[A-Za-z0-9_\-]+\.(?:tga|tif|rim)\b", re.I)
LITERAL = re.compile(r'"([^"\n]*\.(?:tga|tif|rim))"', re.I)

# Game data files the game loads (gamefile.txt) and what their image names
# are. uniticon.txt is the icon database of every kind (ICON_<KIND>_ records:
# FirstFrame is the Great Library picture, Icon the button or list icon);
# concepticon.txt is the map icon database (MAPICON_ records) plus concepts.
# advanceicon.txt, wondericon.txt and the other *icon.txt files fill slots
# of gamefile.txt the game no longer reads ("Empty slot", civapp.cpp).
UNUSED_DATA = {"advanceicon.txt", "wondericon.txt", "improveicon.txt", "governicon.txt",
               "goodsicon.txt", "terrainicon.txt", "tileimpicon.txt", "endgameicon.txt"}
ICON_KIND = {
    "UNIT": "units", "IMPROVE": "buildings", "WONDER": "wonders", "ADVANCE": "advances",
    "GOV": "governments", "ORDER": "orders", "GOOD": "goods", "TERRAIN": "terrain",
    "TILEIMP": "tile improvements", "CONCEPT": "concepts",
}
ICON_FIELD = re.compile(r'(FirstFrame|Icon|LargeIcon|SmallIcon)\s+"([^"]+)"')
GAMEDATA_KIND = {
    "messageicon.txt": "message icons",
    "orders.txt": "order buttons (control panel)",
    "citystyle.txt": "city styles",
    "throne.txt": "throne room",
}


def stem_of(name):
    return name.rsplit(".", 1)[0].lower()


def collect_refs(data_root, code_root, lang, stems):
    """{stem: set of (category, source file)}."""
    refs = collections.defaultdict(set)
    data_root = Path(data_root)
    for root in (lang, "default"):
        for ldl in sorted((data_root / root / "uidata" / "layouts").glob("*.ldl")):
            for m in NAME.finditer(ldl.read_text(encoding="latin-1")):
                refs[stem_of(m.group())].add(("ldl", f"{root}/{ldl.name}"))
        for txt in sorted((data_root / root / "gamedata").glob("*.txt")):
            text = txt.read_text(encoding="latin-1")
            low = txt.name.lower()
            kind = "unused data file" if low in UNUSED_DATA else GAMEDATA_KIND.get(low, "other data")
            for line in text.splitlines():
                if low == "uniticon.txt" and line.startswith("ICON_"):
                    what = ICON_KIND.get(line.split("_")[1], "other")
                    for field, value in ICON_FIELD.findall(line):
                        if NAME.fullmatch(value):
                            k = f"{what}: {'library picture' if field == 'FirstFrame' else 'icon'}"
                            refs[stem_of(value)].add((k, f"{root}/{txt.name}"))
                    continue
                for m in NAME.finditer(line):
                    k = kind
                    if low == "concepticon.txt" and line.lstrip().startswith("MAPICON_"):
                        k = "map icons"
                    refs[stem_of(m.group())].add((k, f"{root}/{txt.name}"))
    if code_root:
        for src in sorted(Path(code_root).rglob("*")):
            if src.suffix.lower() not in (".cpp", ".h") or "x64" in src.parts:
                continue
            for m in LITERAL.finditer(src.read_text(encoding="latin-1")):
                lit = m.group(1)
                lit = lit.replace("\\\\", "/").split("/")[-1]
                if "%" in lit:
                    pat = re.sub(r"%[-0-9.]*[dizu]+", r"[0-9]+", re.escape(lit).replace(r"\%", "%"))
                    pat = pat.replace("%s", ".*")
                    rx = re.compile(stem_of(pat.replace(r"\.", ".")) + "$", re.I)
                    for s in stems:
                        if rx.match(s):
                            refs[s].add(("code", src.name))
                else:
                    refs[stem_of(lit)].add(("code", src.name))
    return refs


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("data")
    ap.add_argument("code", nargs="?")
    ap.add_argument("--lang", default="english")
    ap.add_argument("--report", help="write one line per image")
    ap.add_argument("--missing", help="write the stems without HD")
    a = ap.parse_args()

    data = Path(a.data)
    index = ctp2_images.ui_image_index(data, a.lang)
    by_stem = {}
    for name, entry in index.items():
        by_stem.setdefault(name.split("/", 1)[1], (name, entry))
    hd_dir = data / "hd2x"
    hd = {p.stem.lower(): p for p in hd_dir.glob("*") if p.suffix.lower() == ".tga"} if hd_dir.is_dir() else {}

    refs = collect_refs(data, a.code, a.lang, set(by_stem))
    all_stems = set(refs) | set(by_stem)

    rows = []
    for stem in sorted(all_stems):
        cats = sorted({c for c, _ in refs.get(stem, ())}) or ["unreferenced"]
        where = sorted({f for _, f in refs.get(stem, ())})
        if stem not in by_stem:
            status = "not in game"
        else:
            name, entry = by_stem[stem]
            source, path, off, size = entry
            try:
                if source == "rim":
                    w, h = ctp2_images.rim_size(ctp2_images.zfs_read(path, off, 64))
                else:
                    w, h, _ = ctp2_images.tga_size(path)
            except Exception:                            # noqa: BLE001
                w = h = 0
            local = str(path.relative_to(data)).replace("\\", "/")
            if w == 0 or h == 0:
                status = f"unreadable ({local})"
            elif stem in hd:
                hw, hh, bpp = ctp2_images.tga_size(hd[stem])
                if (hw, hh, bpp) == (2 * w, 2 * h, 16):
                    status = "HD"
                else:
                    status = f"HD wrong size {hw}x{hh}/{bpp} for {w}x{h}"
            elif not local.startswith("default/"):
                status = f"no HD: localised ({local}), not extracted"
            else:
                status = f"no HD: {source} in {local}"
        rows.append((stem, cats, where, status))

    # Summary per category (an image counts in each of its categories).
    table = collections.defaultdict(collections.Counter)
    for stem, cats, _, status in rows:
        key = "HD" if status == "HD" else status.split(":")[0].split(" (")[0]
        if status.startswith("no HD: localised"):
            key = "no HD (localised)"
        for c in cats:
            table[c][key] += 1
    keys = ["HD", "no HD", "no HD (localised)", "HD wrong size", "not in game", "unreadable"]
    print(f"{'category':40s} " + " ".join(f"{k:>17s}" for k in keys))
    for c in sorted(table):
        print(f"{c:40s} " + " ".join(f"{table[c][k]:17d}" for k in keys))

    if a.report:
        with open(a.report, "w", encoding="utf-8", newline="\n") as f:
            for stem, cats, where, status in rows:
                f.write(f"{stem}\t{status}\t{','.join(cats)}\t{' '.join(where)}\n")
    if a.missing:
        with open(a.missing, "w", encoding="utf-8", newline="\n") as f:
            for stem, _, _, status in rows:
                if status.startswith(("no HD", "HD wrong size")):
                    f.write(stem + "\n")


if __name__ == "__main__":
    main()
