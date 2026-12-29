"""Compose side-by-side 1920x1080 frame for naive -> elastic thin-plate surface (no membrane)."""
import os
import sys
from PIL import Image, ImageDraw, ImageFont

src_dir, dst_dir = sys.argv[1], sys.argv[2]
os.makedirs(dst_dir, exist_ok=True)


def load_font(size, bold=False):
    candidates = [
        "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf" if bold else "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf" if bold else "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf",
    ]
    for p in candidates:
        if os.path.exists(p):
            return ImageFont.truetype(p, size)
    return ImageFont.load_default()


F_TITLE = load_font(32, True)
F_SUB = load_font(19, False)
F_BADGE = load_font(22, True)
F_PLATE = load_font(16, False)

ADVISORY = "Advisory reconstruction — not authoritative navigation depth  ·  Public data: NOAA ENC US5AK1NB, USGS 3DEP"
SOURCE = "Source: Tensioned biharmonic / thin-plate spline"

left = Image.open(os.path.join(src_dir, "raw_np_naive.png")).crop((160, 120, 1760, 1020)).resize((954, 536), Image.LANCZOS)
right = Image.open(os.path.join(src_dir, "raw_np_plate.png")).crop((160, 120, 1760, 1020)).resize((954, 536), Image.LANCZOS)

canvas = Image.new("RGB", (1920, 1080), (10, 18, 28))
canvas.paste(left, (0, 272))
canvas.paste(right, (966, 272))

ov = Image.new("RGBA", (1920, 1080), (0, 0, 0, 0))
d = ImageDraw.Draw(ov)

title = "Initial triangulation → Full Leadline surface"
subtitle = "Closing comparison on Lituya Bay (US5AK1NB): 10.5k rigid vertices vs full stack (P1+P2/P10+P3+P8, channels, thalwegs)"
tw = max(d.textlength(title, font=F_TITLE), d.textlength(subtitle, font=F_SUB))
d.rounded_rectangle([34, 30, 54 + tw + 26, 116], radius=8, fill=(8, 16, 26, 180))
d.text((52, 42), title, font=F_TITLE, fill=(244, 248, 252, 248))
d.text((52, 84), subtitle, font=F_SUB, fill=(195, 214, 228, 232))

for x, y, text, color in [
    (28, 214, "START · Initial triangulation (naive, 10 503 verts)", (235, 96, 86, 255)),
    (994, 214, "FINAL · Full Leadline surface (drawn: 197 458 verts)", (78, 198, 240, 255)),
]:
    bw = d.textlength(text, font=F_BADGE)
    d.rounded_rectangle([x, y, x + bw + 28, y + 42], radius=6, fill=(16, 26, 38, 220))
    d.rectangle([x, y, x + 5, y + 42], fill=color)
    d.text((x + 15, y + 8), text, font=F_BADGE, fill=(245, 249, 252, 248))

aw = d.textlength(ADVISORY, font=F_PLATE)
d.rounded_rectangle([34, 1080 - 58, 52 + aw + 18, 1080 - 24], radius=6, fill=(8, 16, 26, 175))
d.text((48, 1080 - 50), ADVISORY, font=F_PLATE, fill=(228, 236, 244, 230))

sw = d.textlength(SOURCE, font=F_PLATE)
d.rounded_rectangle([1920 - sw - 54, 1080 - 58, 1920 - 34, 1080 - 24], radius=6, fill=(8, 16, 26, 185))
d.text((1920 - sw - 44, 1080 - 50), SOURCE, font=F_PLATE, fill=(255, 218, 128, 242))

out_path = os.path.join(dst_dir, "final_naive_vs_full_pair.png")
Image.alpha_composite(canvas.convert("RGBA"), ov).convert("RGB").save(out_path, quality=95)
print("WROTE", out_path)
