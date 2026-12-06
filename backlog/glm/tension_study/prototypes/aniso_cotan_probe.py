#!/usr/bin/env python3
"""Q5 prototype: contour-strike anisotropic smoothing on one worst reach patch.

Motivation (Q4): GR4APP12 reach #1 (refcomp 53, centroid ~(17201, 10014)) is parameter-invariant
across tensionScale (309.8 m at every s) and its deviation is ALONG-strip dominated
(median |along| 348 m vs |cross| 98 m, bend 59°) — the isotropic operator bleeds along the
isobath instead of following it (Merwade et al. 2006, DOI 10.1016/j.jhydrol.2006.06.018).

Self-contained prototype (numpy + matplotlib, NO scipy, never touches src/). It mirrors the
bench protocol in miniature on a patch of the real chart:

  1. Parse the .chart text format the way `src/chart.cpp` does: world = origin + int / scale
     (META scaleX scaleY originX originY). Keep CONTOUR segments intersecting the patch box.
  2. Target depth = depth of the contour nearest the patch centroid.
  3. Chain that depth's segments into polylines, resample at `--step` m -> truth points;
     hold out every other point (50% holdout, like `naive_worst_probe`).
  4. Raster mesh: uniform grid (`--mesh` m) over the patch; nodes near any constraint
     (visible target points, other-depth contour vertices, soundings) are PINNED to that
     value; every other node is free.
  5. Smooth the free nodes with data-pinned weighted Laplacian Jacobi sweeps. Edge weights
     are uniform-grid cotangent weights (weight 2 on the 4-neighbourhood, i.e. cot(pi/4)
     per right-triangle pair) times a conductance:
         isotropic  : c = 1
         anisotropic: c = 1 + alpha * max(0, edge_dir . local_strike)^2
     where `local_strike` is the contour tangent of the nearest VISIBLE target point
     (no leak of hidden geometry), applied within `--strike-radius`.
  6. Extract the reconstructed isobath from each smoothed field with matplotlib contour
     and measure the plan-view distance of every truth point (hidden included) to the
     nearest reconstructed vertex — the direction the probe's dir-1 population uses.

Stated simplifications vs the C++ pipeline: no DEPARE bracket clamping, no ODT densification,
Jacobi sweeps instead of PCG, uniform-grid mesh instead of the adaptive TIN. Absolute numbers
are NOT comparable to Table 1; only the isotropic-vs-anisotropic DELTA inside this controlled
setting is the measured quantity.

Example:
  python3 aniso_cotan_probe.py --chart ../../../data/enc/crossband/GR4APP12.chart \
      --cx 17201 --cy 10014
"""

from __future__ import annotations

import argparse
from collections import defaultdict
from pathlib import Path

import numpy as np
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt


def seg_intersects_box(x1, y1, x2, y2, bx0, by0, bx1, by1) -> bool:
    """True if segment intersects the axis-aligned box (Liang-Barsky)."""
    dx, dy = x2 - x1, y2 - y1
    t0, t1 = 0.0, 1.0
    for p, q in ((-dx, x1 - bx0), (dx, bx1 - x1), (-dy, y1 - by0), (dy, by1 - y1)):
        if p == 0:
            if q < 0:
                return False
            continue
        r = q / p
        if p < 0:
            if r > t1:
                return False
            t0 = max(t0, r)
        else:
            if r < t0:
                return False
            t1 = min(t1, r)
    return True


def parse_chart(path: Path, cx: float, cy: float, half: float):
    """Return (contour_segments, soundings) touching [cx±half, cy±half], in world metres.

    contour_segments: dict depth -> list[(x1, y1, x2, y2)]
    """
    bx0, by0, bx1, by1 = cx - half, cy - half, cx + half, cy + half
    segments = defaultdict(list)
    soundings = []
    scaleX = scaleY = 1.0
    originX = originY = 0.0
    sec = None
    with path.open() as f:
        for line in f:
            t = line.split()
            if not t:
                continue
            if t[0] == "META":
                vals = [float(v) for v in t[1:]]
                scaleX = vals[0]
                scaleY = vals[1] if len(vals) >= 4 else vals[0]
                originX = vals[2] if len(vals) >= 4 else vals[1]
                originY = vals[3] if len(vals) >= 4 else vals[2]
                sec = None
                continue
            if t[0] == "CONTOUR":
                sec = ("C", float(t[1]))
                continue
            if t[0] == "SOUNDING":
                sec = ("S", None)
                continue
            if t[0] in ("DEPARE", "WALL", "LAND") or t[0].startswith("#"):
                sec = None
                continue
            if sec is None:
                continue
            if sec[0] == "C":
                x1 = originX + int(t[0]) / scaleX
                y1 = originY + int(t[1]) / scaleY
                x2 = originX + int(t[2]) / scaleX
                y2 = originY + int(t[3]) / scaleY
                if seg_intersects_box(x1, y1, x2, y2, bx0, by0, bx1, by1):
                    segments[sec[1]].append((x1, y1, x2, y2))
            else:
                x = originX + int(t[0]) / scaleX
                y = originY + int(t[1]) / scaleY
                if bx0 <= x <= bx1 and by0 <= y <= by1:
                    soundings.append((x, y, float(t[2])))
    return segments, soundings


