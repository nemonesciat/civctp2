"""Makes the app's launcher icons (mipmap-*/ic_launcher.png).

    py -3 android/make_icons.py               the open icon: drawn here (a
                                              brass compass gear on a globe),
                                              into app/src/main/res
    py -3 android/make_icons.py --personal    the personal build's icon: the
                                              gear of the title screen, cut
                                              from your local game files into
                                              D:/Android/build/res-personal
                                              (outside the repository)
"""
import argparse
import math
import os

from PIL import Image, ImageDraw, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
SIZES = {'mdpi': 48, 'hdpi': 72, 'xhdpi': 96, 'xxhdpi': 144, 'xxxhdpi': 192}


def round_icon(square):
    """The picture in a circle on a dark rim, with a soft edge."""
    size = square.size[0]
    out = Image.new('RGBA', (size, size), (0, 0, 0, 0))
    mask = Image.new('L', (size * 4, size * 4), 0)
    ImageDraw.Draw(mask).ellipse((4, 4, size * 4 - 5, size * 4 - 5), fill=255)
    mask = mask.resize((size, size), Image.LANCZOS)
    out.paste(square, (0, 0), mask)
    return out


def draw_open(size=1024):
    """An original icon: a globe with meridians, a brass gear ring and a
    compass star."""
    img = Image.new('RGBA', (size, size), (28, 22, 14, 255))
    d = ImageDraw.Draw(img)
    c = size / 2

    # The globe: deep sea blue to lighter at the top left.
    for r in range(int(size * 0.40), 0, -2):
        t = r / (size * 0.40)
        col = (int(40 + 60 * (1 - t)), int(70 + 70 * (1 - t)), int(110 + 60 * (1 - t)), 255)
        d.ellipse((c - r - size * 0.03 * (1 - t), c - r - size * 0.03 * (1 - t),
                   c + r - size * 0.03 * (1 - t), c + r - size * 0.03 * (1 - t)), fill=col)
    gold_dark = (150, 105, 40, 255)
    for k in range(-2, 3):
        w = size * 0.40 * math.cos(k * math.pi / 6)
        d.ellipse((c - abs(w), c - size * 0.40, c + abs(w), c + size * 0.40), outline=(200, 170, 110, 120),
                  width=max(1, size // 160))
        y = c + size * 0.40 * math.sin(k * math.pi / 6)
        half = size * 0.40 * math.cos(k * math.pi / 6)
        d.line((c - half, y, c + half, y), fill=(200, 170, 110, 120), width=max(1, size // 160))

    # The gear ring: teeth, then the ring.
    teeth = 16
    r_out, r_in = size * 0.47, size * 0.41
    for i in range(teeth):
        a = 2 * math.pi * i / teeth
        da = math.pi / teeth * 0.55
        pts = [(c + r_in * math.cos(a - da * 1.3), c + r_in * math.sin(a - da * 1.3)),
               (c + r_out * math.cos(a - da), c + r_out * math.sin(a - da)),
               (c + r_out * math.cos(a + da), c + r_out * math.sin(a + da)),
               (c + r_in * math.cos(a + da * 1.3), c + r_in * math.sin(a + da * 1.3))]
        d.polygon(pts, fill=(196, 150, 62, 255))
    ring = size * 0.06
    d.ellipse((c - r_in - ring * 0.2, c - r_in - ring * 0.2, c + r_in + ring * 0.2, c + r_in + ring * 0.2),
              outline=(214, 170, 80, 255), width=int(ring))
    d.ellipse((c - r_in + ring * 0.8, c - r_in + ring * 0.8, c + r_in - ring * 0.8, c + r_in - ring * 0.8),
              outline=gold_dark, width=max(2, size // 120))

    # The compass star: four long points, four short.
    def star(points, r_long, r_short, fill, rot=0.0):
        pts = []
        for i in range(points * 2):
            a = rot + math.pi * i / points - math.pi / 2
            r = r_long if i % 2 == 0 else r_short
            pts.append((c + r * math.cos(a), c + r * math.sin(a)))
        d.polygon(pts, fill=fill)
    star(4, size * 0.30, size * 0.06, (150, 110, 45, 255), rot=math.pi / 4)
    star(4, size * 0.36, size * 0.07, (236, 200, 120, 255))
    d.ellipse((c - size * 0.05, c - size * 0.05, c + size * 0.05, c + size * 0.05), fill=(120, 80, 30, 255))
    d.ellipse((c - size * 0.025, c - size * 0.025, c + size * 0.025, c + size * 0.025), fill=(240, 215, 150, 255))
    return img


def cut_personal():
    """The gear between the title screen's globes (upsg001.tga)."""
    source = os.path.join(REPO, 'ctp2_data', 'default', 'graphics', 'pictures', 'upsg001.tga')
    im = Image.open(source).convert('RGBA')
    gear = im.crop((328, 268, 478, 418))          # 150 x 150 around the gear
    back = Image.new('RGBA', gear.size, (28, 22, 14, 255))
    back.alpha_composite(gear)
    return back.resize((768, 768), Image.LANCZOS).filter(ImageFilter.UnsharpMask(2, 60, 2))


ADAPTIVE_XML = """<?xml version="1.0" encoding="utf-8"?>
<!-- The adaptive icon (Android 8+): the launcher cuts the layers to its own
     shape, so no white tile is put behind the icon. Made by make_icons.py. -->
<adaptive-icon xmlns:android="http://schemas.android.com/apk/res/android">
    <background android:drawable="@mipmap/ic_launcher_background"/>
    <foreground android:drawable="@mipmap/ic_launcher_foreground"/>
</adaptive-icon>
"""


def write(icon, res, background, foreground):
    """The old round icon (before Android 8) and the adaptive icon's two
    layers, 108 dp each, of which the launcher shows about the middle 72."""
    for name, px in SIZES.items():
        folder = os.path.join(res, 'mipmap-' + name)
        os.makedirs(folder, exist_ok=True)
        round_icon(icon.resize((px, px), Image.LANCZOS)).save(os.path.join(folder, 'ic_launcher.png'))
        layer = px * 108 // 48
        background.resize((layer, layer), Image.LANCZOS).save(os.path.join(folder, 'ic_launcher_background.png'))
        foreground.resize((layer, layer), Image.LANCZOS).save(os.path.join(folder, 'ic_launcher_foreground.png'))
    folder = os.path.join(res, 'mipmap-anydpi-v26')
    os.makedirs(folder, exist_ok=True)
    with open(os.path.join(folder, 'ic_launcher.xml'), 'w', encoding='utf-8') as f:
        f.write(ADAPTIVE_XML)
    print('icons in', res)


def adaptive_open(icon):
    """The drawn icon inside the shown middle, on its own dark colour."""
    size = 1024
    background = Image.new('RGBA', (size, size), (28, 22, 14, 255))
    foreground = Image.new('RGBA', (size, size), (0, 0, 0, 0))
    inner = int(size * 66 / 108)
    foreground.paste(round_icon(icon.resize((inner, inner), Image.LANCZOS)), ((size - inner) // 2,) * 2)
    return background, foreground


def adaptive_personal():
    """The title screen's picture around the gear fills the whole shape (the
    gear in the shown middle); the foreground is empty."""
    source = os.path.join(REPO, 'ctp2_data', 'default', 'graphics', 'pictures', 'upsg001.tga')
    im = Image.open(source).convert('RGBA')
    background = im.crop((288, 240, 513, 465)).resize((864, 864), Image.LANCZOS)
    background = background.filter(ImageFilter.UnsharpMask(2, 60, 2))
    return background, Image.new('RGBA', (864, 864), (0, 0, 0, 0))


if __name__ == '__main__':
    ap = argparse.ArgumentParser()
    ap.add_argument('--personal', action='store_true')
    ap.add_argument('--out', default='D:/Android/build/res-personal')
    args = ap.parse_args()
    if args.personal:
        write(cut_personal(), args.out, *adaptive_personal())
    else:
        icon = draw_open()
        write(icon, os.path.join(HERE, 'app', 'src', 'main', 'res'), *adaptive_open(icon))
