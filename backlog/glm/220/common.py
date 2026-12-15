#!/usr/bin/env python3
"""Shared readers/math for the #220 synthetic morphology testbed (no pipeline logic)."""
from __future__ import annotations

import math
from pathlib import Path

import numpy as np

NX, NY = 121, 101
DX = DY = 10.0
X0 = Y0 = 0.0
CLASSES = ["shelf", "slope", "channel", "pit", "bank", "bay", "wall"]
ROOT = Path(__file__).resolve().parents[3]
FIXTURES = ROOT / "tests/fixtures/synthetic/regions"
SCENES = [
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


def load_truth(scene: str, fixtures: Path = FIXTURES):
    mem = np.load(fixtures / f"{scene}.members.npy").astype(np.float64) / 100.0
    return {c: mem[k] for k, c in enumerate(CLASSES)}


def load_features(path: Path):
    with open(path) as f:
        cols = f.readline().strip().split("\t")
    arr = np.loadtxt(path, skiprows=1, delimiter="\t")
    out = {}
    for k, name in enumerate(cols):
        out[name] = arr[:, k].reshape(NY, NX)
    return out


def gaussian_kernel(sigma):
    r = max(1, int(math.ceil(3.0 * sigma)))
    x = np.arange(-r, r + 1, dtype=np.float64)
    k = np.exp(-0.5 * (x / sigma) ** 2)
    return k / k.sum()


def gaussian_blur(a, sigma):
    k = gaussian_kernel(sigma)
    r = len(k) // 2
    p = np.pad(a, ((0, 0), (r, r)), mode="edge")
    out = np.zeros_like(a)
    for t, w in enumerate(k):
        out += w * p[:, t : t + a.shape[1]]
    p = np.pad(out, ((r, r), (0, 0)), mode="edge")
    out2 = np.zeros_like(a)
    for t, w in enumerate(k):
        out2 += w * p[t : t + a.shape[0], :]
    return out2


def screened_poisson(field, alpha=4.0, iters=120, conductance=None):
    """Solve (I - alpha * div(g grad)) u = f on the grid, Neumann edges, Jacobi iterations."""
    f = np.nan_to_num(field, nan=0.0, posinf=0.0, neginf=0.0)
    if conductance is None:
        gx = np.ones((NY, NX - 1), dtype=np.float64)
        gy = np.ones((NY - 1, NX), dtype=np.float64)
    else:
        gx, gy = conductance
    u = f.copy()
    for _ in range(iters):
        acc = np.zeros_like(u)
        diag = np.ones_like(u)
        acc[:, :-1] += gx * u[:, 1:]
        acc[:, 1:] += gx * u[:, :-1]
        diag[:, :-1] += alpha * gx
        diag[:, 1:] += alpha * gx
        acc[:-1, :] += gy * u[1:, :]
        acc[1:, :] += gy * u[:-1, :]
        diag[:-1, :] += alpha * gy
        diag[1:, :] += alpha * gy
        u = (f + alpha * acc) / diag
    return np.clip(u, 0.0, None)


def parse_chart_soundings(chart_path: Path):
    """Return list of world (x, y) for all chart SOUNDING entries (chart-only input)."""
    lines = chart_path.read_text().splitlines()
    scale = 100.0
    ox = oy = 0.0
    pts = []
    i = 0
    while i < len(lines):
        tok = lines[i].split()
        if not tok:
            i += 1
            continue
        if tok[0] == "META":
            vals = [float(v) for v in tok[1:]]
            if len(vals) >= 4:
                scale, _, ox, oy = vals
            else:
                scale, ox, oy = vals
        elif tok[0] == "SOUNDING":
            n = int(tok[1])
            for k in range(n):
                p = lines[i + 1 + k].split()
                if not p:
                    continue
                pts.append((float(p[0]) / scale + ox, float(p[1]) / scale + oy))
            i += n
        i += 1
    return pts


def sounding_gap_mask(scene: str, radius_m=150.0, fixtures: Path = FIXTURES):
    pts = parse_chart_soundings(fixtures / f"{scene}.chart")
    xs = X0 + np.arange(NX) * DX
    ys = Y0 + np.arange(NY) * DY
    xx, yy = np.meshgrid(xs, ys)
    dmin = np.full_like(xx, 1.0e9)
    for px, py in pts:
        dmin = np.minimum(dmin, np.hypot(xx - px, yy - py))
    return dmin >= radius_m
