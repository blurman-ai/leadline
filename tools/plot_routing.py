#!/usr/bin/env python3
"""#242: three-mode routing headline figure (plotting only).

Reads the deterministic exports of `leadline route` (route_summary.json and faces_<mode>.csv) and
draws the BRIEF Stage-5 three-mode comparison: raw chart bound, naive P1 triangulation, and the
advisory product surface with confidence hatching and channel axes. Geometry, depths and routes
are taken verbatim from the exports; this script never recomputes the TIN or a path.
"""

import argparse
import csv
import json
import math

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402
from matplotlib.collections import PolyCollection  # noqa: E402

MODE_TITLES = {
    "raw": "1: Raw Chart (DEPARE bound)",
    "naive": "2: Naive Triangulation (P1)",
    "advisory": "3: Leadline Advisory Surface + Confidence",
}
BANNER = "ADVISORY RECONSTRUCTION FOR APPRAISAL & SIMULATION \u2014 NOT AUTHORITATIVE NAVIGATION DEPTH"
STATUS_NOGO, STATUS_CAUTION, STATUS_GO = 0, 1, 2


def read_chart(path):
    """Source geometry of a sparse chart, for the common overlay. Text format only."""
    scene = {"scale": (1.0, 1.0), "origin": (0.0, 0.0), "contours": [], "soundings": [],
             "depare": [], "walls": [], "land": []}
    with open(path, encoding="utf-8") as handle:
        lines = [ln.split() for ln in handle if ln.strip() and not ln.startswith("#")]
    it = iter(lines)
    for parts in it:
        kw = parts[0]
        if kw == "META":
            vals = [float(v) for v in parts[1:]]
            if len(vals) >= 4:
                scene["scale"], scene["origin"] = (vals[0], vals[1]), (vals[2], vals[3])
            else:
                scene["scale"], scene["origin"] = (vals[0], vals[0]), (vals[1], vals[2])
        elif kw == "CONTOUR":
            scene["contours"] += [tuple(map(int, next(it))) for _ in range(int(parts[2]))]
        elif kw == "SOUNDING":
            scene["soundings"] += [tuple(map(float, next(it))) for _ in range(int(parts[1]))]
        elif kw in ("DEPARE", "DRGARE"):
            scene["depare"] += [tuple(map(int, next(it))) for _ in range(int(parts[3]))]
        elif kw == "WALL":
            n = int(parts[3]) if parts[1] in ("COASTLINE", "QUAY") else int(parts[1])
            scene["walls"].append([tuple(map(int, next(it))) for _ in range(n)])
        elif kw == "LAND":
            scene["land"] += [tuple(map(int, next(it))) for _ in range(int(parts[1]))]
    return scene


def to_world(scene, x, y):
    sx, sy = scene["scale"]
    ox, oy = scene["origin"]
    return x / sx + ox, y / sy + oy


def read_faces(path):
    faces = []
    with open(path, newline="", encoding="utf-8") as handle:
        for row in csv.DictReader(handle):
            faces.append((float(row["x0"]), float(row["y0"]), float(row["x1"]), float(row["y1"]),
                          float(row["x2"]), float(row["y2"]), float(row["confidence"]),
                          int(row["status"])))
    return faces


def face_groups(faces, low_conf, mark_low_conf):
    groups = {}
    for x0, y0, x1, y1, x2, y2, conf, status in faces:
        low = mark_low_conf and conf < low_conf
        key = (status, low)
        groups.setdefault(key, []).append([(x0, y0), (x1, y1), (x2, y2)])
    return groups


FACE_STYLE = {
    (STATUS_NOGO, False): dict(facecolor="#e8998d", edgecolor="none", alpha=0.85),
    (STATUS_NOGO, True): dict(facecolor="#e8998d", edgecolor="none", alpha=0.85, hatch="xxx"),
    (STATUS_CAUTION, False): dict(facecolor="#f2c14e", edgecolor="#b98a1a", linewidth=0.1, alpha=0.6, hatch="///"),
    (STATUS_CAUTION, True): dict(facecolor="#f2c14e", edgecolor="#b98a1a", linewidth=0.1, alpha=0.6, hatch="///"),
    (STATUS_GO, False): dict(facecolor="#3a9d8f", edgecolor="none", alpha=0.85),
    (STATUS_GO, True): dict(facecolor="#d98e04", edgecolor="none", alpha=0.55, hatch="xxx"),
}


def draw_faces(ax, faces, low_conf, mark_low_conf):
    for key, polys in face_groups(faces, low_conf, mark_low_conf).items():
        ax.add_collection(PolyCollection(polys, zorder=1, **FACE_STYLE[key]))


def draw_source(ax, scene):
    for axx, ayy, bxx, byy in scene["contours"]:
        (x0, y0), (x1, y1) = to_world(scene, axx, ayy), to_world(scene, bxx, byy)
        ax.plot([x0, x1], [y0, y1], color="#555555", linewidth=0.6, zorder=3)
    for axx, ayy, bxx, byy in scene["depare"]:
        (x0, y0), (x1, y1) = to_world(scene, axx, ayy), to_world(scene, bxx, byy)
        ax.plot([x0, x1], [y0, y1], color="#8a6d3b", linewidth=0.7, linestyle=":", zorder=3)
    for wall in scene["walls"]:
        pts = [to_world(scene, x, y) for x, y in wall]
        ax.plot([p[0] for p in pts], [p[1] for p in pts], color="#222222", linewidth=1.2, zorder=4)
    for axx, ayy, bxx, byy in scene["land"]:
        (x0, y0), (x1, y1) = to_world(scene, axx, ayy), to_world(scene, bxx, byy)
        ax.plot([x0, x1], [y0, y1], color="#333333", linewidth=0.8, linestyle="--", zorder=3)
    if scene["soundings"]:
        pts = [to_world(scene, x, y) for x, y, _ in scene["soundings"]]
        ax.plot([p[0] for p in pts], [p[1] for p in pts], ".", color="#111111", markersize=1.5, zorder=4)


