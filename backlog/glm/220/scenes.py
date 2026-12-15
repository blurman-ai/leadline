#!/usr/bin/env python3
"""#220 deterministic synthetic morphology scene generator.

Writes dense truth depth grids (TruthField text), truth soft memberships per class (one .npy per
scene, uint8 0..100, shape (7, ny, nx)), and chart-only sparse charts fabricated through
tools/grid_to_chart.cpp (contours + sparse soundings + optional walls/coast). Truth memberships
never enter the chart. Same scene -> byte-identical fixtures.

Usage:
  python3 backlog/glm/220/scenes.py [--out tests/fixtures/synthetic/regions]
                                    [--only NAME] [--grid-to-chart PATH]
"""
from __future__ import annotations

import argparse
import math
import os
import subprocess
import tempfile
from pathlib import Path

import numpy as np

NX, NY = 121, 101
DX, DY = 10.0, 10.0
X0, Y0 = 0.0, 0.0
CLASSES = ["shelf", "slope", "channel", "pit", "bank", "bay", "wall"]
SCENE_NAMES = [
    "flat_shelf",
    "linear_slope_stripes",
    "curved_basin",
    "trapezoid_channel",
    "bank_in_channel",
    "pit_in_shelf",
    "bank_on_slope",
    "bay_wall_channel",
]