def chain_polylines(segs, tol=1.0):
    """Greedy chaining of unordered segments into polylines (endpoint match within tol)."""
    endpoints = defaultdict(list)
    for i, (x1, y1, x2, y2) in enumerate(segs):
        endpoints[(round(x1, 1), round(y1, 1))].append((i, 0))
        endpoints[(round(x2, 1), round(y2, 1))].append((i, 1))
    used = set()
    polys = []
    for i0 in range(len(segs)):
        if i0 in used:
            continue
        poly = [segs[i0][:2], segs[i0][2:]]
        used.add(i0)
        for at_head in (False, True):
            while True:
                tip = np.array(poly[0] if at_head else poly[-1])
                key = (round(tip[0], 1), round(tip[1], 1))
                nxt = None
                for j, end in endpoints.get(key, []):
                    if j in used:
                        continue
                    # end==0 -> shared endpoint is this segment's START; end==1 -> its END
                    p_end = np.array(segs[j][:2]) if end == 0 else np.array(segs[j][2:4])
                    if np.hypot(*(p_end - tip)) <= tol:
                        p_start = np.array(segs[j][2:4]) if end == 0 else np.array(segs[j][:2])
                        nxt = (j, p_start)
                        break
                if nxt is None:
                    break
                j, p_start = nxt
                used.add(j)
                if at_head:
                    poly.insert(0, list(p_start))
                else:
                    poly.append(list(p_start))
        polys.append(np.array(poly))
    return polys


def resample(poly: np.ndarray, step: float) -> np.ndarray:
    """Arc-length resampling of an open polyline into points every `step` metres."""
    d = np.hypot(*(np.diff(poly, axis=0).T))
    s = np.concatenate([[0.0], np.cumsum(d)])
    n = max(int(s[-1] / step), 1)
    targets = np.linspace(0.0, s[-1], n + 1)
    out = [poly[0]]
    j = 0
    for t in targets[1:]:
        while j < len(d) and s[j + 1] < t:
            j += 1
        if j >= len(d):
            out.append(poly[-1])
            continue
        f = (t - s[j]) / max(d[j], 1e-9)
        out.append(poly[j] + f * (poly[j + 1] - poly[j]))
    return np.array(out)


