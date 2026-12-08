#!/usr/bin/env python3
"""Synthetic-isobath section gate: plan view + cross-sections on a real/synthetic chart.

Two-panel figure per chart:
  * LEFT  — zoomed plan view: land/coastline/walls (tan fill, brown edge), original chart
            isobaths (bold dark blue, labelled), synthetic densified isobaths (crimson),
            and the A–A' / B–B' transects (bright green dashed).
  * RIGHT — one or two cross-sections along those transects. The "original P1" profile is the
            piecewise-linear chord through the crossings with the ORIGINAL charted isobaths; the
            "densified" profile adds the crossings with the SYNTHETIC isobaths between them, so
            the extra relief captured by densification is visible. Markers sit where the section
            crosses each isobath.

Plotting only (CLAUDE.md): contours/land come from the .chart parser, synthetic isobaths from the
C++ `leadline densify` .iso export. The section profile is a graphic reconstruction from those
exported isobath crossings — it is not a TIN depth sample and is not a navigational depth.

Usage:
  render_synthetic_sections.py --chart C.chart --iso D.iso --out O.png \
      --window X0 X1 Y0 Y1 --section X0,Y0,X1,Y1 [--section X0,Y0,X1,Y1 ...] \
      [--labels A B] [--title TITLE] [--step S]
"""
import argparse
import math
import sys
from collections import defaultdict

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402
from matplotlib.collections import LineCollection, PolyCollection  # noqa: E402
from matplotlib.lines import Line2D  # noqa: E402
from matplotlib.patches import Patch  # noqa: E402

# chartio lives next to this script (tools/), so plain import works when run as tools/<this>.
from chartio import parse_chart, seg_lines  # noqa: E402

# Fixed palette (task spec). Original isobaths are the bold skeleton; synthetic ones pop against
# land and water without colliding with the dark-blue originals.
C_LAND_FILL = "#E4D3B8"   # tan land fill
C_LAND_EDGE = "#8B4513"   # brown coastline / wall
C_ORIG = "#0B3D91"        # bold dark blue — original charted isobaths
C_SYN = "#E63946"         # crimson — synthetic densified isobaths
C_TRANSECT = "#00B050"    # bright green — section transects
C_WATER = "#EAF1F7"


def read_iso(path):
    """Read the C++ `leadline densify` .iso export: ISO scale ox oy, then L level n segs."""
    with open(path) as fh:
        toks = iter(fh.read().split())
    nxt = lambda: next(toks)
    assert nxt() == "ISO"
    scale, ox, oy = float(nxt()), float(nxt()), float(nxt())
    levels = []
    try:
        while True:
            tok = nxt()
            if tok == "META":
                for _ in range(3):
                    nxt()
                continue
            assert tok == "L"
            level, n = float(nxt()), int(nxt())
            segs = []
            for _ in range(n):
                ax, ay, bx, by = (float(nxt()) for _ in range(4))
                segs.append([(ox + ax / scale, oy + ay / scale), (ox + bx / scale, oy + by / scale)])
            levels.append((level, segs))
    except StopIteration:
        return levels
    return levels


def land_boundary_world(chart):
    """Flat list of LAND (LNDARE) boundary segments in world metres (for section crossings)."""
    return [seg for poly in chart["land"] for seg in seg_lines(poly, chart)]


def chart_segments_world(chart):
    """Original charted isobaths as {level: [((x0,y0),(x1,y1)), ...]} in world metres."""
    out = {}
    for level, segs in chart["contours"]:
        out.setdefault(level, []).extend(seg_lines(segs, chart))
    return out


def chain_rings(poly, chart):
    """Chain a block's unordered LAND segments into closed rings (point tuples, world metres).

    A .chart LAND block may hold one exterior ring plus interior holes, and the stored segment
    order is not guaranteed to walk the ring. Concatenating them blindly makes a self-intersecting
    polygon that fills water; walking shared endpoints gives the real rings (even-odd semantics).
    """
    pts = seg_lines(poly, chart)
    adj = defaultdict(list)
    for i, (a, b) in enumerate(pts):
        adj[a].append((b, i))
        adj[b].append((a, i))
    used = set()
    rings = []
    for i, (a, b) in enumerate(pts):
        if i in used:
            continue
        used.add(i)
        ring = [a, b]
        cur = b
        while ring[0] != cur:
            step = next(((q, j) for q, j in adj[cur] if j not in used), None)
            if step is None:
                break
            q, j = step
            used.add(j)
            ring.append(q)
            cur = q
        if len(ring) >= 4 and ring[0] == ring[-1]:
            rings.append(ring[:-1])
    return rings