def ramp(x, a, b):
    t = np.clip((x - a) / (b - a), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def grid_xy():
    xs = X0 + np.arange(NX, dtype=np.float64) * DX
    ys = Y0 + np.arange(NY, dtype=np.float64) * DY
    return np.meshgrid(xs, ys)  # x[j,i], y[j,i]


def coastal_y(x):
    return 70.0 + 190.0 * np.exp(-0.5 * ((x - 360.0) / 170.0) ** 2)


def scene_flat_shelf(x, y):
    z = 8.0 + 0.0008 * x + 0.0003 * y
    m = {k: np.zeros_like(z) for k in CLASSES}
    m["shelf"] = np.ones_like(z)
    levels = [8.2, 9.1]
    extra = []
    return z, m, levels, extra


def scene_linear_slope_stripes(x, y):
    z = 5.5 + 0.014 * y + 0.55 * np.sin(2.0 * math.pi * x / 220.0 + 1.3 * np.sin(y / 170.0))
    m = {k: np.zeros_like(z) for k in CLASSES}
    m["slope"] = np.ones_like(z)
    levels = [7.0, 9.0, 11.0, 13.0, 15.0, 17.0, 19.0]
    extra = []
    return z, m, levels, extra


def scene_curved_basin(x, y):
    r = np.sqrt((x - 600.0) ** 2 + (y - 500.0) ** 2)
    z = 5.0 + 0.0015 * y + 6.5 * np.exp(-0.5 * (r / 330.0) ** 2)
    m = {k: np.zeros_like(z) for k in CLASSES}
    basin = 1.0 - ramp(r, 300.0, 440.0)
    m["bay"] = basin
    m["slope"] = 1.0 - basin
    levels = [6.0, 7.5, 9.0, 10.5]
    extra = []
    return z, m, levels, extra


def channel_cut(x, y, yc, half_bed, project_depth, side_slope):
    return project_depth - np.maximum(0.0, np.abs(y - yc) - half_bed) * side_slope


def scene_trapezoid_channel(x, y):
    base = 8.0 + 0.001 * x + 0.0005 * y
    cut = channel_cut(x, y, 500.0, 90.0, 14.5, 0.25)
    z = np.maximum(base, cut)
    m = {k: np.zeros_like(z) for k in CLASSES}
    ch = 1.0 - ramp(np.abs(y - 500.0), 95.0, 135.0)
    m["channel"] = ch
    m["shelf"] = 1.0 - ch
    levels = [8.0, 10.0, 12.0, 14.0]
    extra = [(x0, 500.0) for x0 in (120.0, 320.0, 520.0, 720.0, 920.0, 1080.0)]
    return z, m, levels, extra


def scene_bank_in_channel(x, y):
    base = 8.0 + 0.0008 * x + 0.0003 * y
    cut = channel_cut(x, y, 500.0, 110.0, 16.0, 1.0 / 3.0)
    lift = 6.5 * np.exp(-0.5 * (((x - 600.0) / 170.0) ** 2 + ((y - 500.0) / 48.0) ** 2))
    z = np.maximum(base, cut) - lift
    m = {k: np.zeros_like(z) for k in CLASSES}
    ch = 1.0 - ramp(np.abs(y - 500.0), 115.0, 145.0)
    bank = ramp(lift, 0.8, 4.0)
    m["channel"] = ch
    m["bank"] = bank
    m["shelf"] = (1.0 - ch) * (1.0 - bank)
    levels = [8.0, 10.0, 12.0, 14.0, 16.0]
    extra = [(600.0, 500.0), (200.0, 500.0), (350.0, 500.0), (850.0, 500.0), (1000.0, 500.0)]
    return z, m, levels, extra


def scene_pit_in_shelf(x, y):
    base = 8.5 + 0.0007 * x + 0.0004 * y
    pit = 7.0 * np.exp(-0.5 * (((x - 600.0) / 95.0) ** 2 + ((y - 500.0) / 75.0) ** 2))
    z = base + pit
    m = {k: np.zeros_like(z) for k in CLASSES}
    pm = ramp(pit, 0.8, 3.0)
    m["pit"] = pm
    m["shelf"] = 1.0 - pm
    levels = [9.0, 10.0, 12.0, 14.0, 16.0]
    extra = [(600.0, 500.0)]
    return z, m, levels, extra


def scene_bank_on_slope(x, y):
    base = 5.5 + 0.014 * y + 0.001 * x
    lift = 7.0 * np.exp(-0.5 * (((x - 600.0) / 150.0) ** 2 + ((y - 500.0) / 80.0) ** 2))
    z = base - lift
    m = {k: np.zeros_like(z) for k in CLASSES}
    bm = ramp(lift, 0.8, 3.5)
    m["bank"] = bm
    m["slope"] = 1.0 - bm
    levels = [6.0, 8.0, 10.0, 12.0, 14.0, 16.0, 18.0, 20.0]
    extra = [(600.0, 500.0)]
    return z, m, levels, extra


def scene_bay_wall_channel(x, y):
    cy = coastal_y(x)
    coast = y < cy
    quay_land = (x >= 850.0) & (y >= 470.0) & (y <= 770.0)
    water = ~(coast | quay_land)

    base = 1.5 + 0.025 * (y - cy)
    cut = channel_cut(x, y, 620.0, 70.0, 20.0, 0.2)
    z = np.maximum(base, cut)
    z = np.where(coast, (y - cy) * 0.05, z)
    z = np.where(quay_land, -2.0, z)

    m = {k: np.zeros_like(z) for k in CLASSES}
    wf = water.astype(np.float64)
    bay_r = np.sqrt(((x - 360.0) / 260.0) ** 2 + ((y - 250.0) / 200.0) ** 2)
    bay = (1.0 - ramp(bay_r, 0.75, 1.10)) * wf
    ch = (1.0 - ramp(np.abs(y - 620.0), 80.0, 115.0)) * (x < 842.0) * wf
    # distance to quay wall segment x=850, y in [470,770]
    wy = np.clip(y, 470.0, 770.0)
    dwall = np.sqrt((x - 850.0) ** 2 + (y - wy) ** 2)
    wall = 1.0 - ramp(dwall, 8.0, 42.0)
    coast_wall = 1.0 - ramp(np.abs(y - cy), 8.0, 42.0)
    wall = np.maximum(wall, coast_wall)
    m["bay"] = bay
    m["channel"] = ch
    m["wall"] = wall
    m["shelf"] = np.clip(wf - bay - ch - wall, 0.0, 1.0)

    levels = [3.0, 6.0, 9.0, 12.0, 15.0, 18.0]
    extra = []
    # explicit coastline + quay walls and land rings applied by grid_to_chart's --extra
    extra_meta = {"coast": True, "quay": True}
    return z, m, levels, extra, extra_meta


BUILDERS = {
    "flat_shelf": scene_flat_shelf,
    "linear_slope_stripes": scene_linear_slope_stripes,
    "curved_basin": scene_curved_basin,
    "trapezoid_channel": scene_trapezoid_channel,
    "bank_in_channel": scene_bank_in_channel,
    "pit_in_shelf": scene_pit_in_shelf,
    "bank_on_slope": scene_bank_on_slope,
    "bay_wall_channel": scene_bay_wall_channel,
}


def sample_depth(z, x, y):
    i = int(round((x - X0) / DX))
    j = int(round((y - Y0) / DY))
    i = min(max(i, 0), NX - 1)
    j = min(max(j, 0), NY - 1)
    return float(z[j, i])


def sparse_soundings(z, levels, extra, seed):
    """Deterministic jittered cartographic soundings from truth (chart input, not memberships)."""
    pts = []
    step = 190.0
    rows = int(1000.0 // step) + 1
    cols = int(1200.0 // step) + 1
    for r in range(rows):
        for c in range(cols):
            if r == 0 or c == 0:
                continue
            h1 = math.sin((r + 1) * 12.9898 + (c + 3) * 78.233 + seed * 37.719) * 43758.5453
            h2 = math.sin((r + 5) * 93.989 + (c + 1) * 67.345 + seed * 11.131) * 24634.6345
            jx = step * (r - 0.5) + 45.0 * (2.0 * (h1 - math.floor(h1)) - 1.0)
            jy = step * (c - 0.5) + 45.0 * (2.0 * (h2 - math.floor(h2)) - 1.0)
            if jx < 20.0 or jx > 1180.0 or jy < 20.0 or jy > 980.0:
                continue
            d = sample_depth(z, jx, jy)
            if d <= 0.8:
                continue
            if any(abs(d - lv) < 0.18 for lv in levels):
                continue
            pts.append((jx, jy, d))
    for ex, ey in extra:
        d = sample_depth(z, ex, ey)
        if d > 0.0:
            pts.append((ex, ey, d))
    return pts


def write_extra(path, scene, z, levels, extra, meta):
    lines = []
    if meta.get("coast"):
        xs = np.linspace(0.0, 1200.0, 121)
        pts = " ".join(f"{x:.2f} {float(coastal_y(x)):.2f}" for x in xs)
        lines.append("WALL COASTLINE 0.0 " + pts)
        ring = [(0.0, 0.0), (1200.0, 0.0)]
        ring += [(float(x), float(coastal_y(x))) for x in xs[::-1]]
        lines.append("LAND " + " ".join(f"{x:.2f} {y:.2f}" for x, y in ring))
        lines.append("LAND 850.00 470.00 1200.00 470.00 1200.00 770.00 850.00 770.00")
        wall_pts = " ".join(f"850.00 {y:.2f}" for y in np.linspace(470.0, 770.0, 31))
        lines.append("WALL QUAY 2.0 " + wall_pts)
    for x, y, d in sparse_soundings(z, levels, extra, SCENE_NAMES.index(scene) + 1):
        lines.append(f"SOUNDING {x:.2f} {y:.2f} {d:.4f}")
    path.write_text("\n".join(lines) + "\n")


def write_truth_grid(path, z):
    with open(path, "w") as f:
        f.write(f"{NX} {NY} {X0} {Y0} {DX} {DY}\n")
        for j in range(NY):
            f.write(" ".join(f"{z[j, i]:.4f}" for i in range(NX)) + "\n")


def generate_scene(name, out_dir: Path, grid_to_chart: Path):
    x, y = grid_xy()
    res = BUILDERS[name](x, y)
    if len(res) == 5:
        z, m, levels, extra, meta = res
    else:
        z, m, levels, extra = res
        meta = {}
    grid_path = out_dir / f"{name}.grid"
    write_truth_grid(grid_path, z)
    mem = np.stack([np.clip(np.rint(m[c] * 100.0), 0, 100).astype(np.uint8) for c in CLASSES], axis=0)
    np.save(out_dir / f"{name}.members.npy", mem)
    with tempfile.NamedTemporaryFile("w", suffix=".extra", delete=False) as tf:
        extra_path = Path(tf.name)
    try:
        write_extra(extra_path, name, z, levels, extra, meta)
        chart_path = out_dir / f"{name}.chart"
        cmd = [
            str(grid_to_chart),
            str(grid_path),
            str(chart_path),
            "--levels",
            ",".join(f"{lv:g}" for lv in levels),
            "--scale",
            "100",
            "--sounding-step",
            "4",
            # No contour generalization: generalizeContour() currently collapses closed rings
            # (its DP chord is degenerate for a ring: a==b -> crossSq 0 -> keep only endpoints);
            # keep raw marching-squares contours so nested bank/pit/basin rings exist in charts.
            "--extra",
            str(extra_path),
        ]
        subprocess.run(cmd, check=True)
    finally:
        extra_path.unlink(missing_ok=True)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", default="tests/fixtures/synthetic/regions")
    ap.add_argument("--only", default="")
    ap.add_argument("--grid-to-chart", default="build/labs/grid_to_chart")
    args = ap.parse_args()
    out_dir = Path(args.out)
    out_dir.mkdir(parents=True, exist_ok=True)
    g2c = Path(args.grid_to_chart)
    if not g2c.exists():
        raise SystemExit(f"missing {g2c}; build labs with -DLEADLINE_BUILD_LABS=ON")
    names = [args.only] if args.only else SCENE_NAMES
    for name in names:
        generate_scene(name, out_dir, g2c)


if __name__ == "__main__":
    main()
