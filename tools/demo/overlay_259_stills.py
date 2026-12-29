"""Composite minimal cinematic corner plates (BRIEF §0.5 advisory notice + shot label) onto #259 stills."""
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


FONT_TITLE = load_font(34, bold=True)
FONT_SUB = load_font(20, bold=False)
FONT_PLATE = load_font(17, bold=False)

SHOTS = [
    (
        "raw_shot0_flat_chart.png",
        "shot0_flat_chart.png",
        "00  The nautical chart (flat input)",
        "Lituya Bay (NOAA ENC US5AK1NB) · IHO S-52 day palette before 3D relief rises",
    ),
    (
        "raw_shot1_chart_rises.png",
        "shot1_chart_rises.png",
        "01  The chart rises into relief",
        "Translucent real chart over 3D bathymetric bands · 692 soundings and 7 contours stay pinned",
    ),
    (
        "raw_shot2_cutting_plane.png",
        "shot2_cutting_plane.png",
        "02  Cutting plane — shelf to channel",
        "Reconstructed surface (left) vs initial triangulation (right) · vertical scale ×7 sea, ×2 land",
    ),
    (
        "raw_shot3_waterline_drop.png",
        "shot3_waterline_drop.png",
        "03  Waterline isobath — 40 m",
        "Water drops to 40 m · intersection draws the isobath as a shoreline on the seabed",
    ),
]

ADVISORY = "Advisory reconstruction — not authoritative navigation depth  ·  Public data: NOAA ENC US5AK1NB, USGS 3DEP"

for src_name, dst_name, title, subtitle in SHOTS:
    src = os.path.join(src_dir, src_name)
    if not os.path.exists(src):
        continue
    im = Image.open(src).convert("RGBA")
    w, h = im.size
    overlay = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    d = ImageDraw.Draw(overlay)

    # Top-left subtle vignette pill sized dynamically to fit text cleanly
    title_w = d.textlength(title, font=FONT_TITLE)
    sub_w = d.textlength(subtitle, font=FONT_SUB)
    pill_r = max(58 + title_w, 58 + sub_w) + 28
    d.rounded_rectangle([38, 34, pill_r, 124], radius=8, fill=(8, 16, 26, 162))
    d.text((58, 46), title, font=FONT_TITLE, fill=(244, 248, 252, 245))
    d.text((58, 90), subtitle, font=FONT_SUB, fill=(195, 214, 228, 230))

    # Bottom-left BRIEF §0.5 advisory plate
    tw = d.textlength(ADVISORY, font=FONT_PLATE)
    d.rounded_rectangle([38, h - 62, 58 + tw + 18, h - 26], radius=6, fill=(8, 16, 26, 165))
    d.text((52, h - 54), ADVISORY, font=FONT_PLATE, fill=(230, 236, 242, 228))

    out = Image.alpha_composite(im, overlay).convert("RGB")
    out.save(os.path.join(dst_dir, dst_name), quality=95)
    print("WROTE", os.path.join(dst_dir, dst_name))
