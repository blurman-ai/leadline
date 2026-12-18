"""Held-out blind scene 3: confluence — two meandering channels merge mid-map,
single outlet to a wavy EAST coast. Pits on bed/slope/shelf, banks in channel,
on slope, on shelf."""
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
NAME = "twin_estuary"


def ramp(x, a, b):
    t = np.clip((x - a) / (b - a), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def grid_xy():
    xs = X0 + np.arange(NX, dtype=np.float64) * DX
    ys = Y0 + np.arange(NY, dtype=np.float64) * DY
    return np.meshgrid(xs, ys)


def segdist(x, y, pts):
    d2 = np.full(x.shape, 1e18)
    for (ax, ay), (bx, by) in zip(pts[:-1], pts[1:]):
        vx, vy = bx - ax, by - ay
        L2 = vx * vx + vy * vy
        t = np.clip(((x - ax) * vx + (y - ay) * vy) / L2, 0.0, 1.0)
        d2 = np.minimum(d2, (x - ax - t * vx) ** 2 + (y - ay - t * vy) ** 2)
    return np.sqrt(d2)


def ellipse(x, y, cx, cy, ax, ay):
    return np.exp(-0.5 * (((x - cx) / ax) ** 2 + ((y - cy) / ay) ** 2))


def coast_x(y):
    return 2050.0 + 60.0 * np.sin(y / 280.0 + 0.4) + 40.0 * np.sin(y / 95.0)


def build(x, y):
    # --- base: gentle rise east->west (shallow west, deeper toward east coast approach),
    # N-S slope band, stripe bait in the south
    z = 5.5 + 0.004 * x + 0.0008 * y
    z = z + 2.8 * np.exp(-0.5 * (((x - 1700.0) / 650.0) ** 2 + ((y - 1000.0) / 700.0) ** 2))
    slope_north = ramp(y - 1500.0, 0.0, 400.0)
    z = z + slope_north * 0.006 * (y - 1500.0)
    stripes = ramp(800.0 - y, 300.0, 600.0) * ramp(x, 200.0, 500.0) * (1.0 - ramp(x, 1700.0, 2100.0)) \
        * 0.5 * np.sin(2.0 * math.pi * y / 180.0 + 0.9 * np.sin(x / 140.0))
    z = z + stripes

    # --- confluence: two channels from west edge (y=520 and y=1450), merge at (1250,1000),
    # single outlet east to coast
    ch1 = [(0.0, 520.0), (450.0, 620.0), (850.0, 780.0), (1250.0, 1000.0)]
    ch2 = [(0.0, 1450.0), (500.0, 1380.0), (900.0, 1200.0), (1250.0, 1000.0)]
    ch3 = [(1250.0, 1000.0), (1700.0, 1050.0), (2400.0, 1000.0)]
    d1 = segdist(x, y, ch1); d2 = segdist(x, y, ch2); d3 = segdist(x, y, ch3)
    dm = np.minimum(d1, np.minimum(d2, d3))
    cut = 13.0 - np.maximum(0.0, dm - 75.0) * 0.22
    z = z + np.clip(cut, 0, 13)

    # --- features
    pit_bed1 = 9.0 * ellipse(x, y, 620, 660, 95, 55)         # on bed of channel 1
    pit_bed3 = 8.0 * ellipse(x, y, 1850, 1030, 90, 50)       # on bed of outlet channel
    pit_slope = 8.5 * ellipse(x, y, 400, 1750, 120, 80)      # on northern slope
    pit_sh = 5.5 * ellipse(x, y, 1100, 300, 80, 60)          # small pit, south shelf
    bank_ch2 = -6.0 * ellipse(x, y, 700, 1300, 110, 50)      # shoal inside channel 2
    bank_ch3 = -6.5 * ellipse(x, y, 1450, 1010, 100, 45)     # shoal inside outlet
    bank_slope = -7.0 * ellipse(x, y, 900, 1650, 140, 80)    # bank on northern slope
    bank_shelf = -5.5 * ellipse(x, y, 1500, 420, 100, 70)    # shoal on south shelf
    for lift in (pit_bed1, pit_bed3, pit_slope, pit_sh,
                 bank_ch2, bank_ch3, bank_slope, bank_shelf):
        z = z + lift

    # --- land: EAST coast (vertical), quay stub pointing west at y~1500
    cx = coast_x(y)
    coast = x > cx
    qedge = np.abs(y - 1500.0) * ((x < cx) & (x > cx - 130.0)) + 1e9 * ~((x < cx) & (x > cx - 130.0))
    dshore = np.minimum(np.abs(x - cx), qedge)
    z = np.minimum(z, 1.5 + 0.03 * np.maximum(0.0, dshore))
    z = np.where(coast, (x - cx) * 0.05, z)
    quay = (y >= 1420.0) & (y <= 1500.0) & (x <= cx) & (x >= cx - 120.0)
    z = np.where(quay, -2.0, z)
    water = ~(coast | quay)
    wf = water.astype(np.float64)

    # --- memberships
    m = {k: np.zeros_like(z) for k in CLASSES}
    c1 = (1.0 - ramp(d1, 80.0, 120.0)) * wf
    c2 = (1.0 - ramp(d2, 80.0, 120.0)) * wf
    c3 = (1.0 - ramp(d3, 80.0, 120.0)) * wf
    wm = wf * (z > 1.0)
    m["channel"] = np.clip(np.clip(cut, 0, 13) / 3.5, 0, 1) * wm
    m["pit"] = np.maximum.reduce([
        np.clip(pit_bed1 / 3.0, 0, 1), np.clip(pit_bed3 / 3.0, 0, 1),
        np.clip(pit_slope / 3.0, 0, 1), np.clip(pit_sh / 3.0, 0, 1)]) * wm
    m["bank"] = np.maximum.reduce([
        np.clip(-bank_ch2 / 3.0, 0, 1), np.clip(-bank_ch3 / 3.0, 0, 1),
        np.clip(-bank_slope / 3.0, 0, 1), np.clip(-bank_shelf / 3.0, 0, 1)]) * wm
    bay_r = np.sqrt(((x - (coast_x(300) - 160.0)) / 280.0) ** 2 + ((y - 300.0) / 200.0) ** 2)
    m["bay"] = (1.0 - ramp(bay_r, 0.8, 1.15)) * wf * (1.0 - m["channel"])
    qb = (x < cx) & (x > cx - 130.0)
    dw = np.minimum(np.abs(x - cx), np.abs(y - 1500.0) * qb + 1e9 * ~qb)
    m["wall"] = np.where(water | (np.abs(x - cx) < 45), 1.0 - ramp(dw, 8.0, 42.0), 0.0)
    occ = np.clip(m["channel"] + m["bay"], 0, 1)
    m["slope"] = (1.0 - occ) * wf * np.clip(slope_north + 0.3 * ramp(y - 1400.0, 200, 500), 0, 1)
    m["shelf"] = np.clip(wf - occ - m["slope"] - m["wall"] * 0.5, 0, 1)

    levels = [4, 6, 8, 10, 12, 14, 16, 18, 20, 22, 26, 30]
    extra = [(620, 660), (1850, 1030), (400, 1750), (1100, 300),
             (700, 1300), (1450, 1010), (900, 1650), (1500, 420)]
    extra += [(x0, 520 + 0.15 * x0) for x0 in (200, 600, 1000)]
    return z, m, levels, extra


def write_truth_grid(path, z):
    with open(path, "w") as f:
        f.write(f"{NX} {NY} {X0} {Y0} {DX} {DY}\n")
        for j in range(NY):
            f.write(" ".join(f"{z[j, i]:.4f}" for i in range(NX)) + "\n")


def sparse_soundings(z, levels, extra, seed=11):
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
    ys = np.linspace(0.0, 2000.0, 201)
    pts = " ".join(f"{float(coast_x(y)):.2f} {y:.2f}" for y in ys)
    lines.append("WALL COASTLINE 0.0 " + pts)
    ring = [(float(coast_x(y)), float(y)) for y in ys] + [(2400.0, 2000.0), (2400.0, 0.0)]
    lines.append("LAND " + " ".join(f"{x:.2f} {y:.2f}" for x, y in ring))
    cx0 = float(coast_x(1500.0))
    qpts = [(cx0, 1500.0), (cx0 - 120.0, 1500.0), (cx0 - 120.0, 1420.0), (float(coast_x(1420.0)), 1420.0)]
    lines.append("LAND " + " ".join(f"{x:.2f} {y:.2f}" for x, y in qpts))
    wall_pts = " ".join(f"{x:.2f} 1460.00" for x in np.linspace(cx0 - 120, cx0, 13))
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
