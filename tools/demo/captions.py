"""Captions of the Lituya Bay film over the raw frames. usage: captions.py RAWDIR OUTDIR TIMES   (TIMES as for film.py)"""
import json
import os
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFont

FONT = "/usr/share/fonts/truetype/lato/Lato-%s.ttf"
SCENES = [  # from, to, title, lines
    (-0.5, 7.8, "The source data", ["{soundings} soundings", "depth contours at {levels} levels", "", "Everything that follows", "is built from these."]),
    (11.2, 16.4, "Reading the chart: channels", ["Each with a line down its middle.", "Dashed: weak evidence."]),
    (17.2, 23.4, "Reading the chart: banks and pits", ["Bank: a shallow sounding with a contour round it.", "Pit: a deep one. Dashed, with “?”: weak evidence."]),
    (24., 28., "Forms of the seabed", ["Found from the chart alone.", "Dashed: weak evidence."]),
    (30.6, 41.5, "Building the mesh", ["Fine where the shape needs it.", "The charted points stay."]),
    (43., 57., "The seabed", ["Lines every 10 m, cut from the surface itself."]),
    (58.2, 69., "Where the chart knows,\nand where it is a guess", ["Green: close to charted depths.", "Sand: between them. Slate: far from data."]),
    (71., 79., "Lituya Bay, Alaska", ["Code written with AI agents."])]
FOOT = ["Not for navigation   ·   Vertical scale: sea × 7, land × 2   ·   Code written with AI agents",
        "Chart: NOAA ENC US5AK1NB   ·   Land: USGS 3DEP, heights lowered to the water line within 150 m of the charted shore"]
LEGEND = [((231, 195, 121), 1, "Charted: sounding", .4), ((235, 88, 138), 0, "Charted: contour", 3.0),
          ((176, 204, 212), 0, "Computed contour", 43)]
INK = dict(Channel=(20, 70, 190), Bank=(215, 95, 0), Pit=(0, 125, 100))
BG = np.array([6, 14, 22], np.float32)


def parse_times(arg):
    if ":" in arg:
        a, b, n = arg.split(":")
        return np.linspace(float(a), float(b), int(n))
    return np.array(arg.split(","), float)


def make_masks(w, h):
    k = w / 1920
    y, x = np.mgrid[0:h, 0:w] / k
    top = (0.78 * np.exp(-(np.maximum(x - 480, 0) / 330) ** 2 - (np.maximum(y - 150, 0) / 120) ** 2)).astype(np.float32)
    bot = np.maximum(0.72 * np.clip((y - 930) / 110, 0, 1),
                     0.72 * np.clip((y - 880) / 70, 0, 1) * np.clip((x - 1500) / 120, 0, 1)).astype(np.float32)
    return k, top, bot


def load_fonts(k):
    specs = [("head", "Bold", 50), ("body", "Regular", 29), ("foot0", "Medium", 23),
             ("foot1", "Regular", 20), ("legend", "Medium", 22), ("pill", "Bold", 25), ("draft", "Bold", 26)]
    return {key: ImageFont.truetype(FONT % name, max(6, round(size * k))) for key, name, size in specs}


def draw_title(d, fonts, k, t, counts):
    show, idx = max((min(1, (t - a) / .5, (b - t) / .5), j) for j, (a, b, *_) in enumerate(SCENES))
    show = float(np.clip(show, 0, 1))
    _, _, head, lines = SCENES[idx]
    alpha = int(255 * show)
    d.text((64 * k, 44 * k), head, (255, 255, 255, alpha), fonts["head"])
    down = 60 * head.count("\n")
    for n, line in enumerate(lines):
        if head == "The source data" and not [t > .4, t > 3.0, 1, t > 5.4, t > 5.4][n]:
            continue
        d.text((64 * k, (116 + down + 38 * n) * k), line.format(**counts), (225, 234, 240, alpha), fonts["body"])
    return show


def draw_chrome(d, fonts, k, t):
    for n, line in enumerate(FOOT):
        col = (235, 240, 244, 245) if n == 0 else (190, 203, 212, 235)
        d.text((64 * k, (992 + 34 * n) * k), line, col, fonts[f"foot{n}"])
    for n, (rgb, dot, text, since) in enumerate(LEGEND):
        if t <= since:
            continue
        x, y = 1610 * k, (926 + 36 * n) * k
        if dot:
            d.ellipse((x + 14 * k, y - 6 * k, x + 26 * k, y + 6 * k), rgb)
        else:
            d.line((x, y, x + 40 * k, y), rgb, max(1, round((4 if n == 1 else 1.5) * k)))
        d.text((x + 56 * k, y), text, (235, 240, 244, 245), fonts["legend"], anchor="lm")


def draw_labels(d, fonts, k, size, entries):
    w, h = size
    taken = [(0, 0, 680 * k, 215 * k), (0, 955 * k, w, h)]
    for u, v, text, weak, on in sorted(entries, key=lambda m: m[3]):
        name = text + ("?" if weak else "")
        half, x0, y0 = d.textlength(name, fonts["pill"]) / 2 + 10 * k, u * w, v * h - 20 * k
        box = (x0 - half, y0 - 18 * k, x0 + half, y0 + 18 * k)
        if any(box[0] < q[2] and q[0] < box[2] and box[1] < q[3] and q[1] < box[3] for q in taken):
            continue
        taken.append(box)
        paint = (*INK[text], int(255 * on))
        fill = (255, 255, 255, int((190 if weak else 240) * on))
        d.rounded_rectangle(box, 6 * k, fill, None if weak else paint, 0 if weak else max(1, round(2 * k)))
        d.text((x0, y0), name, paint, fonts["pill"], anchor="mm")


def main():
    raw, out, times_arg = sys.argv[1:]
    marks = json.load(open(f"{raw}/labels.json")) if os.path.exists(f"{raw}/labels.json") else {}
    times = parse_times(times_arg)
    os.makedirs(out, exist_ok=True)
    cache = None
    for i, t in enumerate(times):
        im = Image.open(f"{raw}/{i:04d}.png").convert("RGB")
        if cache is None or cache[0] != im.size:
            k, top, bot = make_masks(*im.size)
            cache = (im.size, k, top, bot, load_fonts(k))
        _, k, top, bot, fonts = cache
        ink = Image.new("RGBA", im.size)
        d = ImageDraw.Draw(ink)
        show = draw_title(d, fonts, k, t, marks.get("counts", {}))
        dark = np.maximum(show * top, bot)[..., None]
        base = Image.fromarray((np.asarray(im, np.float32) * (1 - dark) + BG * dark).astype("uint8"))
        draw_chrome(d, fonts, k, t)
        draw_labels(d, fonts, k, im.size, marks.get(str(i), []))
        d.text((im.size[0] - 64 * k, 44 * k), "DRAFT", (255, 255, 255, 150), fonts["draft"], anchor="ra")
        Image.alpha_composite(base.convert("RGBA"), ink).convert("RGB").save(f"{out}/{i:04d}.png")


if __name__ == "__main__":
    main()
