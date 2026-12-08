#!/usr/bin/env python3
"""Interactive viewer for a leadline CDT (.tin v2) — self-contained HTML you open and
zoom/pan/hover. Plotting only (CLAUDE.md): reads the exported .tin (vertices+depth,
triangles, constrained edges), draws. Constrained contour edges are blue, walls bold black.

Usage: view_triangulation.py <in.tin> <out.html> [title]
"""
import sys


def read_tin(path):
    """Parse .tin v2: 'V' lines carry x y depth; optional 'E' section lists constrained
    edges as 'u v wall'. Returns (verts_world, depths, triangles, cedges)."""
    toks = iter(open(path).read().split())
    nxt = lambda: next(toks)
    assert nxt() == "TIN"
    scale, ox, oy = float(nxt()), float(nxt()), float(nxt())
    assert nxt() == "V"
    nv = int(nxt())
    verts, depths = [], []
    for _ in range(nv):
        x, y, d = int(nxt()), int(nxt()), float(nxt())
        verts.append((ox + x / scale, oy + y / scale))
        depths.append(d)
    assert nxt() == "T"
    nt = int(nxt())
    tris = [(int(nxt()), int(nxt()), int(nxt())) for _ in range(nt)]
    cedges = []
    try:
        assert nxt() == "E"
        ne = int(nxt())
        cedges = [(int(nxt()), int(nxt()), int(nxt())) for _ in range(ne)]
    except StopIteration:
        pass  # legacy .tin without an E section
    return verts, depths, tris, cedges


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


def cedges_xy(verts, cedges, want_wall):
    xs, ys = [], []
    for u, v, wall in cedges:
        if bool(wall) != want_wall:
            continue
        xs += [verts[u][0], verts[v][0], None]
        ys += [verts[u][1], verts[v][1], None]
    return xs, ys


def main():
    import plotly.graph_objects as go

    tin_path, out = sys.argv[1], sys.argv[2]
    title = sys.argv[3] if len(sys.argv) > 3 else "leadline CDT — zoom & pan"

    verts, depths, tris, cedges = read_tin(tin_path)
    ex, ey, ne = edges_xy(verts, tris)
    nwall = sum(w for _u, _v, w in cedges)

    fig = go.Figure()
    fig.add_trace(go.Scattergl(x=ex, y=ey, mode="lines", line=dict(width=0.4, color="#cfd6dc"),
                               name=f"TIN edges ({ne})", hoverinfo="skip"))
    cx, cy = cedges_xy(verts, cedges, want_wall=False)
    if cx:
        fig.add_trace(go.Scattergl(x=cx, y=cy, mode="lines", line=dict(width=1.4, color="#1f77b4"),
                                   name=f"contours (constrained, {len(cedges) - nwall})", hoverinfo="skip"))
    wx, wy = cedges_xy(verts, cedges, want_wall=True)
    if wx:
        fig.add_trace(go.Scattergl(x=wx, y=wy, mode="lines", line=dict(width=3.5, color="black"),
                                   name=f"walls (break-edges, {nwall})", hoverinfo="skip"))

    vx, vy = [p[0] for p in verts], [p[1] for p in verts]
    fig.add_trace(go.Scattergl(
        x=vx, y=vy, mode="markers", name=f"nodes ({len(verts)})",
        marker=dict(size=3, color=depths, colorscale="Viridis", showscale=True, colorbar=dict(title="depth, m")),
        text=[f"{d:.1f} m" for d in depths], hovertemplate="%{text}<extra></extra>"))

    fig.update_layout(title=f"{title} — {len(tris)} triangles, {len(cedges)} constrained edges",
                      template="plotly_white", dragmode="pan",
                      yaxis=dict(scaleanchor="x", scaleratio=1), xaxis_title="x, m", yaxis_title="y, m",
                      legend=dict(orientation="h", yanchor="bottom", y=1.01))
    fig.write_html(out, include_plotlyjs=True, config={"scrollZoom": True, "displaylogo": False})
    print(f"wrote {out}: {len(verts)} nodes, {len(tris)} triangles, {len(cedges)} constrained ({nwall} walls)")


if __name__ == "__main__":
    main()
