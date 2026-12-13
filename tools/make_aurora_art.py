#!/usr/bin/env python3
"""Jackraubbit's own art for the Aurora dashboard on the Xbox 360, drawn from
scratch (no game art): a carrot (the health pick-up of the genre) over a
starry jungle-green sky, and the name. Writes assets/aurora/ at Aurora's asset sizes:

  icon.png        64 x 64     the title's icon
  banner.png     420 x 96     the banner in the game list
  boxart.png     900 x 600    the cover (back, spine, front)
  background.png 1280 x 720   the background behind the game's details

  python3 tools/make_aurora_art.py [--font PATH]

The lettering uses a bold sans font (default: Inter ExtraBold, SIL Open
Font License); only the rendered pictures are kept, not the font.
"""
import argparse
import math
import random
from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter, ImageFont

OUT = Path(__file__).resolve().parent.parent / "assets" / "aurora"
SS = 4  # drawn at 4x, then scaled down for smooth edges

SKY_TOP = (6, 22, 14)
SKY_BOTTOM = (20, 74, 40)
ROOT = (242, 122, 24)
ROOT_LIGHT = (255, 170, 70)
ROOT_DARK = (178, 74, 10)
LEAF = (40, 170, 60)
LEAF_LIGHT = (120, 230, 110)
ACCENT = (255, 168, 40)
GLOW = (255, 230, 120)


