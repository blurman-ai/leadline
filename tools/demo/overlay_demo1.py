"""Build the labelled side-by-side and split frames for Demo 1 (membrane vs thin-plate)."""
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

ADVISORY = "Advisory reconstruction — not authoritative navigation depth  ·  Same TIN, 15 633 pinned chart vertices"
SOURCE = "Source: Thin-plate / tension spline (biharmonic vs Laplacian)"


def add_plates(im, title, subtitle, badges=()):
    im = im.convert("RGBA")
    w, h = im.size
    ov = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    d = ImageDraw.Draw(ov)

    # Top-left title pill
    tw = max(d.textlength(title, font=F_TITLE), d.textlength(subtitle, font=F_SUB))
    d.rounded_rectangle([34, 30, 54 + tw + 26, 116], radius=8, fill=(8, 16, 26, 175))
    d.text((52, 42), title, font=F_TITLE, fill=(244, 248, 252, 248))
    d.text((52, 84), subtitle, font=F_SUB, fill=(195, 214, 228, 232))

    # Optional side badges
    for x, y, text, color in badges:
        bw = d.textlength(text, font=F_BADGE)
        d.rounded_rectangle([x, y, x + bw + 28, y + 42], radius=6, fill=(8, 16, 26, 190))
        d.rectangle([x, y, x + 5, y + 42], fill=color)
        d.text((x + 15, y + 8), text, font=F_BADGE, fill=(245, 249, 252, 248))

    # Bottom-left advisory plate
    aw = d.textlength(ADVISORY, font=F_PLATE)
    d.rounded_rectangle([34, h - 58, 52 + aw + 18, h - 24], radius=6, fill=(8, 16, 26, 175))
    d.text((48, h - 50), ADVISORY, font=F_PLATE, fill=(228, 236, 244, 230))

    # Bottom-right academic source chip
    sw = d.textlength(SOURCE, font=F_PLATE)
    d.rounded_rectangle([w - sw - 54, h - 58, w - 34, h - 24], radius=6, fill=(8, 16, 26, 185))
    d.text((w - sw - 44, h - 50), SOURCE, font=F_PLATE, fill=(255, 218, 128, 242))

    return Image.alpha_composite(im, ov).convert("RGB")


# 1. Split frame (50/50 on exact same camera)
split_im = Image.open(os.path.join(src_dir, "raw_demo1_split.png"))
split_out = add_plates(
    split_im,
    "Membrane vs thin-plate — same chart, same points",
    "Max difference 50.4 m · p95 19.7 m · mean 3.0 m (Lituya Bay, US5AK1NB)",
    badges=[
        (250, 845, "WITHOUT · Membrane ('rubber sheet') — cones at soundings", (235, 96, 86, 255)),
        (1060, 845, "WITH · Thin-plate ('metal plate') — smooth bending", (78, 198, 240, 255)),
    ],
)
split_out.save(os.path.join(dst_dir, "demo1_membrane_vs_plate_split.png"), quality=95)

# 2. Side-by-side comparison (1920x1080)
mem_im = Image.open(os.path.join(src_dir, "raw_demo1_membrane.png")).crop((160, 120, 1760, 1020)).resize((954, 536), Image.LANCZOS)
plt_im = Image.open(os.path.join(src_dir, "raw_demo1_plate.png")).crop((160, 120, 1760, 1020)).resize((954, 536), Image.LANCZOS)
canvas = Image.new("RGB", (1920, 1080), (10, 18, 28))
canvas.paste(mem_im, (0, 272))
canvas.paste(plt_im, (966, 272))
sbs_out = add_plates(
    canvas,
    "Demo 01  Membrane vs thin-plate",
    "Exact Laplacian membrane (left) vs Leadline tensioned biharmonic surface (right) · max diff 50.4 m",
    badges=[
        (28, 214, "WITHOUT · Membrane ('rubber sheet', Δz = 0)", (235, 96, 86, 255)),
        (994, 214, "WITH · Tensioned thin-plate ('metal plate')", (78, 198, 240, 255)),
    ],
)
sbs_out.save(os.path.join(dst_dir, "demo1_membrane_vs_plate_pair.png"), quality=95)
print("WROTE", os.path.join(dst_dir, "demo1_membrane_vs_plate_split.png"))
print("WROTE", os.path.join(dst_dir, "demo1_membrane_vs_plate_pair.png"))