def draw_route(ax, mode):
    waypoints = mode["waypoints"]
    if not waypoints:
        return
    xs = [w[0] for w in waypoints]
    ys = [w[1] for w in waypoints]
    ax.plot(xs, ys, "-o", color="#111111", linewidth=2.0, markersize=2.5, zorder=6)
    ax.plot(xs[0], ys[0], "o", color="#1f7a1f", markersize=7, zorder=7)
    ax.plot(xs[-1], ys[-1], "s", color="#7a1f1f", markersize=6, zorder=7)


def draw_axes(ax, axes):
    for axis in axes:
        pts = axis["points"]
        if not pts:
            continue
        ax.plot([p[0] for p in pts], [p[1] for p in pts], "--", color="#4b3f72", linewidth=1.1, zorder=5)


def nice_scale_bar(extent):
    target = extent / 4.0
    if target <= 0:
        return 1.0
    power = 10 ** math.floor(math.log10(target))
    for mult in (1, 2, 5, 10):
        if power * mult >= target:
            return power * mult
    return power * 10


def draw_scale_bar(ax, xmin, ymin, extent):
    length = nice_scale_bar(extent)
    x0 = xmin + 0.04 * extent
    y0 = ymin + 0.04 * extent
    ax.plot([x0, x0 + length], [y0, y0], "-", color="#111111", linewidth=4, solid_capstyle="butt", zorder=8)
    ax.text(x0 + length / 2, y0 + 0.015 * extent, f"{length:g} m", ha="center", va="bottom", fontsize=8, zorder=8)


def depare_band(scene):
    """Shallow/deep bounds of the chart DEPARE polygons, for the no-route badge."""
    depths = []
    with open(scene, encoding="utf-8") as handle:
        for line in handle:
            parts = line.split()
            if parts and parts[0] in ("DEPARE", "DRGARE"):
                depths.append((float(parts[1]), float(parts[2])))
    if not depths:
        return None
    return min(d[0] for d in depths), max(d[1] for d in depths)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--route-dir", required=True, help="output directory of `leadline route`")
    parser.add_argument("--chart", help="source sparse chart for the geometry overlay")
    parser.add_argument("--out", required=True, help="output PNG")
    parser.add_argument("--title", default="Stage 5 \u2014 three-mode routing appraisal")
    args = parser.parse_args()

    with open(f"{args.route_dir}/route_summary.json", encoding="utf-8") as handle:
        summary = json.load(handle)
    faces = {mode: read_faces(f"{args.route_dir}/faces_{mode}.csv") for mode in MODE_TITLES}
    scene = read_chart(args.chart) if args.chart else None
    low_conf = summary["params"]["low_confidence_cutoff"]

    xmin, ymin, xmax, ymax = summary["chart_bbox"]
    pad = 0.02 * max(xmax - xmin, ymax - ymin, 1.0)
    extent = max(xmax - xmin, ymax - ymin, 1.0)

    fig, panels = plt.subplots(1, 3, figsize=(18, 6.4), sharex=True, sharey=True)
    for ax, mode_name in zip(panels, MODE_TITLES):
        mode = summary["modes"][mode_name]
        draw_faces(ax, faces[mode_name], low_conf, mode_name == "advisory")
        if scene:
            draw_source(ax, scene)
        draw_route(ax, mode)
        if mode_name == "advisory":
            draw_axes(ax, summary["channel_axes"])
        if not mode["found"]:
            band = depare_band(args.chart) if args.chart else None
            text = "NO ROUTE"
            if band:
                text += f" (DEPARE {band[0]:g}\u2013{band[1]:g} m conservative block)"
            ax.text(0.03, 0.97, text, transform=ax.transAxes, va="top", fontsize=8.5, fontweight="bold",
                    color="#7a1f1f", bbox=dict(boxstyle="round,pad=0.3", facecolor="#fdecea",
                                             edgecolor="#7a1f1f"))
        ax.set_title(MODE_TITLES[mode_name], fontsize=11)
        ax.set_xlim(xmin - pad, xmax + pad)
        ax.set_ylim(ymin - pad, ymax + pad)
        ax.set_aspect("equal", adjustable="box")
        ax.grid(True, linewidth=0.3, alpha=0.4)
        draw_scale_bar(ax, xmin, ymin, extent)

    panels[0].set_ylabel("northing (m)")
    for ax in panels:
        ax.set_xlabel("easting (m)")
    fig.text(0.5, 0.995, BANNER, ha="center", va="top", fontsize=11.5, fontweight="bold", color="#8b1a1a")
    fig.suptitle(args.title, y=0.955, fontsize=13)
    fig.tight_layout(rect=(0, 0, 1, 0.93))
    fig.savefig(args.out, dpi=140)
    print(f"plot_routing: wrote {args.out}")


if __name__ == "__main__":
    main()