def sky(w, h, seed=7, stars=True):
    img = Image.new("RGB", (w, h))
    px = img.load()
    for y in range(h):
        t = y / max(1, h - 1)
        c = tuple(int(SKY_TOP[i] + (SKY_BOTTOM[i] - SKY_TOP[i]) * t) for i in range(3))
        for x in range(w):
            px[x, y] = c
    if stars:
        rnd = random.Random(seed)
        d = ImageDraw.Draw(img)
        for _ in range(w * h // 1800):
            x, y = rnd.randrange(w), rnd.randrange(h)
            b = rnd.randint(110, 255)
            r = rnd.choice((0, 0, 0, 1))
            d.ellipse((x - r, y - r, x + r, y + r), fill=(b, b, min(255, b + 20)))
    return img


def carrot_layer(size, angle=0.0):
    """An RGBA picture of a carrot, tip down, leaves up, about `size` pixels tall."""
    s = size * SS
    layer = Image.new("RGBA", (s, s), (0, 0, 0, 0))
    d = ImageDraw.Draw(layer)

    def P(pts):  # points in a 100 x 100 design square
        return [(x * s / 100, y * s / 100) for x, y in pts]

    # A soft glow behind it.
    glow = Image.new("RGBA", (s, s), (0, 0, 0, 0))
    ImageDraw.Draw(glow).ellipse(P([(22, 24), (78, 92)]), fill=GLOW + (90,))
    glow = glow.filter(ImageFilter.GaussianBlur(s / 18))
    layer.alpha_composite(glow)

    # Leaves: three fronds fanning out of the top.
    for pts in ([(50, 30), (34, 4), (40, 3), (52, 26)],
                [(50, 30), (50, 0), (56, 1), (54, 28)],
                [(50, 30), (68, 6), (73, 10), (54, 31)]):
        d.polygon(P(pts), fill=LEAF)
    d.polygon(P([(50, 30), (40, 12), (45, 11), (51, 27)]), fill=LEAF_LIGHT)
    # The root: a long tapered body with a lighter left side and ridges.
    body = [(36, 30), (64, 30), (66, 36), (53, 96), (50, 99), (47, 96), (34, 36)]
    d.polygon(P(body), fill=ROOT)
    d.polygon(P([(38, 32), (48, 32), (49, 90), (47, 94)]), fill=ROOT_LIGHT)
    for y, w in ((44, 9), (56, 7), (68, 5), (80, 3)):
        d.line(P([(50 - w, y), (50 + w * 0.4, y + 1.5)]), fill=ROOT_DARK, width=max(1, s // 90))
    if angle:
        layer = layer.rotate(angle, resample=Image.BICUBIC)
    return layer.resize((size, size), Image.LANCZOS)


def title(text, height, font_path, fill=(240, 244, 250), skew=0.18):
    """The name, slanted, with an orange underline and a soft shadow."""
    font = ImageFont.truetype(font_path, int(height * SS))
    bbox = font.getbbox(text)
    w, h = bbox[2] - bbox[0], bbox[3] - bbox[1]
    pad = int(h * 0.6)
    img = Image.new("RGBA", (w + pad * 2, h + pad * 2), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    d.text((pad - bbox[0], pad - bbox[1]), text, font=font, fill=fill + (255,))
    bar = int(h * 0.09)
    d.rectangle((pad, pad + h + bar, pad + w, pad + h + bar * 2), fill=ACCENT + (255,))
    img = img.transform(img.size, Image.AFFINE, (1, skew, -skew * img.height / 2, 0, 1, 0), resample=Image.BICUBIC)
    shadow = Image.new("RGBA", img.size, (0, 0, 0, 0))
    shadow.putalpha(img.getchannel("A").point(lambda a: a * 0.7))
    shadow = shadow.filter(ImageFilter.GaussianBlur(h / 14))
    out = Image.new("RGBA", img.size, (0, 0, 0, 0))
    out.alpha_composite(shadow, (int(h * 0.04), int(h * 0.06)))
    out.alpha_composite(img)
    out = out.crop(out.getbbox())
    return out.resize((max(1, out.width // SS), max(1, out.height // SS)), Image.LANCZOS)


def paste(base, layer, x, y):
    base.paste(layer, (int(x), int(y)), layer)


def make_icon(font):
    img = sky(64, 64, seed=3, stars=False)
    d = ImageDraw.Draw(img)
    d.rectangle((0, 0, 63, 63), outline=ACCENT)
    paste(img, carrot_layer(58, angle=-20), 3, 2)
    return img


def make_banner(font):
    img = sky(420, 96, seed=5)
    paste(img, carrot_layer(104, angle=-62), 300, -6)
    t = title("JACKRAUBBIT", 34, font)
    paste(img, t, 20, (96 - t.height) // 2)
    return img


def make_boxart(font):
    img = sky(900, 600, seed=11)
    d = ImageDraw.Draw(img)
    # Back (left 420), spine (60), front (right 420).
    d.rectangle((420, 0, 479, 599), fill=(8, 30, 18))
    d.line((420, 0, 420, 599), fill=ACCENT, width=2)
    d.line((479, 0, 479, 599), fill=ACCENT, width=2)
    spine = title("JACKRAUBBIT", 26, font, skew=0.0).rotate(90, expand=True)
    paste(img, spine, 450 - spine.width // 2, 300 - spine.height // 2)
    paste(img, carrot_layer(330, angle=-18), 530, 210)
    paste(img, carrot_layer(120, angle=-24), 760, 120)
    t = title("JACKRAUBBIT", 46, font)
    paste(img, t, 690 - t.width // 2, 50)
    paste(img, carrot_layer(260, angle=-30), 80, 170)
    return img


def make_background(font):
    img = sky(1280, 720, seed=17)
    paste(img, carrot_layer(520, angle=-28), 690, 140)
    paste(img, carrot_layer(170, angle=-34), 520, 60)
    t = title("JACKRAUBBIT", 90, font)
    paste(img, t, 70, 70)
    return img


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--font", default="/usr/share/fonts/opentype/inter/Inter-ExtraBold.otf")
    args = ap.parse_args()
    OUT.mkdir(parents=True, exist_ok=True)
    for name, fn in (("icon", make_icon), ("banner", make_banner), ("boxart", make_boxart), ("background", make_background)):
        fn(args.font).save(OUT / f"{name}.png", optimize=True)
        print("wrote", OUT / f"{name}.png")


if __name__ == "__main__":
    main()
