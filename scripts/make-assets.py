"""Draws the package art for the UWP app: our own simple 'DAYTONA USA' lettering on a navy field with three stripes. No Sega marks.

    python scripts/make-assets.py [output-folder]      (needs Pillow)
"""
import os
import sys
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, "..", "uwp", "app", "Assets")
FONT = os.path.join(HERE, "..", "external", "daytona-recomp", "extern", "imgui", "misc", "fonts", "Roboto-Medium.ttf")
NAVY_TOP, NAVY_BOTTOM = (14, 32, 84), (3, 6, 18)
RED, WHITE, BLUE, YELLOW = (224, 51, 26), (255, 255, 255), (30, 90, 220), (255, 184, 13)
SIZES = {  # name: (w, h, lines of text)
    "StoreLogo.png": (50, 50, ["D"]),
    "Square44x44Logo.png": (44, 44, ["D"]),
    "Square150x150Logo.png": (150, 150, ["DAYTONA", "USA"]),
    "Wide310x150Logo.png": (310, 150, ["DAYTONA USA"]),
    "SplashScreen.png": (620, 300, ["DAYTONA USA"]),
}


def gradient(w, h):
    img = Image.new("RGB", (w, h))
    px = img.load()
    for y in range(h):
        t = y / max(1, h - 1)
        c = tuple(int(a + (b - a) * t) for a, b in zip(NAVY_TOP, NAVY_BOTTOM))
        for x in range(w):
            px[x, y] = c
    return img


def fit_font(draw, lines, w, h):
    size = int(h * 0.6)
    while size > 6:
        font = ImageFont.truetype(FONT, size)
        widest = max(draw.textlength(l, font=font) for l in lines)
        if widest <= w * 0.86 and size * 1.15 * len(lines) <= h * 0.62:
            return font, size
        size -= 1
    return ImageFont.truetype(FONT, 6), 6


def draw_one(name, w, h, lines):
    img = gradient(w, h)
    d = ImageDraw.Draw(img)
    # three diagonal stripes across the bottom
    stripe = max(2, h // 22)
    for i, col in enumerate((RED, WHITE, BLUE)):
        y0 = int(h * 0.80) + i * (stripe + max(1, stripe // 3))
        d.polygon([(0, y0 + h * 0.10), (w, y0 - h * 0.10), (w, y0 - h * 0.10 + stripe), (0, y0 + h * 0.10 + stripe)], fill=col)
    font, size = fit_font(d, lines, w, h)
    line_h = int(size * 1.15)
    top = (h * 0.74 - line_h * len(lines)) / 2 + h * 0.04
    for i, line in enumerate(lines):
        tw = d.textlength(line, font=font)
        x, y = (w - tw) / 2, top + i * line_h
        off = max(1, size // 14)
        d.text((x + off, y + off), line, fill=RED, font=font)
        d.text((x, y), line, fill=WHITE, font=font)
    img.save(os.path.join(OUT, name))


os.makedirs(OUT, exist_ok=True)
for name, (w, h, lines) in SIZES.items():
    draw_one(name, w, h, lines)
print("wrote", len(SIZES), "images to", os.path.abspath(OUT))
