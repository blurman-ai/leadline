#!/usr/bin/env python3
"""#207 gallery: 1x1 km zooms of the worst places in a product `.iso`.

Plotting only — reads the case list written by

    iso_quality --iso <cell>.iso --chart <cell>.chart --worst 5 --gallery <dir>

(`<cell>_breaks.tsv`, `<cell>_rings.tsv`), the `.iso` itself and the chart through tools/chartio.py.
Each case is drawn twice: the 1x1 km window (what the cell looks like there) and a 100 m zoom (the
defect itself, which an 8x8 km headline hides). Draws the chart's own contours and soundings, the
audited product level in red, the neighbouring product levels in grey, and — for a ring — the ring
polygon filled.

usage: plot_product_audit.py <gallery_dir> [window_half_m] [zoom_half_m]
"""
import glob
import os
import sys

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402
from matplotlib.collections import LineCollection  # noqa: E402

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import chartio  # noqa: E402


def read_iso(path):
    """Segment rows of an ISO/ISO2 file in world metres, grouped by level."""
    with open(path) as fh:
        rows = [ln.split() for ln in fh if ln.strip()]
    if not rows or rows[0][0] not in ("ISO", "ISO2"):
        raise ValueError("not an ISO/ISO2 file: " + path)
    scale, ox, oy = float(rows[0][1]), float(rows[0][2]), float(rows[0][3])
    columns = 6 if rows[0][0] == "ISO2" else 4
    levels, i = {}, 1
    while i < len(rows):
        row = rows[i]
        i += 1
        if row[0] == "META":
            continue
        level, count = float(row[1]), int(row[2])
        segs = levels.setdefault(level, [])
        for _ in range(count):
            vals = rows[i]
            i += 1
            if len(vals) < columns:
                raise ValueError("short .iso segment row")
            ax, ay, bx, by = (float(vals[j]) for j in range(4))
            segs.append([(ox + ax / scale, oy + ay / scale), (ox + bx / scale, oy + by / scale)])
    return levels


def read_cases(path):
    if not os.path.exists(path):
        return []
    with open(path) as fh:
        columns = len(fh.readline().split("\t"))
        return [ln.rstrip("\n").split("\t") for ln in fh if len(ln.rstrip("\n").split("\t")) >= columns]


def clip(segs, x, y, half):
    return [s for s in segs
            if min(s[0][0], s[1][0]) <= x + half and max(s[0][0], s[1][0]) >= x - half
            and min(s[0][1], s[1][1]) <= y + half and max(s[0][1], s[1][1]) >= y - half]


def chart_soundings(chart):
    sx, sy, ox, oy = chart["scaleX"], chart["scaleY"], chart["ox"], chart["oy"]
    return [(ox + gx / sx, oy + gy / sy, z) for (gx, gy, z) in chart["soundings"]]


def draw_base(ax, chart, iso, level, x, y, half, marks):
    for lv, segs in chart["contours"]:
        near = clip(chartio.seg_lines(segs, chart), x, y, half)
        if near:
            ax.add_collection(LineCollection(near, colors="#94a3b8", linewidths=0.7, label=f"chart {lv:g} m"))
    ladder = sorted(iso)
    if level in ladder:
        k = ladder.index(level)
        for lv in (ladder[j] for j in (k - 1, k + 1) if 0 <= j < len(ladder)):
            ax.add_collection(LineCollection(clip(iso[lv], x, y, half), colors="#64748b", linewidths=0.6,
                                             label=f"product {lv:g} m"))
    ax.add_collection(LineCollection(clip(iso.get(level, []), x, y, half), colors="#dc2626", linewidths=1.5,
                                     label=f"product {level:g} m (audited)"))
    for (sx, sy, z) in marks:
        if abs(sx - x) <= half and abs(sy - y) <= half:
            ax.plot([sx], [sy], ".", ms=2.4, color="#1e293b")
            ax.annotate(f"{z:g}", (sx, sy), fontsize=4.5, color="#1e293b", xytext=(2, 2), textcoords="offset points")


