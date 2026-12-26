"""Captions of the Lituya Bay film over the raw frames. usage: captions.py RAWDIR OUTDIR TIMES   (TIMES as for film.py)"""
import json
import os
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFont

raw, out, times = sys.argv[1:]
FONT = "/usr/share/fonts/truetype/lato/Lato-%s.ttf"
SCENES = [  # from, to, title, lines
    (.4, 7.8, "The source data", ["{soundings} soundings", "depth contours at {levels} levels", "", "Everything that follows", "is built from these."]),
    (11.2, 16.4, "Reading the chart: channels", ["Each with a line down its middle.", "Dashed: weak evidence."]),
    (17.2, 23.4, "Reading the chart: banks and pits", ["Bank: a shallow sounding with a contour round it.", "Pit: a deep one. Dashed, with “?”: weak evidence."]),
    (24., 28., "Forms of the seabed", ["Found from the chart alone.", "Dashed: weak evidence."]),
    (30.6, 41.5, "Building the mesh", ["Fine where the shape needs it.", "The charted points stay."]),
    (43., 57., "The seabed", ["Lines every 10 m, cut from the surface itself."]),
    (58.2, 69., "Where the chart knows,\nand where it is a guess", ["Green: charted depths close by.", "Yellow: held between charted depths. Red: a guess."]),
    (71., 79., "Lituya Bay, Alaska", ["Code written with AI agents."])]
FOOT = ["Not for navigation   ·   Vertical scale: sea × 7, land × 2   ·   Code written with AI agents",
        "Chart: NOAA ENC US5AK1NB   ·   Land: USGS 3DEP, heights lowered to the water line within 150 m of the charted shore"]
INK = dict(Channel=(20, 70, 190), Bank=(215, 95, 0), Pit=(0, 125, 100))
marks = json.load(open(f"{raw}/labels.json")) if os.path.exists(f"{raw}/labels.json") else {}
if ":" in times:
    a, b, n = times.split(":")
    times = np.linspace(float(a), float(b), int(n))
else:
    times = np.array(times.split(","), float)
os.makedirs(out, exist_ok=True)
for i, t in enumerate(times):
    im = Image.open(f"{raw}/{i:04d}.png").convert("RGB")
    w, h = im.size
    k = w / 1920
    y, x = np.mgrid[0:h, 0:w] / k
    title = max((min(1, (t - a) / .5, (b - t) / .5), j) for j, (a, b, *_) in enumerate(SCENES))
    show = float(np.clip(title[0], 0, 1))
    dark = np.maximum(.78 * show * np.exp(-(np.maximum(x - 480, 0) / 330) ** 2 - (np.maximum(y - 150, 0) / 120) ** 2),
                      .72 * np.clip((y - 930) / 110, 0, 1))
    im = Image.fromarray((np.asarray(im) * (1 - dark[..., None]) + np.array([6, 14, 22]) * dark[..., None]).astype("uint8"))
    ink = Image.new("RGBA", im.size)
    d = ImageDraw.Draw(ink)
    font = lambda name, size: ImageFont.truetype(FONT % name, max(6, round(size * k)))
    _, _, head, lines = SCENES[title[1]]
    a = int(255 * show)
    d.text((64 * k, 44 * k), head, (255, 255, 255, a), font("Bold", 50))
    down = 60 * head.count("\n")
    for n, line in enumerate(lines):
        came = [t > .8, t > 3.8, 1, t > 6, t > 6][n] if head == "The source data" else 1  # each count with its data
        if not came:
            continue
        line = line.format(**marks.get("counts", {}))
        d.text((64 * k, (116 + down + 38 * n) * k), line, (225, 234, 240, a), font("Regular", 29))
    for n, line in enumerate(FOOT):
        d.text((64 * k, (992 + 34 * n) * k), line, (235, 240, 244, 245) if n == 0 else (190, 203, 212, 235), font("Medium" if n == 0 else "Regular", 23 if n == 0 else 20))
    legend = [((246, 217, 166), 1, "Charted: sounding", .8), ((253, 136, 165), 0, "Charted: contour", 3.8), ((176, 204, 212), 0, "Computed contour", 43)]
    for n, (rgb, dot, text, since) in enumerate(legend):
        x, y = (1610 * k, (926 + 36 * n) * k)
        if t > since:
            if dot:
                d.ellipse((x + 14 * k, y - 6 * k, x + 26 * k, y + 6 * k), rgb)
            else:
                d.line((x, y, x + 40 * k, y), rgb, max(1, round((4 if n == 1 else 1.5) * k)))
            d.text((x + 56 * k, y), text, (235, 240, 244, 245), font("Medium", 22), anchor="lm")
    taken = []
    for u, v, text, weak, on in sorted(marks.get(str(i), []), key=lambda m: m[3]):  # one label where several would overlap
        f, name = font("Bold", 25), text + ("?" if weak else "")
        half, x0, y0 = d.textlength(name, f) / 2 + 10 * k, u * w, v * h - 20 * k
        box = (x0 - half, y0 - 18 * k, x0 + half, y0 + 18 * k)
        if any(box[0] < q[2] and q[0] < box[2] and box[1] < q[3] and q[1] < box[3] for q in taken):
            continue
        taken.append(box)
        paint = (*INK[text], int(255 * on))
        d.rounded_rectangle(box, 6 * k, (255, 255, 255, int((190 if weak else 240) * on)), None if weak else paint, 0 if weak else max(1, round(2 * k)))
        d.text((x0, y0), name, paint, f, anchor="mm")
    d.text((w - 64 * k, 44 * k), "DRAFT", (255, 255, 255, 150), font("Bold", 26), anchor="ra")
    Image.alpha_composite(im.convert("RGBA"), ink).convert("RGB").save(f"{out}/{i:04d}.png")