def smooth_grid(z: np.ndarray, pinned: np.ndarray, cond_h: np.ndarray, cond_v: np.ndarray,
                iters: int, omega: float = 0.4) -> np.ndarray:
    """Jacobi sweeps of data-pinned weighted Laplacian smoothing on a grid.

    cond_h[i, j] is the conductance of the edge between (i, j) and (i, j+1);
    cond_v[i, j] is the conductance between (i, j) and (i+1, j). Uniform-grid cotangent
    weights: each 4-neighbour edge carries weight 2 (cot(pi/4) per right-triangle pair).
    """
    z = z.copy()
    w = 2.0
    for _ in range(iters):
        zn = z.copy()
        acc = np.zeros_like(z)
        sw = np.zeros_like(z)
        # left / right neighbours: cond_h[i, j] is the edge between (i, j) and (i, j+1)
        acc[:, 1:] += w * cond_h * z[:, :-1]
        acc[:, :-1] += w * cond_h * z[:, 1:]
        sw[:, 1:] += w * cond_h
        sw[:, :-1] += w * cond_h
        # up / down neighbours: cond_v[i, j] is the edge between (i, j) and (i+1, j)
        acc[1:, :] += w * cond_v * z[:-1, :]
        acc[:-1, :] += w * cond_v * z[1:, :]
        sw[1:, :] += w * cond_v
        sw[:-1, :] += w * cond_v
        mask = sw > 0
        zn[mask] = (1.0 - omega) * z[mask] + omega * (acc[mask] / sw[mask])
        zn[pinned] = z[pinned]
        z = zn
    return z


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("--chart", type=Path, required=True)
    ap.add_argument("--cx", type=float, default=17201.0)
    ap.add_argument("--cy", type=float, default=10014.0)
    ap.add_argument("--half", type=float, default=4000.0, help="patch half-size (m)")
    ap.add_argument("--core", type=float, default=2500.0, help="evaluation core half-size (m)")
    ap.add_argument("--step", type=float, default=25.0)
    ap.add_argument("--mesh", type=float, default=75.0, help="smoothing grid step (m)")
    ap.add_argument("--depth", type=float, default=0.0, help="target isobath depth (0=auto)")
    ap.add_argument("--pin", type=float, default=60.0, help="pin radius around constraints (m)")
    ap.add_argument("--iters", type=int, default=400)
    ap.add_argument("--strike-radius", type=float, default=1500.0)
    ap.add_argument("--alpha", type=float, nargs="+", default=[4.0, 16.0])
    args = ap.parse_args()

    segments, soundings = parse_chart(args.chart, args.cx, args.cy, args.half)
    if not segments:
        raise SystemExit("no contours intersect the patch")

    def seg_dist_to_centroid(s):
        p = np.array([args.cx, args.cy])
        a, b = np.array(s[:2]), np.array(s[2:4])
        ab = b - a
        t0 = np.clip(np.dot(p - a, ab) / max(np.dot(ab, ab), 1e-9), 0.0, 1.0)
        return float(np.linalg.norm(p - (a + t0 * ab)))

    depths = sorted(segments)
    target = args.depth if args.depth else min(depths, key=lambda d: min(seg_dist_to_centroid(s) for s in segments[d]))
    nearest_target = min(seg_dist_to_centroid(s) for s in segments[target])
    print(f"patch depths: {depths}; target depth = {target} m (nearest visible arc "
          f"{nearest_target:.0f} m from centroid); {len(soundings)} soundings")

    polys = chain_polylines(segments[target])
    truth_pts = [resample(p, args.step) for p in polys if len(p) >= 2]
    all_truth = np.vstack(truth_pts)
    print(f"target polylines: {len(truth_pts)}, truth samples: {len(all_truth)} @ {args.step} m")

    # --- constraints: visible half of target contour + other-depth contour vertices + soundings
    cpts, cvals = [], []
    visible_pts = []
    strikes = []
    for poly in truth_pts:
        vis = poly[0::2]  # 50% holdout, mirrors the bench
        visible_pts.append(vis)
        cpts.extend(vis.tolist())
        cvals.extend([target] * len(vis))
        if len(vis) >= 3:
            t = np.gradient(vis, axis=0)
        elif len(vis) == 2:
            t = np.array([vis[1] - vis[0], vis[1] - vis[0]])
        else:
            t = np.zeros((1, 2))
        t = t / np.maximum(np.linalg.norm(t, axis=1, keepdims=True), 1e-9)
        strikes.extend(t.tolist())
    n_other = 0
    for d, segs in segments.items():
        if d == target:
            continue
        for s in segs:
            cpts.extend([s[:2], s[2:4]])
            cvals.extend([d, d])
            n_other += 2
    for x, y, z in soundings:
        cpts.append([x, y])
        cvals.append(z)
    cpts = np.array(cpts)
    cvals = np.array(cvals)
    print(f"constraints: {len(cpts)} (visible target {sum(len(v) for v in visible_pts)}, "
          f"other-depth {n_other}, soundings {len(soundings)})")

    # --- mesh grid over the patch
    gx = np.arange(args.cx - args.half, args.cx + args.half + 0.5 * args.mesh, args.mesh)
    gy = np.arange(args.cy - args.half, args.cy + args.half + 0.5 * args.mesh, args.mesh)
    XX, YY = np.meshgrid(gx, gy)  # rows = y, cols = x
    z = np.full(XX.shape, target, dtype=float)
    pinned = np.zeros(XX.shape, dtype=bool)
    # pin nodes near constraints to the nearest constraint value
    for i0 in range(0, len(cpts), 512):
        sl = slice(i0, i0 + 512)
        d2 = (XX[None, :, :] - cpts[sl, 0][:, None, None]) ** 2 + \
             (YY[None, :, :] - cpts[sl, 1][:, None, None]) ** 2
        near = d2 <= args.pin ** 2
        for ci in np.where(near.any(axis=(1, 2)))[0]:
            nodes = np.where(near[ci])
            z[nodes] = cvals[i0 + ci]
            pinned[nodes] = True
    print(f"mesh: {XX.shape[0]}x{XX.shape[1]} nodes @ {args.mesh} m; pinned {int(pinned.sum())}")

    # strike field per node: tangent of nearest visible target point (0 if far)
    vis_all = np.vstack(visible_pts)
    stk_all = np.vstack(strikes)
    strike_field = np.zeros((XX.shape[0], XX.shape[1], 2))
    for i0 in range(0, XX.size, 4096):
        sl = np.unravel_index(np.arange(i0, min(i0 + 4096, XX.size)), XX.shape)
        d2 = (XX[sl] - vis_all[:, 0][:, None]) ** 2 + (YY[sl] - vis_all[:, 1][:, None]) ** 2
        jmin = d2.argmin(axis=0)
        dmin = np.sqrt(d2.min(axis=0))
        ok = dmin <= args.strike_radius
        sf = np.zeros((len(jmin), 2))
        sf[ok] = stk_all[jmin[ok]]
        strike_field[sl] = sf
    # unit edge directions (grid: horizontal = (1,0), vertical = (0,1))
    dir_h = np.tile(np.array([1.0, 0.0]), (XX.shape[0], XX.shape[1] - 1, 1))
    dir_v = np.tile(np.array([0.0, 1.0]), (XX.shape[0] - 1, XX.shape[1], 1))
    dot_h = (strike_field[:, :-1, :] * dir_h).sum(axis=2)
    dot_v = (strike_field[:-1, :, :] * dir_v).sum(axis=2)

    def conductances(alpha: float):
        if alpha <= 0:
            return np.ones((XX.shape[0], XX.shape[1] - 1)), np.ones((XX.shape[0] - 1, XX.shape[1]))
        return 1.0 + alpha * np.maximum(dot_h, 0.0) ** 2, 1.0 + alpha * np.maximum(dot_v, 0.0) ** 2

    def evaluate(zfield: np.ndarray, label: str) -> dict:
        # extract the target isobath on a dense grid inside the core box, measure truth->recon
        ex = np.arange(args.cx - args.core, args.cx + args.core, 20.0)
        ey = np.arange(args.cy - args.core, args.cy + args.core, 20.0)
        EX, EY = np.meshgrid(ex, ey)
        # bilinear sample of the mesh field
        fx = np.clip((EX - gx[0]) / args.mesh, 0, len(gx) - 1.001)
        fy = np.clip((EY - gy[0]) / args.mesh, 0, len(gy) - 1.001)
        ix = fx.astype(int)
        iy = fy.astype(int)
        tx = fx - ix
        ty = fy - iy
        zgrid = ((1 - tx) * (1 - ty) * zfield[iy, ix] + tx * (1 - ty) * zfield[iy, ix + 1]
                 + (1 - tx) * ty * zfield[iy + 1, ix] + tx * ty * zfield[iy + 1, ix + 1])
        fig = plt.figure()
        cs = fig.add_subplot().contour(EX, EY, zgrid, levels=[target])
        plt.close(fig)
        paths = cs.get_paths() if hasattr(cs, "get_paths") else cs.collections[0].get_paths()
        rec = []
        for path in paths:
            for seg in path.to_polygons():
                rec.extend(seg.tolist())
        rec = np.array(rec)
        if len(rec) == 0:
            print(f"{label}: reconstructed isobath EMPTY")
            return {"label": label, "mean": float("nan"), "med": float("nan"),
                    "p95": float("nan"), "frac_gt_100": float("nan")}
        devs = np.empty(len(all_truth))
        for i0 in range(0, len(all_truth), 1024):
            sl = slice(i0, i0 + 1024)
            d2 = ((all_truth[sl, None, :] - rec[None, :, :]) ** 2).sum(axis=2)
            devs[sl] = np.sqrt(d2.min(axis=1))
        stats = {"mean": float(devs.mean()), "med": float(np.median(devs)),
                 "p95": float(np.percentile(devs, 95)),
                 "frac_gt_100": float((devs > 100).mean())}
        print(f"{label}: mean={stats['mean']:.1f} med={stats['med']:.1f} p95={stats['p95']:.1f} "
              f"frac>100m={100*stats['frac_gt_100']:.1f}% (n_truth={len(all_truth)}, n_recon={len(rec)})")
        stats["label"] = label
        return stats

    results = []
    ch0, cv0 = conductances(0.0)
    z_iso = smooth_grid(z, pinned, ch0, cv0, args.iters)
    results.append(evaluate(z_iso, f"isotropic (iters={args.iters})"))
    for alpha in args.alpha:
        ch, cv = conductances(alpha)
        z_an = smooth_grid(z, pinned, ch, cv, args.iters)
        results.append(evaluate(z_an, f"anisotropic alpha={alpha}"))

    print("\n| variant | mean (m) | median (m) | p95 (m) | frac>100 m |")
    print("|---|---:|---:|---:|---:|")
    for r in results:
        print(f"| {r['label']} | {r['mean']:.1f} | {r['med']:.1f} | {r['p95']:.1f} "
              f"| {100*r.get('frac_gt_100', float('nan')):.1f}% |")


if __name__ == "__main__":
    main()
