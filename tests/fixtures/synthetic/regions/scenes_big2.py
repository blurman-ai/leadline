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
NAME = "forked_inlet"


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
    return 1830.0 - 60.0 * np.sin(x / 270.0 + 0.4) - 40.0 * np.sin(x / 120.0)


def build(x, y):
    # --- base: gentle bowl, deeper centre-west, stripe bait in south-west
    z = 7.0 + 0.0018 * y + 0.0012 * x + 3.5 * np.exp(-0.5 * (((x - 700.0) / 700.0) ** 2 + ((y - 900.0) / 600.0) ** 2))
    slope_west = ramp(900.0 - x, 0.0, 500.0)
    z = z + slope_west * 0.008 * (900.0 - x)
    stripes = ramp(x, 300.0, 700.0) * (1.0 - ramp(y, 700.0, 900.0)) * 0.55 * np.sin(
        2.0 * math.pi * x / 210.0 + 1.1 * np.sin(y / 160.0))
    z = z + stripes

    # --- Y-channel: main arm W->E mid-map, fork splits to NE and SE after (1500,900)
    chA = [(0.0, 900.0), (600.0, 880.0), (1100.0, 900.0), (1500.0, 900.0)]
    chB = [(1500.0, 900.0), (1900.0, 1250.0), (2400.0, 1500.0)]   # NE arm toward coast
    chC = [(1500.0, 900.0), (2000.0, 650.0), (2400.0, 500.0)]    # SE arm
    dA = segdist(x, y, chA); dB = segdist(x, y, chB); dC = segdist(x, y, chC)
    dm = np.minimum(dA, np.minimum(dB, dC))
    cut = 14.0 - np.maximum(0.0, dm - 80.0) * 0.22
    z = z + np.clip(cut, 0, 14)

    # --- features
    pit_bed = 9.5 * ellipse(x, y, 1050, 900, 100, 60)        # deep pit ON channel bed (main arm)
    pit_slope = 8.5 * ellipse(x, y, 300, 1400, 120, 90)      # deep pit on western slope
    pit_sh = 6.0 * ellipse(x, y, 2100, 300, 90, 70)          # small pit SE shelf
    bank_armB = -6.5 * ellipse(x, y, 1950, 1290, 120, 55)    # shoal inside NE arm
    bank_armC = -5.5 * ellipse(x, y, 2050, 620, 110, 50)     # shoal inside SE arm
    bank_slope = -7.5 * ellipse(x, y, 500, 500, 150, 90)     # bank on west slope
    bank_shelf = -6.0 * ellipse(x, y, 1700, 1700, 110, 80)   # shoal north shelf
    for lift in (pit_bed, pit_slope, pit_sh, bank_armB, bank_armC, bank_slope, bank_shelf):
        z = z + lift

    # --- land: north coast + quay stub east
    cy = coast_y(x)
    coast = y > cy
    qedge = np.abs(x - 2050.0) * ((y < cy) & (y > cy - 130.0)) + 1e9 * ~((y < cy) & (y > cy - 130.0))
    dshore = np.minimum(np.abs(y - cy), qedge)
    z = np.minimum(z, 1.5 + 0.03 * np.maximum(0.0, dshore))
    z = np.where(coast, (cy - y) * 0.05, z)
    quay = (x >= 1950.0) & (x <= 2050.0) & (y <= cy) & (y >= cy - 120.0)
    z = np.where(quay, -2.0, z)
    water = ~(coast | quay)
    wf = water.astype(np.float64)

    # --- memberships
    m = {k: np.zeros_like(z) for k in CLASSES}
    chA_m = (1.0 - ramp(dA, 85.0, 125.0)) * wf
    chB_m = (1.0 - ramp(dB, 85.0, 125.0)) * wf
    chC_m = (1.0 - ramp(dC, 85.0, 125.0)) * wf
    wm = wf * (z > 1.0)
    m["channel"] = np.clip(np.clip(cut, 0, 14) / 3.5, 0, 1) * wm
    m["pit"] = np.maximum.reduce([
        np.clip(pit_bed / 3.0, 0, 1), np.clip(pit_slope / 3.0, 0, 1),
        np.clip(pit_sh / 3.0, 0, 1)]) * wm
    m["bank"] = np.maximum.reduce([
        np.clip(-bank_armB / 3.0, 0, 1), np.clip(-bank_armC / 3.0, 0, 1),
        np.clip(-bank_slope / 3.0, 0, 1), np.clip(-bank_shelf / 3.0, 0, 1)]) * wm
    bay_r = np.sqrt(((x - 400.0) / 300.0) ** 2 + ((y - coast_y(x) + 200.0) / 220.0) ** 2)
    m["bay"] = (1.0 - ramp(bay_r, 0.8, 1.15)) * wf * (1.0 - m["channel"])
    qb = (y < cy) & (y > cy - 130.0)
    dw = np.minimum(np.abs(y - cy), np.abs(x - 2050.0) * qb + 1e9 * ~qb)
    m["wall"] = np.where(water | (np.abs(y - cy) < 45), 1.0 - ramp(dw, 8.0, 42.0), 0.0)
    occ = np.clip(m["channel"] + m["bay"], 0, 1)
    m["slope"] = (1.0 - occ) * wf * np.clip(slope_west + 0.3 * ramp(900.0 - x, 200, 600), 0, 1)
    m["shelf"] = np.clip(wf - occ - m["slope"] - m["wall"] * 0.5, 0, 1)

    levels = [4, 6, 8, 10, 12, 14, 16, 18, 20, 22, 26, 30]
    extra = [(1050, 900), (300, 1400), (2100, 300), (1950, 1290), (2050, 620),
             (500, 500), (1700, 1700)]
    extra += [(x0, 900.0) for x0 in (200, 700, 1200)] + [(x0, 900 + 0.9 * (x0 - 1500)) for x0 in (1700, 2100)]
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
    ring = [(x, float(coast_y(x))) for x in xs] + [(2400.0, 2000.0), (0.0, 2000.0)]
    lines.append("LAND " + " ".join(f"{x:.2f} {y:.2f}" for x, y in ring))
    qpts = [(2050.0, float(coast_y(2050))), (2050.0, float(coast_y(2050)) - 120.0)]
    qpts += [(1950.0, float(coast_y(1950)) - 120.0), (1950.0, float(coast_y(1950)))]
    lines.append("LAND " + " ".join(f"{x:.2f} {y:.2f}" for x, y in qpts))
    wall_pts = " ".join(f"2050.00 {y:.2f}" for y in np.linspace(coast_y(2050) - 120, coast_y(2050), 13))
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
