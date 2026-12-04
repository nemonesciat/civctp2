"""Build a local HTML preview of the HD UI art.

usage: preview_page.py LAYOUT_DIR HD_ROOT [--count 60]

HD_ROOT is the folder holding original/, hd2x/ and preview/ (from the other
tools). Writes HD_ROOT/preview/index.html, which references the images by
relative path, so open it straight from disk in a browser. It stays local:
the images are derived from the game's own art.
"""

import argparse
import collections
import html
import re
from pathlib import Path

PAGE = """<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8">
<title>CTP2 HD interface preview</title>
<style>
  body {{ background:#2b2622; color:#eadfc8; font:15px/1.5 Georgia, serif; margin:0; }}
  main {{ max-width:1500px; margin:0 auto; padding:24px 32px 64px; }}
  h1 {{ font-size:28px; margin:8px 0 4px; color:#f3d48a; }}
  h2 {{ font-size:20px; margin:40px 0 8px; color:#f3d48a; border-bottom:1px solid #5a4a36; padding-bottom:4px; }}
  p.note {{ color:#c9b99a; max-width:900px; }}
  .pair {{ display:flex; gap:24px; flex-wrap:wrap; align-items:flex-start; }}
  .pair figure {{ margin:0; }}
  figcaption {{ font-size:13px; color:#c9b99a; margin-bottom:6px; }}
  img {{ display:block; }}
  .today {{ image-rendering:auto; }}
  .grid {{ display:grid; grid-template-columns:repeat(auto-fill, minmax(320px, 1fr)); gap:18px; }}
  .card {{ background:#3a322b; border:1px solid #5a4a36; border-radius:6px; padding:10px; overflow:hidden; }}
  .card h3 {{ font:12px monospace; margin:0 0 6px; color:#f3d48a; }}
  .card .row {{ display:flex; gap:10px; align-items:flex-start; overflow:auto; }}
  .card small {{ display:block; font-size:11px; color:#a8977a; }}
  .uses {{ float:right; font:11px monospace; color:#a8977a; }}
</style></head><body><main>
<h1>Call to Power II: HD interface preview</h1>
<p class="note">Built locally from your own copy of the game's art; nothing here is
committed or published. Every comparison shows the same element at 2&times; size, as
it would appear on a high-resolution screen: <b>today</b> is the original stretched
with smooth filtering (what the game does now), <b>HD</b> is the upscaled art, with
text rendered natively at 2&times; and labels centred in their buttons. View this page at 100% zoom.</p>

{ingame}
<h2>A window, today vs HD</h2>
<p class="note">A mockup assembled from the real art (marble background, bronze
border, parchment panel, title bar, buttons, icons, Arial at the game's sizes).
The game builds its windows from layout files, so this shows the look, not an
exact screen.</p>
<div class="pair">
  <figure><figcaption>Today: 1&times; window stretched 2&times;</figcaption><img src="mock_today.png"></figure>
  <figure><figcaption>HD: 2&times; art, native 2&times; text, centred labels</figcaption><img src="mock_hd.png"></figure>
</div>

<h2>Buttons and icons, close up</h2>
<p class="note">Left to right: original with pixels doubled, today's smooth stretch,
HD. Shown enlarged a further 2&times; so the edges are visible.</p>
<img src="cmp-buttons.png" style="max-width:100%">
{remaster}
<h2>The {count} most-used interface images</h2>
<p class="note">Ranked by how many times the layout files use them. Background
textures tile seamlessly; keyed art (magenta) keeps exact transparency.</p>
<div class="grid">
{cards}
</div>
</main></body></html>
"""

# Shown only if remaster.py's comparison sheet was copied into the preview folder.
REMASTER = """<h2>Redrawn from scratch: the standard button</h2>
<p class="note">Upscaling has limits, so the game's most common button frame was redrawn
from a model of the original (measured band by band: bronze rim, accent ring, dark line,
cream pillow face, light from the top left) by <code>tools/hdui/remaster.py</code>. It
renders crisp at any size. Rows: normal, highlighted, pressed. Columns: today, upscaled HD,
redrawn.</p>
<img src="remaster_compare.png" style="image-rendering:pixelated; width:{rw}px">
"""

# Shown only if the screenshots exist in the preview folder (taken from a real run).
INGAME = """<h2>In the game: sharp scaling (ready to try)</h2>
<p class="note">Real screenshots on a 3840&times;2160 screen with the game at
1920&times;1080, an exact 2&times; scale. Left: today's smooth scaling. Right: the new
<code>SharpScaling=Yes</code> option. Enlarged 2&times; so the difference is visible.</p>
<img src="ingame_menu_sharp_vs_smooth.png" style="max-width:100%">
<h2>Widescreen today (what step 2 fixes)</h2>
<p class="note">The same 1920&times;1080 game on 16:9, scaled down to fit here. The map
uses the full width, but the interface is still laid out for 4:3: the 800&times;600 main
menu floats in the middle, and the control panel and minimap are small and pushed into
the corners.</p>
<div class="pair">
  <figure><figcaption>Main menu</figcaption><img src="ingame_menu_1080_on_4k.png" width="640"></figure>
  <figure><figcaption>In game</figcaption><img src="ingame_map_1080_on_4k.png" width="640"></figure>
</div>
"""

CARD = """<div class="card"><span class="uses">{uses}&times;</span><h3>{name}</h3>
<div class="row">
  <div><small>today</small><img class="today" src="{orig}" width="{w2}" height="{h2}"></div>
  <div><small>HD</small><img src="{hd}" width="{w2}" height="{h2}"></div>
</div></div>"""


def png_size(path):
    with open(path, "rb") as f:
        head = f.read(24)
    return int.from_bytes(head[16:20], "big"), int.from_bytes(head[20:24], "big")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("layouts")
    ap.add_argument("root")
    ap.add_argument("--count", type=int, default=60)
    a = ap.parse_args()

    root = Path(a.root)
    uses = collections.Counter()
    for ldl in Path(a.layouts).glob("*.ldl"):
        for m in re.finditer(r'"([A-Za-z0-9_]+)\.tga"', ldl.read_text("latin-1")):
            uses[m.group(1).lower()] += 1
    uses.pop("error", None)            # placeholder image used for "no image"

    index = {p.stem.lower(): p for p in (root / "original").rglob("*.png")}
    cards = []
    for stem, n in uses.most_common():
        if len(cards) >= a.count:
            break
        orig = index.get(stem)
        if not orig:
            continue
        hd = root / "hd2x" / orig.parent.name / orig.name
        if not hd.exists():
            continue
        w, h = png_size(orig)
        scale = min(1.0, 290 / (2 * w))          # keep huge backgrounds in the card
        cards.append(CARD.format(
            name=html.escape(orig.name), uses=n,
            orig=f"../original/{orig.parent.name}/{orig.name}",
            hd=f"../hd2x/{orig.parent.name}/{orig.name}",
            w2=round(2 * w * scale), h2=round(2 * h * scale)))

    out = root / "preview" / "index.html"
    out.parent.mkdir(parents=True, exist_ok=True)
    ingame = INGAME if (out.parent / "ingame_menu_sharp_vs_smooth.png").exists() else ""
    remaster = ""
    sheet = out.parent / "remaster_compare.png"
    if sheet.exists():
        remaster = REMASTER.format(rw=png_size(sheet)[0] * 2)
    out.write_text(PAGE.format(count=len(cards), cards="\n".join(cards), ingame=ingame,
                               remaster=remaster),
                   encoding="utf-8")
    print("wrote", out, "with", len(cards), "images")


if __name__ == "__main__":
    main()
