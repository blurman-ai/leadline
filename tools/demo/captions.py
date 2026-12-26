"""Captions of the Lituya Bay film over the raw frames. usage: captions.py RAWDIR OUTDIR TIMES   (TIMES as for film.py)"""
import os
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFont

raw, out, times = sys.argv[1:]
FONT = "/usr/share/fonts/truetype/lato/Lato-%s.ttf"
SCENES = [  # from, to, title, lines; the depths are of the chart, the medians of sites_check.py at 10 m
    (.4, 4.6, "A nautical chart", ["692 soundings and a few depth contours.", "The chart gives no depth in between."]),
    (8.0, 12.8, "Plain triangulation", ["Every depth is joined straight", "to its neighbours."]),
    (13.2, 18.0, "The mesh is rebuilt", ["Triangles under water: 16,923 before, 41,568 after.", "The charted soundings stay."]),
    (19.0, 23.9, "The seabed", ["Smooth, no sharp pits under soundings.", "Lines every 10 m, cut from the surface itself."]),
    (24.6, 30.2, "Expected main line", ["The middle of the channel,", "estimated from the chart alone."]),
    (31.2, 37.2, "Against the survey of 2025", ["The chart does not contain it. Grey: not surveyed.", "Median error: this surface 1.95 m,", "plain triangulation 1.95 m."]),
    (37.8, 41., "Lituya Bay, Alaska", ["Code written with AI agents."])]
FOOT = ["Not for navigation   ·   Vertical scale: sea × 7, land × 2   ·   Code written with AI agents",
        "Chart: NOAA ENC US5AK1NB   ·   Survey: NOAA H14228   ·   Land: USGS 3DEP, heights lowered to the water line within 150 m of the charted shore"]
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
    dark = np.maximum(.78 * show * np.exp(-(np.maximum(x - 420, 0) / 330) ** 2 - (np.maximum(y - 150, 0) / 120) ** 2),
                      .72 * np.clip((y - 930) / 110, 0, 1))
    im = Image.fromarray((np.asarray(im) * (1 - dark[..., None]) + np.array([6, 14, 22]) * dark[..., None]).astype("uint8"))
    ink = Image.new("RGBA", im.size)
    d = ImageDraw.Draw(ink)
    font = lambda name, size: ImageFont.truetype(FONT % name, max(6, round(size * k)))
    _, _, head, lines = SCENES[title[1]]
    a = int(255 * show)
    d.text((64 * k, 44 * k), head, (255, 255, 255, a), font("Bold", 50))
    for n, line in enumerate(lines):
        d.text((64 * k, (116 + 38 * n) * k), line, (225, 234, 240, a), font("Regular", 29))
    for n, line in enumerate(FOOT):
        d.text((64 * k, (992 + 34 * n) * k), line, (235, 240, 244, 245) if n == 0 else (190, 203, 212, 235), font("Medium" if n == 0 else "Regular", 23 if n == 0 else 20))
    d.text((w - 64 * k, 44 * k), "DRAFT", (255, 255, 255, 150), font("Bold", 26), anchor="ra")
    Image.alpha_composite(im.convert("RGBA"), ink).convert("RGB").save(f"{out}/{i:04d}.png")
