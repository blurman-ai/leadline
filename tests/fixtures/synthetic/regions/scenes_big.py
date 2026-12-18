#!/usr/bin/env python3
"""Held-out big synthetic scene for transfer testing (same machinery as #220 scenes.py,
larger grid 241x201 @10m, harder multi-object layout)."""
import argparse
import math
import subprocess
import tempfile
from pathlib import Path

import numpy as np

NX, NY = 241, 201
DX = DY = 10.0
X0 = Y0 = 0.0
CLASSES = ["shelf", "slope", "channel", "pit", "bank", "bay", "wall"]
NAME = "compound_reach"


def ramp(x, a, b):
    t = np.clip((x - a) / (b - a), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def grid_xy():
    xs = X0 + np.arange(NX, dtype=np.float64) * DX
    ys = Y0 + np.arange(NY, dtype=np.float64) * DY
    return np.meshgrid(xs, ys)


def segdist(x, y, pts):
    """pointwise distance from grid cells to polyline."""
    d2 = np.full(x.shape, 1e18)
    for (ax, ay), (bx, by) in zip(pts[:-1], pts[1:]):
        vx, vy = bx - ax, by - ay
        L2 = vx * vx + vy * vy
        t = np.clip(((x - ax) * vx + (y - ay) * vy) / L2, 0.0, 1.0)
        d2 = np.minimum(d2, (x - ax - t * vx) ** 2 + (y - ay - t * vy) ** 2)
    return np.sqrt(d2)


def ellipse(x, y, cx, cy, ax, ay):
    return np.exp(-0.5 * (((x - cx) / ax) ** 2 + ((y - cy) / ay) ** 2))


def coast_y(x):
    return 150.0 + 55.0 * np.sin(x / 260.0 + 0.7) + 45.0 * np.sin(x / 110.0)


def build(x, y):
    # --- base relief: shelf west->east slope + eastern steeper apron + noise stripes (west bait)
    z = 6.0 + 0.0035 * y + 0.001 * x
    slope_east = ramp(x, 1500.0, 1900.0)
    z = z + slope_east * (0.010 * (x - 1700.0))          # east apron ~ +10 m over 1000 m
    stripes = (1.0 - ramp(x, 800.0, 1200.0)) * 0.55 * np.sin(
        2.0 * math.pi * x / 230.0 + 1.2 * np.sin(y / 180.0))
    z = z + stripes

    # --- main curved channel (west->east, bends south)
    ch_pts = [(0.0, 1400.0), (500.0, 1330.0), (1000.0, 1180.0), (1600.0, 950.0), (2400.0, 820.0)]
    dmain = segdist(x, y, ch_pts)
    cut_main = 13.0 - np.maximum(0.0, dmain - 100.0) * 0.20   # 13 m cut, bed flat ±100 m, banks 0.2
    z = z + np.minimum(0.0, -cut_main) * 0 + np.clip(cut_main, 0, 13)   # add positive cut depth
    # --- narrow branch from north joining near (1250,1300)
    br_pts = [(1450.0, 2000.0), (1320.0, 1600.0), (1250.0, 1310.0)]
    dbr = segdist(x, y, br_pts)
    cut_br = 9.0 - np.maximum(0.0, dbr - 45.0) * 0.22
    z = z + np.clip(cut_br, 0, 9)

    # --- features
    pit_ch = 9.0 * ellipse(x, y, 1650, 960, 110, 70)      # deep pit ON channel bed
    pit_slope = 9.5 * ellipse(x, y, 2050, 1450, 130, 100) # deep pit on eastern slope
    pit_shelf = 7.0 * ellipse(x, y, 480, 480, 95, 80)     # compact pit in west shelf
    bank_ch1 = -6.5 * ellipse(x, y, 950, 1210, 140, 55)   # shoal inside main channel (edge)
    bank_ch2 = -5.0 * ellipse(x, y, 1400, 1060, 100, 45)  # second shoal in channel
    bank_slope = -7.0 * ellipse(x, y, 1950, 350, 160, 90) # bank on slope SE (near coast water)
    bank_shelf = -6.0 * ellipse(x, y, 430, 1700, 120, 90) # isolated shoal NW shelf
    for lift in (pit_ch, pit_slope, pit_shelf, bank_ch1, bank_ch2, bank_slope, bank_shelf):
        z = z + lift

    # --- land: south coast + quay rectangle
    cy = coast_y(x)
    coast = y < cy
    # shore-face taper: water shallows toward the coast/quay so contours >=4 m end offshore
    qedge = np.abs(x - 1750.0) * ((y > cy) & (y < cy + 130.0)) + 1e9 * ~((y > cy) & (y < cy + 130.0))
    dshore = np.minimum(np.abs(y - cy), qedge)
    z = np.minimum(z, 1.5 + 0.03 * np.maximum(0.0, dshore))
    z = np.where(coast, (y - cy) * 0.05, z)               # land ramps to 0 at line
    quay = (x >= 1750.0) & (x <= 2050.0) & (y >= cy) & (y <= cy + 120.0)
    z = np.where(quay, -2.0, z)
    water = ~(coast | quay)
    wf = water.astype(np.float64)

    # --- memberships (independent soft masks per class, like #220)
    m = {k: np.zeros_like(z) for k in CLASSES}
    ch_main = (1.0 - ramp(dmain, 105.0, 145.0)) * wf
    ch_br = (1.0 - ramp(dbr, 50.0, 85.0)) * wf
    wm = wf * (z > 1.0)
    m["channel"] = np.clip(np.maximum(np.clip(cut_main, 0, 13), np.clip(cut_br, 0, 9)) / 3.5, 0, 1) * wm
    m["pit"] = np.maximum.reduce([
        np.clip(pit_ch / 3.0, 0, 1), np.clip(pit_slope / 3.0, 0, 1),
        np.clip(pit_shelf / 3.0, 0, 1)]) * wm
    m["bank"] = np.maximum.reduce([
        np.clip(-bank_ch1 / 3.0, 0, 1), np.clip(-bank_ch2 / 3.0, 0, 1),
        np.clip(-bank_slope / 3.0, 0, 1), np.clip(-bank_shelf / 3.0, 0, 1)]) * wm
    # bay: shallow embayment inside the coast bulge west
    bay_r = np.sqrt(((x - 700.0) / 280.0) ** 2 + ((y - coast_y(x) - 160.0) / 200.0) ** 2)
    m["bay"] = (1.0 - ramp(bay_r, 0.8, 1.15)) * wf * (1.0 - m["channel"])
    # wall band along coast line and quay edge
    qb = (y > cy) & (y < cy + 130.0)
    dw = np.minimum(np.abs(y - cy), np.abs(x - 1750.0) * qb + 1e9 * ~qb)
    m["wall"] = (1.0 - ramp(dw, 8.0, 42.0)) * 1.0
    m["wall"] = np.where(water | (np.abs(y - cy) < 45), m["wall"], 0.0)
    # backgrounds
    occ = np.clip(m["channel"] + m["bay"], 0, 1)
    m["slope"] = (1.0 - occ) * wf * np.clip(slope_east + 0.4 * ramp(x, 1000, 1500), 0, 1)
    m["shelf"] = np.clip(wf - occ - m["slope"] - m["wall"] * 0.5, 0, 1)

    levels = [4, 6, 8, 10, 12, 14, 16, 18, 20, 22, 26, 30]
    extra = [(1650, 960), (2050, 1450), (480, 480), (950, 1210), (1400, 1060),
             (1950, 350), (430, 1700)]
    extra += [(x0, 1400 - 0.18 * x0) for x0 in (200, 700, 1100, 1500, 1900, 2300)]
    return z, m, levels, extra


def write_truth_grid(path, z):
    with open(path, "w") as f:
        f.write(f"{NX} {NY} {X0} {Y0} {DX} {DY}\n")
        for j in range(NY):
            f.write(" ".join(f"{z[j, i]:.4f}" for i in range(NX)) + "\n")


def sparse_soundings(z, levels, extra, seed=7):
    pts = []
    step = 190.0
    for r in range(1, int(2000.0 // step) + 1):
        for c in range(1, int(2400.0 // step) + 1):
            h1 = math.sin((r + 1) * 12.9898 + (c + 3) * 78.233 + seed * 37.719) * 43758.5453
            h2 = math.sin((r + 5) * 93.989 + (c + 1) * 67.345 + seed * 11.131) * 24634.6345
            jx = step * (c - 0.5) + 45.0 * (2.0 * (h1 - math.floor(h1)) - 1.0)
            jy = step * (r - 0.5) + 45.0 * (2.0 * (h2 - math.floor(h2)) - 1.0)
            if jx < 20 or jx > 2380 or jy < 20 or jy > 1980:
                continue
            i, j = int(round(jx / DX)), int(round(jy / DY))
            i, j = min(max(i, 0), NX - 1), min(max(j, 0), NY - 1)
            d = float(z[j, i])
            if d <= 0.8 or any(abs(d - lv) < 0.18 for lv in levels):
                continue
            pts.append((jx, jy, d))
    for ex, ey in extra:
        i, j = int(round(ex / DX)), int(round(ey / DY))
        i, j = min(max(i, 0), NX - 1), min(max(j, 0), NY - 1)
        d = float(z[j, i])
        if d > 0.0:
            pts.append((ex, ey, d))
    return pts


def write_extra(path, z, levels, extra):
    lines = []
    xs = np.linspace(0.0, 2400.0, 241)
    pts = " ".join(f"{x:.2f} {float(coast_y(x)):.2f}" for x in xs)
    lines.append("WALL COASTLINE 0.0 " + pts)
    ring = [(0.0, 0.0), (2400.0, 0.0)] + [(float(x), float(coast_y(x))) for x in xs[::-1]]
    lines.append("LAND " + " ".join(f"{x:.2f} {y:.2f}" for x, y in ring))
    # quay strip x in [1750,2050] from cy to cy+120 (land polygon + QUAY wall on west edge)
    qpts = [(1750.0, float(coast_y(1750))), (1750.0, float(coast_y(1750)) + 120.0)]
    qpts += [(2050.0, float(coast_y(2050)) + 120.0), (2050.0, float(coast_y(2050)))]
    lines.append("LAND " + " ".join(f"{x:.2f} {y:.2f}" for x, y in qpts))
    wall_pts = " ".join(f"1750.00 {y:.2f}" for y in np.linspace(coast_y(1750), coast_y(1750) + 120, 13))
    lines.append("WALL QUAY 2.0 " + wall_pts)
    for x, y, d in sparse_soundings(z, levels, extra):
        lines.append(f"SOUNDING {x:.2f} {y:.2f} {d:.4f}")
    path.write_text("\n".join(lines) + "\n")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", default=str(Path(__file__).resolve().parent))
    ap.add_argument("--grid-to-chart",
                    default=str(Path(__file__).resolve().parents[4] / "build" / "labs" / "grid_to_chart"))
    args = ap.parse_args()
    out = Path(args.out)
    g2c = args.grid_to_chart
    x, y = grid_xy()
    z, m, levels, extra = build(x, y)
    write_truth_grid(out / f"{NAME}.grid", z)
    mem = np.stack([np.clip(np.rint(m[c] * 100.0), 0, 100).astype(np.uint8) for c in CLASSES])
    np.save(out / f"{NAME}.members.npy", mem)
    with tempfile.NamedTemporaryFile("w", suffix=".extra", delete=False) as tf:
        ep = Path(tf.name)
    write_extra(ep, z, levels, extra)
    cmd = [g2c, str(out / f"{NAME}.grid"), str(out / f"{NAME}.chart"),
           "--levels", ",".join(f"{lv:g}" for lv in levels),
           "--scale", "100", "--sounding-step", "4", "--extra", str(ep)]
    subprocess.run(cmd, check=True)
    ep.unlink()
    print("wrote", out / f"{NAME}.chart")


if __name__ == "__main__":
    main()
