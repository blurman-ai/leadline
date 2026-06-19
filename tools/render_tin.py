#!/usr/bin/env python3
"""Static PNG of a leadline CDT (.tin v2): gray mesh + blue constrained contour edges +
bold black walls + depth-coloured nodes. Plotting only. Used for the Stage-2 gate image.

For interactive zoom/pan use view_triangulation.py instead.

Usage: render_tin.py <in.tin> <out.png> [title]
"""
import sys

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402
from matplotlib.collections import LineCollection  # noqa: E402

from view_triangulation import cedges_xy, edges_xy, read_tin  # noqa: E402


def segments(xs, ys):
    return [[(xs[i], ys[i]), (xs[i + 1], ys[i + 1])] for i in range(0, len(xs), 3)]


def main():
    tin_path, out = sys.argv[1], sys.argv[2]
    title = sys.argv[3] if len(sys.argv) > 3 else "leadline CDT"

    verts, depths, tris, cedges = read_tin(tin_path)
    ex, ey, _ = edges_xy(verts, tris)
    cx, cy = cedges_xy(verts, cedges, want_wall=False)
    wx, wy = cedges_xy(verts, cedges, want_wall=True)
    nwall = sum(w for _u, _v, w in cedges)

    fig, ax = plt.subplots(figsize=(8.5, 8.5))
    ax.add_collection(LineCollection(segments(ex, ey), colors="#cfd6dc", linewidths=0.3, zorder=1))
    ax.add_collection(LineCollection(segments(cx, cy), colors="#1f77b4", linewidths=1.0, zorder=3))
    ax.add_collection(LineCollection(segments(wx, wy), colors="black", linewidths=3.0, zorder=4))
    sc = ax.scatter([p[0] for p in verts], [p[1] for p in verts], c=depths, s=7, cmap="viridis", zorder=5)
    fig.colorbar(sc, ax=ax, label="depth, m", shrink=0.72)
    ax.set_aspect("equal")
    ax.set_title(f"{title} — {len(verts)} nodes, {len(tris)} triangles, "
                 f"{len(cedges) - nwall} contour + {nwall} wall edges")
    ax.set_xlabel("x, m")
    ax.set_ylabel("y, m")
    ax.autoscale_view()
    fig.savefig(out, dpi=140, bbox_inches="tight")
    print(f"wrote {out}")


if __name__ == "__main__":
    main()
