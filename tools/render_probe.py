#!/usr/bin/env python3
"""Topdown gate for the agent section probe (#103). Plotting only — reads the raw CSV layers the C++
probe (tools/inspect_at) dumps and draws them; computes no geometry.

Layers, top-down (world meters):
  - geo height-field (10x10 z_geomorph) as the background;
  - horizontal sections (naive solid, geo dashed; source-coincident levels thicker);
  - per-node normal quiver (geo downhill = depth-increase direction);
  - TIN edges coloured by geomorph dihedral (free); walls black, sliver edges light grey dotted;
  - side panel: the pipeline's CLAIMED label + region/component numbers (a claim to verify, not a verdict).

Usage: render_probe.py <probe_dir> [out.png]
  <probe_dir> holds grid.csv / normals.csv / edges.csv / sections.csv / meta.txt (from inspect_at).
"""
import csv
import os
import sys

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402
import numpy as np  # noqa: E402
from matplotlib.collections import LineCollection  # noqa: E402


def fnum(s):
    try:
        return float(s)
    except (ValueError, TypeError):
        return float("nan")


def read_rows(path):
    if not os.path.exists(path):
        return []
    with open(path, newline="") as f:
        return list(csv.DictReader(f))


def read_meta(path):
    meta = {}
    if os.path.exists(path):
        with open(path) as f:
            for line in f:
                if "," in line:
                    k, v = line.strip().split(",", 1)
                    meta[k] = v
    return meta


def geo_field(rows):
    xs = sorted({fnum(r["x"]) for r in rows})
    ys = sorted({fnum(r["y"]) for r in rows})
    xi = {x: i for i, x in enumerate(xs)}
    yi = {y: j for j, y in enumerate(ys)}
    z = np.full((len(ys), len(xs)), np.nan)
    for r in rows:
        if int(r["valid"]):
            z[yi[fnum(r["y"])], xi[fnum(r["x"])]] = fnum(r["z_geomorph"])
    return np.array(xs), np.array(ys), np.ma.masked_invalid(z)


def draw_sections(ax, rows):
    for r in rows:
        seg = [(fnum(r["ax"]), fnum(r["ay"])), (fnum(r["bx"]), fnum(r["by"]))]
        (x0, y0), (x1, y1) = seg
        naive = r["surface"] == "naive"
        lw = 2.2 if r["coincides_source"] == "1" else 1.1
        ax.plot([x0, x1], [y0, y1], color="#1f77b4" if naive else "#ff7f0e",
                ls="-" if naive else "--", lw=lw, alpha=0.85, zorder=3)


def draw_edges(ax, rows):
    free_segs, free_val, wall_segs, sliver_segs = [], [], [], []
    for r in rows:
        seg = [(fnum(r["ax"]), fnum(r["ay"])), (fnum(r["bx"]), fnum(r["by"]))]
        if r["kind"] == "wall":
            wall_segs.append(seg)
        elif r.get("note") == "sliver" or r["dihedral_geo_deg"] in ("", "nan"):
            sliver_segs.append(seg)
        elif r["kind"] == "free":
            free_segs.append(seg)
            free_val.append(fnum(r["dihedral_geo_deg"]))
    if sliver_segs:
        ax.add_collection(LineCollection(sliver_segs, colors="0.7", linestyles=":", lw=0.8, zorder=2))
    if free_segs:
        lc = LineCollection(free_segs, cmap="inferno", lw=1.6, zorder=4)
        lc.set_array(np.array(free_val))
        lc.set_clim(0, max(20.0, max(free_val)))
        ax.add_collection(lc)
        plt.colorbar(lc, ax=ax, fraction=0.046, pad=0.04, label="free-edge dihedral geo (°)")
    if wall_segs:
        ax.add_collection(LineCollection(wall_segs, colors="k", lw=3.0, zorder=5))


def draw_quiver(ax, rows):
    x, y, u, v = [], [], [], []
    for r in rows:
        gx, gy = fnum(r["gx_geo"]), fnum(r["gy_geo"])
        if not (np.isnan(gx) or np.isnan(gy)):
            x.append(fnum(r["x"]))
            y.append(fnum(r["y"]))
            u.append(gx)
            v.append(gy)
    if x:
        ax.quiver(x, y, u, v, color="white", alpha=0.7, zorder=6, width=0.004)


def panel_text(meta):
    keys = ["center_x", "center_y", "mode", "s_m", "d_m", "side_m", "claimed_label", "comp_faces", "comp_label",
            "touches_frame", "touches_wall", "one_face_wide", "elong", "zmin", "zmax", "max_abs_diff",
            "worst_free_geo", "worst_free_naive", "worst_free_dist_m", "n_free", "n_contour", "n_wall", "n_sliver",
            "sliver_faces", "sliver_faces_total", "sliver_dominated"]
    return "\n".join(f"{k:>17}: {meta.get(k, '?')}" for k in keys)


def draw_faces(ax, rows, color="0.45"):
    """Triangle wireframe from a faces.csv (ax,ay,bx,by,cx,cy,label,supported) row set."""
    tris = [[(fnum(r["ax"]), fnum(r["ay"])), (fnum(r["bx"]), fnum(r["by"])), (fnum(r["cx"]), fnum(r["cy"])),
             (fnum(r["ax"]), fnum(r["ay"]))] for r in rows]
    if tris:
        ax.add_collection(LineCollection(tris, colors=color, lw=0.4, alpha=0.8, zorder=1))


