#!/usr/bin/env python3
"""Stage-3 gate (BRIEF §6): naive densified isobaths vs sparse source vs held-out truth.
Plotting only — reads exported data, draws. Deliberately shows the naive baseline's
terraces / angular kinks (zoom row) that Stage 4 geomorphology will beat.

Row 1 (full domain): BEFORE sparse chart | AFTER naive isobaths | TRUTH contours.
Row 2 (zoom, sparse interior): NAIVE | TRUTH | OVERLAY (naive red over truth gray) —
where the terracing is visible.

Usage: render_stage3.py <chart> <iso> <truth.grid> <tin> <out.png> [title]
"""
import sys

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402
import numpy as np  # noqa: E402
from matplotlib.cm import ScalarMappable  # noqa: E402
from matplotlib.collections import LineCollection  # noqa: E402
from matplotlib.colors import Normalize  # noqa: E402

from chartio import parse_chart, seg_lines  # noqa: E402
from view_triangulation import edges_xy, read_tin  # noqa: E402


def read_iso(path, with_confidence=False):
    """Parse .iso v1/v2 written by `leadline densify`.

    v1 segment rows have four geometry columns; ISO2 (#171) appends mean/min confidence. The
    default return shape is unchanged for older callers; with_confidence=True also returns rows.
    """
    with open(path) as fh:
        lines = [ln.split() for ln in fh if ln.strip()]
    if not lines or lines[0][0] not in ("ISO", "ISO2"):
        raise ValueError("not an ISO/ISO2 file: " + path)
    version = lines[0][0]
    scale, ox, oy = float(lines[0][1]), float(lines[0][2]), float(lines[0][3])
    levels = []
    confidence_rows = []
    i = 1
    while i < len(lines):
        row = lines[i]
        i += 1
        if row[0] == "META":
            continue
        if row[0] != "L":
            raise ValueError("bad .iso level row: " + " ".join(row))
        level, n = float(row[1]), int(row[2])
        segs = []
        confs = []
        for _ in range(n):
            vals = lines[i]
            i += 1
            need = 6 if version == "ISO2" else 4
            if len(vals) < need:
                raise ValueError("short .iso segment row")
            ax, ay, bx, by = (float(vals[j]) for j in range(4))
            segs.append([(ox + ax / scale, oy + ay / scale), (ox + bx / scale, oy + by / scale)])
            confs.append((float(vals[4]), float(vals[5])) if version == "ISO2" else None)
        levels.append((level, segs))
        confidence_rows.append((level, confs))
    return (levels, confidence_rows) if with_confidence else levels


def read_grid(path):
    t = open(path).read().split()
    nx, ny = int(t[0]), int(t[1])
    x0, y0, dx, dy = (float(v) for v in t[2:6])
    vals = np.array([float(v) for v in t[6:6 + nx * ny]]).reshape(ny, nx)
    return x0 + np.arange(nx) * dx, y0 + np.arange(ny) * dy, vals


def wall_lines(chart):
    s, ox, oy = chart["scale"], chart["ox"], chart["oy"]
    return [[(ox + a[0] / s, oy + a[1] / s), (ox + b[0] / s, oy + b[1] / s)]
            for w in chart["walls"] for a, b in zip(w, w[1:])]


def draw_iso(ax, iso, cmap, norm, lw):
    for lv, segs in iso:
        ax.add_collection(LineCollection(segs, colors=[cmap(norm(lv))], linewidths=lw, zorder=2))


def central_box(verts, frac=0.45):
    xs, ys = [p[0] for p in verts], [p[1] for p in verts]
    x0, x1, y0, y1 = min(xs), max(xs), min(ys), max(ys)
    mx, my = (x0 + x1) / 2, (y0 + y1) / 2
    hw, hh = (x1 - x0) * frac / 2, (y1 - y0) * frac / 2
    return (mx - hw, mx + hw, my - hh, my + hh)


def main():
    chart_p, iso_p, grid_p, tin_p, out = sys.argv[1:6]
    title = sys.argv[6] if len(sys.argv) > 6 else "Stage 3 — naive densified isobaths"

    chart = parse_chart(chart_p)
    iso = read_iso(iso_p)
    gx, gy, gz = read_grid(grid_p)
    verts, _d, tris, _ce = read_tin(tin_p)
    walls = wall_lines(chart)
    levels = [lv for lv, _ in iso]
    nseg = sum(len(s) for _, s in iso)
    norm = Normalize(vmin=min(levels), vmax=max(levels))
    cmap = plt.get_cmap("viridis")
    ex, ey, _ = edges_xy(verts, tris)
    tin_segs = [[(ex[i], ey[i]), (ex[i + 1], ey[i + 1])] for i in range(0, len(ex), 3)]
    bx0, bx1, by0, by1 = central_box(verts)

    fig, ax = plt.subplots(2, 3, figsize=(19, 12.5))

    # Row 1 — full domain
    for lv, segs in chart["contours"]:
        ax[0, 0].add_collection(LineCollection(seg_lines(segs, chart), colors="#7aa6c2", linewidths=1.0))
    ax[0, 0].add_collection(LineCollection(walls, colors="black", linewidths=2.5))
    ax[0, 0].set_title(f"BEFORE — sparse chart ({len(chart['contours'])} source contours)")

    ax[0, 1].add_collection(LineCollection(tin_segs, colors="#e9e9e9", linewidths=0.2, zorder=1))
    draw_iso(ax[0, 1], iso, cmap, norm, 0.8)
    ax[0, 1].add_collection(LineCollection(walls, colors="black", linewidths=2.5, zorder=4))
    ax[0, 1].set_title(f"AFTER — naive densified ({len(levels)} levels, {nseg} segs)")

    ax[0, 2].contour(gx, gy, gz, levels=levels, cmap="viridis", norm=norm, linewidths=0.8)
    ax[0, 2].set_title("TRUTH — held-out (smooth reference)")

    # Row 2 — zoom on the sparse interior (terraces visible)
    draw_iso(ax[1, 0], iso, cmap, norm, 1.4)
    ax[1, 0].set_title("NAIVE (zoom) — angular / terraced")
    ax[1, 1].contour(gx, gy, gz, levels=levels, cmap="viridis", norm=norm, linewidths=1.4)
    ax[1, 1].set_title("TRUTH (zoom) — smooth")
    ax[1, 2].contour(gx, gy, gz, levels=levels, colors="#bbbbbb", linewidths=1.6)
    for _lv, segs in iso:
        ax[1, 2].add_collection(LineCollection(segs, colors="#d62728", linewidths=0.9))
    ax[1, 2].set_title("OVERLAY — naive (red) vs truth (gray)")

    for a in ax[0]:
        a.set_aspect("equal")
        a.autoscale_view()
        a.set_xlabel("x, m")
    for a in ax[1]:
        a.set_aspect("equal")
        a.set_xlim(bx0, bx1)
        a.set_ylim(by0, by1)
        a.set_xlabel("x, m")
    ax[0, 0].set_ylabel("y, m")
    ax[1, 0].set_ylabel("y, m")
    fig.colorbar(ScalarMappable(norm=norm, cmap=cmap), ax=ax[0, 2], label="depth, m", shrink=0.8)
    fig.suptitle(f"{title} — advisory reconstruction, NOT navigational depth", fontsize=13)
    fig.savefig(out, dpi=125, bbox_inches="tight")
    print(f"wrote {out}: {len(levels)} levels, {nseg} isobath segments, zoom box "
          f"[{bx0:.0f},{bx1:.0f}]x[{by0:.0f},{by1:.0f}]")


if __name__ == "__main__":
    main()
