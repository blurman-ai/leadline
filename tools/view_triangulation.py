#!/usr/bin/env python3
"""Interactive viewer for a leadline TIN — writes a self-contained HTML you open in a
browser and zoom/pan/hover. Plotting only (CLAUDE.md): reads exported .tin + chart, draws.

Usage: view_triangulation.py <in.tin> <out.html> [chart] [title]
  <in.tin>   from `leadline triangulate`
  [chart]    optional sparse.chart — adds depth-coloured nodes, contours, walls
"""
import sys

import plotly.graph_objects as go

from chartio import parse_chart, seg_lines


def read_tin(path):
    toks = iter(open(path).read().split())
    nxt = lambda: next(toks)
    assert nxt() == "TIN"
    scale, ox, oy = float(nxt()), float(nxt()), float(nxt())
    assert nxt() == "V"
    nv = int(nxt())
    verts = [(ox + int(nxt()) / scale, oy + int(nxt()) / scale) for _ in range(nv)]
    assert nxt() == "T"
    nt = int(nxt())
    tris = [(int(nxt()), int(nxt()), int(nxt())) for _ in range(nt)]
    return verts, tris


def edges_xy(verts, tris):
    edges = set()
    for a, b, c in tris:
        for u, v in ((a, b), (b, c), (c, a)):
            edges.add((min(u, v), max(u, v)))
    xs, ys = [], []
    for u, v in edges:
        xs += [verts[u][0], verts[v][0], None]
        ys += [verts[u][1], verts[v][1], None]
    return xs, ys, len(edges)


def seg_xy(seglines):
    xs, ys = [], []
    for (x1, y1), (x2, y2) in seglines:
        xs += [x1, x2, None]
        ys += [y1, y2, None]
    return xs, ys


def main():
    tin_path, out = sys.argv[1], sys.argv[2]
    chart = parse_chart(sys.argv[3]) if len(sys.argv) > 3 else None
    title = sys.argv[4] if len(sys.argv) > 4 else "leadline TIN — zoom & pan"

    verts, tris = read_tin(tin_path)
    ex, ey, ne = edges_xy(verts, tris)

    fig = go.Figure()
    if chart:
        for _z1, _z2, segs in chart["depare"]:
            cx, cy = seg_xy(seg_lines(segs, chart))
            fig.add_trace(go.Scattergl(x=cx, y=cy, mode="lines", line=dict(width=1.2, color="#d62728"),
                                       name="DEPARE", hoverinfo="skip", visible="legendonly"))
        for _lv, segs in chart["contours"]:
            cx, cy = seg_xy(seg_lines(segs, chart))
            fig.add_trace(go.Scattergl(x=cx, y=cy, mode="lines", line=dict(width=0.8, color="#7aa6c2"),
                                       name="contours", hoverinfo="skip", visible="legendonly"))
        for pts in chart["walls"]:
            s, ox, oy = chart["scale"], chart["ox"], chart["oy"]
            fig.add_trace(go.Scattergl(x=[ox + gx / s for gx, gy in pts], y=[oy + gy / s for gx, gy in pts],
                                       mode="lines", line=dict(width=3, color="black"), name="wall", hoverinfo="skip"))

    fig.add_trace(go.Scattergl(x=ex, y=ey, mode="lines", line=dict(width=0.5, color="#999999"),
                               name=f"TIN edges ({ne})", hoverinfo="skip"))

    depths = [d for _gx, _gy, d in chart["soundings"]] if chart else None
    vx = [p[0] for p in verts]
    vy = [p[1] for p in verts]
    marker = dict(size=4, color=depths, colorscale="Viridis", showscale=bool(depths),
                  colorbar=dict(title="depth, m")) if depths else dict(size=4, color="#222")
    text = [f"{d:.1f} m" for d in depths] if depths else None
    fig.add_trace(go.Scattergl(x=vx, y=vy, mode="markers", marker=marker, text=text,
                               hovertemplate="%{text}<extra></extra>" if text else None,
                               name=f"nodes ({len(verts)})"))

    fig.update_layout(title=f"{title} — {len(tris)} triangles", template="plotly_white",
                      dragmode="pan",  # drag = панорама; колесо = зум (см. config ниже)
                      yaxis=dict(scaleanchor="x", scaleratio=1), xaxis_title="x, m", yaxis_title="y, m",
                      legend=dict(orientation="h", yanchor="bottom", y=1.01))
    fig.write_html(out, include_plotlyjs=True, config={"scrollZoom": True, "displaylogo": False})
    print(f"wrote {out}: {len(verts)} nodes, {len(tris)} triangles, {ne} edges")


if __name__ == "__main__":
    main()
