"""Plain placeholder package art for the UWP app (solid colour plus a white 'D'). Task 9 replaces it with proper art."""
import os
import sys
from PIL import Image, ImageDraw, ImageFont

OUT = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), "..", "uwp", "app", "Assets")
SIZES = {
    "StoreLogo.png": (50, 50),
    "Square44x44Logo.png": (44, 44),
    "Square150x150Logo.png": (150, 150),
    "Wide310x150Logo.png": (310, 150),
    "SplashScreen.png": (620, 300),
}
os.makedirs(OUT, exist_ok=True)
for name, (w, h) in SIZES.items():
    img = Image.new("RGB", (w, h), (11, 31, 77))
    d = ImageDraw.Draw(img)
    size = int(min(w, h) * 0.7)
    try:
        font = ImageFont.truetype("arialbd.ttf", size)
    except OSError:
        font = ImageFont.load_default()
    bbox = d.textbbox((0, 0), "D", font=font)
    d.text(((w - (bbox[2] - bbox[0])) / 2 - bbox[0], (h - (bbox[3] - bbox[1])) / 2 - bbox[1]), "D", fill=(255, 255, 255), font=font)
    img.save(os.path.join(OUT, name))
print("wrote", len(SIZES), "images to", os.path.abspath(OUT))
