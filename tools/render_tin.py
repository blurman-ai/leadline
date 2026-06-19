#!/usr/bin/env python3
"""Static PNG of a leadline TIN (depth-coloured nodes + edges). Plotting only.

For interactive zoom/pan use view_triangulation.py instead.

Usage: render_tin.py <in.tin> <out.png> [chart] [title]
"""
import sys

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402
from matplotlib.collections import LineCollection  # noqa: E402

from chartio import parse_chart  # noqa: E402
from view_triangulation import edges_xy, read_tin  # noqa: E402


def main():
    tin_path, out = sys.argv[1], sys.argv[2]
    chart = parse_chart(sys.argv[3]) if len(sys.argv) > 3 else None
    title = sys.argv[4] if len(sys.argv) > 4 else "leadline TIN"

    verts, tris = read_tin(tin_path)
    ex, ey, _ = edges_xy(verts, tris)
    lines = [[(ex[i], ey[i]), (ex[i + 1], ey[i + 1])] for i in range(0, len(ex), 3)]

    fig, ax = plt.subplots(figsize=(7.5, 7.5))
    ax.add_collection(LineCollection(lines, colors="#9aa4ad", linewidths=0.4))
    depths = [d for _gx, _gy, d in chart["soundings"]] if chart else None
    sc = ax.scatter([p[0] for p in verts], [p[1] for p in verts], c=depths, s=8,
                    cmap="viridis", zorder=5)
    if depths:
        fig.colorbar(sc, ax=ax, label="depth, m", shrink=0.72)
    ax.set_aspect("equal")
    ax.set_title(f"{title} — {len(verts)} nodes, {len(tris)} triangles")
    ax.set_xlabel("x, m")
    ax.set_ylabel("y, m")
    fig.savefig(out, dpi=130, bbox_inches="tight")
    print(f"wrote {out}")


if __name__ == "__main__":
    main()