def land_polygons_world(chart):
    """LAND (LNDARE) rings in world metres, one closed ring per entry (holes stay separate)."""
    polys = []
    for poly in chart["land"]:
        for ring in chain_rings(poly, chart):
            polys.append(([p[0] for p in ring], [p[1] for p in ring]))
    return polys


def wall_lines_world(chart):
    sx, sy, ox, oy = chart["scaleX"], chart["scaleY"], chart["ox"], chart["oy"]
    lines = []
    for wall in chart["walls"]:
        if len(wall) >= 2:
            lines.append([(ox + x / sx, oy + y / sy) for x, y in wall])
    return lines


def seg_mid(seg):
    return (0.5 * (seg[0][0] + seg[1][0]), 0.5 * (seg[0][1] + seg[1][1]))


def inside(pt, win, margin=0.0):
    x0, x1, y0, y1 = win
    return x0 + margin <= pt[0] <= x1 - margin and y0 + margin <= pt[1] <= y1 - margin


def place_labels(ax, level_segs, win, color, fontsize, min_gap_frac, max_labels=40):
    """One readable label per isobath level inside the window, rotated along its segment."""
    x0, x1, y0, y1 = win
    cx, cy = 0.5 * (x0 + x1), 0.5 * (y0 + y1)
    min_gap = min_gap_frac * max(x1 - x0, y1 - y0)
    placed = []
    used = 0
    for level in sorted(level_segs):
        if used >= max_labels:
            break
        cands = []
        for seg in level_segs[level]:
            mx, my = seg_mid(seg)
            if inside((mx, my), win, margin=0.02 * (x1 - x0)):
                cands.append((math.hypot(mx - cx, my - cy), seg, (mx, my)))
        cands.sort(key=lambda c: c[0])
        for _d, seg, (mx, my) in cands:
            if all(math.hypot(mx - px, my - py) >= min_gap for px, py in placed):
                ang = math.degrees(math.atan2(seg[1][1] - seg[0][1], seg[1][0] - seg[0][0]))
                if ang > 90.0:
                    ang -= 180.0
                elif ang < -90.0:
                    ang += 180.0
                ax.text(mx, my, f"{level:g}", color=color, fontsize=fontsize, fontweight="bold",
                        rotation=ang, rotation_mode="anchor", ha="center", va="center", zorder=10,
                        bbox=dict(boxstyle="round,pad=0.12", fc="white", ec="none", alpha=0.75))
                placed.append((mx, my))
                used += 1
                break


def line_crossings(p0, p1, segs):
    """Parameters t in [0,1] where segment p0->p1 crosses the polyline list `segs`."""
    rx, ry = p1[0] - p0[0], p1[1] - p0[1]
    out = []
    for a, b in segs:
        sx, sy = b[0] - a[0], b[1] - a[1]
        den = rx * sy - ry * sx
        if abs(den) < 1e-12:
            continue
        qx, qy = a[0] - p0[0], a[1] - p0[1]
        t = (qx * sy - qy * sx) / den
        u = (qx * ry - qy * rx) / den
        if -1e-9 <= t <= 1.0 + 1e-9 and -1e-9 <= u <= 1.0 + 1e-9:
            out.append(min(1.0, max(0.0, t)))
    return out


def dedup_crossings(pairs):
    pairs = sorted(pairs)
    out = []
    for t, lv in pairs:
        if out and abs(t - out[-1][0]) < 3e-4 and abs(lv - out[-1][1]) < 1e-6:
            continue
        out.append((t, lv))
    return out


def completed_profile(pts, length):
    """Linear chord through crossings; ends extended flat to fill the section axis."""
    if not pts:
        return [], []
    t = [0.0] + [p[0] for p in pts] + [1.0]
    z = [pts[0][1]] + [p[1] for p in pts] + [pts[-1][1]]
    return [v * length for v in t], z


def nice_scale_len(width):
    for cand in (10, 20, 50, 100, 200, 500, 1000, 2000, 5000, 10000):
        if cand >= width / 5.0:
            return cand
    return 10000


def _ring_contains_any(xs, ys, pts):
    """True if any (x,y) point lies inside the closed ring (ray casting)."""
    n = len(xs)
    for px, py in pts:
        inside = False
        j = n - 1
        for i in range(n):
            xi, yi, xj, yj = xs[i], ys[i], xs[j], ys[j]
            if (yi > py) != (yj > py):
                xcross = xi + (py - yi) * (xj - xi) / (yj - yi)
                if px < xcross:
                    inside = not inside
            j = i
        if inside:
            return True
    return False