def draw_case(ax, case, kind, chart, iso, half, marks):
    if kind == "ring":
        level, x, y = float(case[3]), float(case[4]), float(case[5])
    else:
        level, x, y = float(case[2]), float(case[3]), float(case[4])
    draw_base(ax, chart, iso, level, x, y, half, marks)
    if kind == "ring":
        vals = [float(v) for v in case[14].split()]
        poly = list(zip(vals[0::2], vals[1::2]))
        if len(poly) > 2:
            ax.fill([p[0] for p in poly], [p[1] for p in poly], color="#fca5a5", alpha=0.45, zorder=1)
            xs = [p[0] for p in poly] + [poly[0][0]]
            ys = [p[1] for p in poly] + [poly[0][1]]
            ax.plot(xs, ys, color="#b91c1c", linewidth=1.1, zorder=5)
    else:
        ax.plot([x], [y], "x", ms=11, mew=2.2, color="#7c3aed", label="unexcused break")
        near = float(case[8])
        if near > 0.0:
            ax.add_patch(plt.Circle((x, y), near, fill=False, ls="--", lw=0.9, color="#7c3aed",
                                    label=f"derived near {near:.0f} m"))
    for axis in (ax,):
        axis.set_xlim(x - half, x + half)
        axis.set_ylim(y - half, y + half)
        axis.set_aspect("equal")
        axis.grid(alpha=0.15)
        axis.tick_params(labelsize=6)
    return level, x, y


def caption(case, kind, level, x, y):
    if kind == "ring":
        return (f"{case[2]} ring  level={level:g} m  perimeter={float(case[8]):.1f} m  area={float(case[9]):.0f} m2\n"
                f"support={case[7]}  soundings_inside={case[10]}  contours_inside={case[11]}  "
                f"min|z-L|={float(case[12]):.2f} m  at ({x:.0f}, {y:.0f})")
    return (f"unexcused break  level={level:g} m  turn={float(case[6]):.1f} deg  d={float(case[7]):.0f} m  "
            f"near={float(case[8]):.0f} m\nat ({x:.0f}, {y:.0f})")


def main():
    gallery_dir = sys.argv[1]
    half = float(sys.argv[2]) if len(sys.argv) > 2 else 500.0
    zoom = float(sys.argv[3]) if len(sys.argv) > 3 else 50.0
    charts, isos, written = {}, {}, []
    for pattern, kind in (("*_breaks.tsv", "break"), ("*_rings.tsv", "ring")):
        for path in sorted(glob.glob(os.path.join(gallery_dir, pattern))):
            for case in read_cases(path):
                chart = charts.setdefault(case[0], chartio.parse_chart(case[0]))
                iso = isos.setdefault(case[1], read_iso(case[1]))
                marks = chart_soundings(chart)
                fig, (ax_wide, ax_zoom) = plt.subplots(1, 2, figsize=(13.4, 6.9))
                level, x, y = draw_case(ax_wide, case, kind, chart, iso, half, marks)
                draw_case(ax_zoom, case, kind, chart, iso, zoom, marks)
                ax_wide.set_title(f"window {2 * half:.0f} x {2 * half:.0f} m", fontsize=8)
                ax_zoom.set_title(f"zoom {2 * zoom:.0f} x {2 * zoom:.0f} m", fontsize=8)
                fig.suptitle(caption(case, kind, level, x, y), fontsize=9)
                fig.legend(*ax_wide.get_legend_handles_labels(), fontsize=5.5, loc="lower right")
                tag = (f"{kind}_{case[2] if kind == 'ring' else 'worst'}_l{level:g}_{x:.0f}_{y:.0f}.png")
                out = os.path.join(gallery_dir, tag)
                fig.savefig(out, dpi=130, bbox_inches="tight")
                plt.close(fig)
                written.append(out)
    for out in written:
        print(out)


if __name__ == "__main__":
    main()