def draw_steiner(ax, rows, color="#ff2d2d"):
    xs = [fnum(r["x"]) for r in rows]
    ys = [fnum(r["y"]) for r in rows]
    if xs:
        ax.scatter(xs, ys, s=10, c=color, zorder=5, label=f"Steiner ({len(xs)})")


def faces_bbox(rows):
    xs = [fnum(r[c]) for r in rows for c in ("ax", "bx", "cx")]
    ys = [fnum(r[c]) for r in rows for c in ("ay", "by", "cy")]
    return (min(xs), max(xs), min(ys), max(ys)) if xs else None


def audit_summary_text(meta):
    keys = ["inserted", "rejected", "bracket_violations", "iterations", "flat_before", "flat_after",
            "moved_source_vertices", "created_vertices", "max_z_delta", "outside_locality", "sections_identical"]
    return "\n".join(f"{k:>22}: {meta.get(k, '?')}" for k in keys)


def render_upscale_audit(audit_dir, out):
    """#103 observability contract gate: before/after face wireframes (Steiner points highlighted red
    on 'after') + the printed counters, side by side. Reads before/faces.csv, after/faces.csv,
    steiner.csv, summary.txt -- all written by `leadline upscale-audit`."""
    before = read_rows(os.path.join(audit_dir, "before", "faces.csv"))
    after = read_rows(os.path.join(audit_dir, "after", "faces.csv"))
    steiner = read_rows(os.path.join(audit_dir, "steiner.csv"))
    meta = read_meta(os.path.join(audit_dir, "summary.txt"))

    fig, (axb, axa, axt) = plt.subplots(1, 3, figsize=(16, 7), gridspec_kw={"width_ratios": [3, 3, 1.3]})
    draw_faces(axb, before)
    draw_faces(axa, after)
    draw_steiner(axa, steiner)
    # add_collection() alone does not update axis limits (no scatter/pcolormesh to autoscale from) --
    # set both panels to the SAME bbox (after is a superset) so before/after are directly comparable.
    bbox = faces_bbox(after) or faces_bbox(before)
    for ax, title, n in ((axb, "before", len(before)), (axa, "after (+ Steiner, red)", len(after))):
        ax.set_aspect("equal")
        ax.set_xlabel("x (m)")
        ax.set_ylabel("y (m, north up)")
        ax.set_title(f"{title}: {n} faces")
        if bbox:
            ax.set_xlim(bbox[0], bbox[1])
            ax.set_ylim(bbox[2], bbox[3])
    if steiner:
        axa.legend(loc="upper right", fontsize=8)
    axt.axis("off")
    axt.text(0.0, 1.0, "upscale-audit counters\n(#103 observability contract)\n\n" + audit_summary_text(meta),
             va="top", ha="left", family="monospace", fontsize=9)
    fig.tight_layout()
    fig.savefig(out, dpi=120)
    print(f"wrote {out}")


def main():
    if len(sys.argv) < 2:
        sys.exit("usage: render_probe.py <probe_dir> [out.png]\n"
                  "       render_probe.py --upscale-audit <audit_dir> [out.png]")
    if sys.argv[1] == "--upscale-audit":
        if len(sys.argv) < 3:
            sys.exit("usage: render_probe.py --upscale-audit <audit_dir> [out.png]")
        d = sys.argv[2]
        out = sys.argv[3] if len(sys.argv) > 3 else os.path.join(d, "gate.png")
        render_upscale_audit(d, out)
        return
    d = sys.argv[1]
    out = sys.argv[2] if len(sys.argv) > 2 else os.path.join(d, "gate.png")
    meta = read_meta(os.path.join(d, "meta.txt"))

    fig, (axm, axt) = plt.subplots(1, 2, figsize=(13, 7), gridspec_kw={"width_ratios": [3, 1]})
    grid = read_rows(os.path.join(d, "grid.csv"))
    if grid:
        xs, ys, z = geo_field(grid)
        pcm = axm.pcolormesh(xs, ys, z, cmap="viridis_r", shading="nearest", alpha=0.9, zorder=1)
        plt.colorbar(pcm, ax=axm, fraction=0.046, pad=0.13, label="z_geomorph (depth, m)")
    draw_sections(axm, read_rows(os.path.join(d, "sections.csv")))
    draw_edges(axm, read_rows(os.path.join(d, "edges.csv")))
    draw_quiver(axm, read_rows(os.path.join(d, "normals.csv")))
    cx, cy = fnum(meta.get("center_x", "nan")), fnum(meta.get("center_y", "nan"))
    axm.plot(cx, cy, "r+", ms=14, mew=2, zorder=7)
    # Clip the view to the patch: sliver/large edges of covered faces can stretch far outside it.
    half = 0.5 * fnum(meta.get("side_m", "nan"))
    if np.isfinite(half) and half > 0:
        m = 1.15 * half
        axm.set_xlim(cx - m, cx + m)
        axm.set_ylim(cy - m, cy + m)
    axm.set_aspect("equal")
    axm.set_xlabel("x (m)")
    axm.set_ylabel("y (m, north up)")
    axm.set_title(f"probe ({cx:.0f},{cy:.0f})  CLAIMED={meta.get('claimed_label','?')}  "
                  f"[verify against the raw layers]")
    axt.axis("off")
    axt.text(0.0, 1.0, panel_text(meta), va="top", ha="left", family="monospace", fontsize=9)
    fig.tight_layout()
    fig.savefig(out, dpi=120)
    print(f"wrote {out}")


if __name__ == "__main__":
    main()