def draw_plan(ax, chart, orig, iso, win, sections, title):
    x0, x1, y0, y1 = win
    ax.set_facecolor(C_WATER)

    # Some LAND rings are compound (chart neatline + coastline) so a naive fill covers water.
    # Fill only rings that do not enclose isobath geometry; always draw the brown boundary.
    water_pts = []
    for segs in orig.values():
        step = max(1, len(segs) // 80)
        for seg in segs[::step]:
            m = seg_mid(seg)
            if inside(m, win):
                water_pts.append(m)
    for _lv, segs in iso:
        step = max(1, len(segs) // 80)
        for seg in segs[::step]:
            m = seg_mid(seg)
            if inside(m, win):
                water_pts.append(m)
    water_pts = water_pts[:240]
    polys = land_polygons_world(chart)
    fill_rings, edge_rings = [], []
    for xs, ys in polys:
        if max(xs) < x0 or min(xs) > x1 or max(ys) < y0 or min(ys) > y1:
            continue  # outside the window, nothing to draw
        ring = list(zip(xs, ys))
        edge_rings.append(ring)
        if not _ring_contains_any(xs, ys, water_pts):
            fill_rings.append(ring)
    if fill_rings:
        ax.add_collection(PolyCollection(fill_rings, facecolors=C_LAND_FILL, edgecolors="none",
                                         linewidths=0, zorder=3))
    if edge_rings:
        ax.add_collection(LineCollection(edge_rings, colors=C_LAND_EDGE, linewidths=1.4, zorder=3.5))
    walls = wall_lines_world(chart)
    if walls:
        ax.add_collection(LineCollection(walls, colors=C_LAND_EDGE, linewidths=1.8, zorder=4))

    # Original charted isobaths — bold skeleton. Clip to the window (with outer pad) for speed.
    orig_win = {}
    for level, segs in orig.items():
        keep = [s for s in segs if inside(seg_mid(s), win, margin=-0.25 * (x1 - x0))]
        if keep:
            orig_win[level] = keep
    if orig_win:
        ax.add_collection(LineCollection([s for segs in orig_win.values() for s in segs],
                                         colors=C_ORIG, linewidths=2.2, zorder=6))
        place_labels(ax, orig_win, win, C_ORIG, 9.5, 0.10)

    # Synthetic densified isobaths — crimson, clearly distinct from the originals.
    syn_win = {}
    for level, segs in iso:
        if not segs:
            continue
        keep = [s for s in segs if inside(seg_mid(s), win, margin=-0.25 * (x1 - x0))]
        if keep:
            syn_win[level] = keep
    if syn_win:
        ax.add_collection(LineCollection([s for segs in syn_win.values() for s in segs],
                                         colors=C_SYN, linewidths=1.3, alpha=0.95, zorder=7))
        place_labels(ax, syn_win, win, C_SYN, 7.0, 0.14)

    # Section transects: green dashed over a thin black underlay for contrast on any fill.
    off = 0.045 * max(x1 - x0, y1 - y0)
    margin = 0.03 * max(x1 - x0, y1 - y0)

    def label_point(pt, nx, ny, prefer):
        for sgn in (prefer, -prefer):
            q = (pt[0] + sgn * nx * off, pt[1] + sgn * ny * off)
            if inside(q, win, margin=margin):
                return q
        return (min(max(pt[0], x0 + margin), x1 - margin),
                min(max(pt[1], y0 + margin), y1 - margin))

    for (p0, p1, name) in sections:
        ax.plot([p0[0], p1[0]], [p0[1], p1[1]], color="#111111", lw=4.2, solid_capstyle="round",
                zorder=8, alpha=0.55)
        ax.plot([p0[0], p1[0]], [p0[1], p1[1]], color=C_TRANSECT, lw=2.4, ls=(0, (7, 4)),
                solid_capstyle="round", zorder=9)
        ux, uy = p1[0] - p0[0], p1[1] - p0[1]
        length = math.hypot(ux, uy) or 1.0
        nx, ny = -uy / length, ux / length  # perpendicular to the transect
        l0 = label_point(p0, nx, ny, 1)
        l1 = label_point(p1, nx, ny, -1)
        ax.text(l0[0], l0[1], name, color=C_TRANSECT, fontsize=15, fontweight="bold",
                ha="center", va="center", zorder=11)
        ax.text(l1[0], l1[1], name + "′", color=C_TRANSECT, fontsize=15, fontweight="bold",
                ha="center", va="center", zorder=11)

    # Scale bar (lower-right, away from the A/A' labels that sit near transect ends).
    bar = nice_scale_len(x1 - x0)
    bx, by = x1 - 0.06 * (x1 - x0) - bar, y0 + 0.06 * (y1 - y0)
    ax.plot([bx, bx + bar], [by, by], color="#222222", lw=2.4, zorder=10)
    ax.text(bx + bar / 2, by + 0.02 * (y1 - y0), f"{bar:g} m", ha="center", va="bottom",
            fontsize=8, color="#222222", zorder=10)

    ax.set_xlim(x0, x1)
    ax.set_ylim(y0, y1)
    ax.set_aspect("equal", adjustable="box")
    ax.set_xlabel("x, m")
    ax.set_ylabel("y, m")
    ax.grid(True, color="#b9c6d2", lw=0.4, alpha=0.5, zorder=0)
    ax.set_title(title, fontsize=12, loc="left")


def draw_section(ax, name, p0, p1, orig, iso, land_segs):
    length = math.hypot(p1[0] - p0[0], p1[1] - p0[1])
    orig_cross = []
    for level, segs in orig.items():
        for t in line_crossings(p0, p1, segs):
            orig_cross.append((t, level))
    land_cross = dedup_crossings([(t, 0.0) for t in line_crossings(p0, p1, land_segs)])
    syn_cross = []
    for level, segs in iso:
        for t in line_crossings(p0, p1, segs):
            syn_cross.append((t, level))
    orig_cross = dedup_crossings(orig_cross + land_cross)
    syn_cross = dedup_crossings(syn_cross)

    d_p1, z_p1 = completed_profile(orig_cross, length)
    all_cross = dedup_crossings(orig_cross + syn_cross)
    d_den, z_den = completed_profile(all_cross, length)

    if not d_p1:
        ax.text(0.5, 0.5, "transect misses the charted isobaths", ha="center", va="center",
                transform=ax.transAxes, fontsize=10)
        ax.set_title(f"Section {name}–{name}′", loc="left")
        return

    zmax = max(z_p1 + z_den) if z_den else max(z_p1)
    zmin = min(z_p1 + z_den) if z_den else min(z_p1)
    pad = max(0.6, 0.08 * (zmax - zmin))
    top = zmin - pad
    bottom = zmax + pad

    ax.fill_between(d_den, z_den, top, color="#cfe2f0", alpha=0.45, zorder=1, linewidth=0)
    ax.plot(d_p1, z_p1, color=C_ORIG, lw=2.2, ls=(0, (6, 3)), zorder=6,
            label="original P1 (chart isobaths + land only)")
    ax.plot(d_den, z_den, color=C_SYN, lw=2.3, zorder=5,
            label="densified (original + synthetic isobaths)")

    for level in sorted(orig):
        if zmin - pad <= level <= zmax + pad:
            ax.axhline(level, color="#9aa7b4", lw=0.6, ls=(0, (2, 3)), zorder=2)
            ax.text(length, level, f" {level:g} m", color="#5b6875", fontsize=7, va="center")

    ox = [t * length for t, lv in orig_cross if lv > 0.0]
    oz = [lv for _, lv in orig_cross if lv > 0.0]
    ax.scatter(ox, oz, s=70, c=C_ORIG, marker="o", edgecolors="white", linewidths=1.1, zorder=7,
               label="original isobath crossing")
    lx = [t * length for t, lv in orig_cross if lv == 0.0]
    ax.scatter(lx, [0.0] * len(lx), s=64, c=C_LAND_EDGE, marker="s", edgecolors="white",
               linewidths=1.1, zorder=7, label="land / coastline crossing")
    sx = [t * length for t, _ in syn_cross]
    sz = [lv for _, lv in syn_cross]
    ax.scatter(sx, sz, s=58, c=C_SYN, marker="^", edgecolors="white", linewidths=1.0, zorder=8,
               label="synthetic isobath crossing")

    ax.set_xlim(0, length)
    ax.set_ylim(bottom, top)  # inverted: depth increases downward
    ax.set_xlabel("distance along section, m")
    ax.set_ylabel("depth, m (down)")
    ax.grid(True, alpha=0.20)
    ax.set_title(f"Section {name}–{name}′  ({length:.0f} m, "
                 f"{len(orig_cross)} original / {len(syn_cross)} synthetic crossings)",
                 fontsize=10.5, loc="left")


def build_argparser():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--chart", required=True)
    ap.add_argument("--iso", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--window", nargs=4, type=float, required=True, metavar=("X0", "X1", "Y0", "Y1"))
    ap.add_argument("--section", action="append", required=True,
                    metavar="X0,Y0,X1,Y1", help="transect; repeat for A–A' and B–B'")
    ap.add_argument("--labels", nargs="*", default=None, help="section names (default A, B, ...)")
    ap.add_argument("--title", default=None)
    ap.add_argument("--step", default=None, help="densify step shown in the suptitle")
    ap.add_argument("--dpi", type=int, default=200)
    return ap


def main(argv):
    args = build_argparser().parse_args(argv)
    chart = parse_chart(args.chart)
    iso = read_iso(args.iso)
    orig = chart_segments_world(chart)
    land_segs = land_boundary_world(chart)
    win = tuple(args.window)

    sections = []
    for i, spec in enumerate(args.section):
        vals = [float(v) for v in spec.split(",")]
        if len(vals) != 4:
            raise SystemExit(f"bad --section {spec!r}: want X0,Y0,X1,Y1")
        name = args.labels[i] if args.labels and i < len(args.labels) else chr(ord("A") + i)
        sections.append(((vals[0], vals[1]), (vals[2], vals[3]), name))

    nsec = len(sections)
    height = 9.2 if nsec == 1 else 11.6
    fig = plt.figure(figsize=(19.5, height))
    gs = fig.add_gridspec(nsec, 2, width_ratios=[1.30, 1.0], wspace=0.16,
                          hspace=0.30 if nsec > 1 else 0.0)
    ax_plan = fig.add_subplot(gs[:, 0])
    ax_sec = [fig.add_subplot(gs[i, 1]) for i in range(nsec)]

    name = args.title or "Synthetic intermediate isobaths between charted contours"
    step_txt = f", step {args.step} m" if args.step else ""
    draw_plan(ax_plan, chart, orig, iso, win, sections,
              f"Plan view — {name}{step_txt}")
    for ax, (p0, p1, label) in zip(ax_sec, sections):
        draw_section(ax, label, p0, p1, orig, iso, land_segs)

    has_land = bool(chart["land"] or chart["walls"])
    handles = []
    if has_land:
        handles.append(Patch(facecolor=C_LAND_FILL, edgecolor=C_LAND_EDGE, linewidth=1.2,
                            label="Land / coastline / walls"))
    handles += [
        Line2D([0], [0], color=C_ORIG, lw=2.6, label="Original charted isobaths"),
        Line2D([0], [0], color=C_SYN, lw=2.0, label="Synthetic densified isobaths"),
        Line2D([0], [0], color=C_TRANSECT, lw=2.4, ls=(0, (7, 4)), label="Cross-section transect"),
        Line2D([0], [0], color=C_ORIG, lw=2.2, ls=(0, (6, 3)),
               label="Section: original P1 (charted isobaths + land)"),
        Line2D([0], [0], color=C_SYN, lw=2.3, label="Section: densified (originals + synthetic)"),
        Line2D([0], [0], color=C_ORIG, marker="o", ms=8, lw=0, label="Section × original isobath"),
        Line2D([0], [0], color=C_SYN, marker="^", ms=8, lw=0, label="Section × synthetic isobath"),
    ]
    if has_land:
        handles.append(Line2D([0], [0], color=C_LAND_EDGE, marker="s", ms=8, lw=0,
                              label="Section × land / coast"))
    fig.legend(handles=handles, loc="lower center", ncol=5, fontsize=8.5, frameon=False,
               bbox_to_anchor=(0.5, 0.006))
    fig.suptitle(f"{name}{step_txt}  —  advisory reconstruction from public ENC, NOT for navigation",
                 fontsize=13, y=0.985)
    fig.text(0.5, 0.058, "Sections are reconstructed from the original and synthetic isobath crossings "
             "along each transect (not a TIN depth sample).", ha="center", fontsize=7.5, style="italic",
             color="#444444")
    fig.subplots_adjust(left=0.045, right=0.985, top=0.945, bottom=0.115)
    fig.savefig(args.out, dpi=args.dpi, bbox_inches="tight")
    plt.close(fig)
    print(f"wrote {args.out}: plan window {win}, {nsec} section(s), "
          f"{len(iso)} synthetic levels, {len(orig)} original levels")


if __name__ == "__main__":
    main(sys.argv[1:])
