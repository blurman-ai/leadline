#!/usr/bin/env python3
# Cluster figure for the pit/overdeep census (backlog/glm/pit_census): source chart crop
# (isobaths + soundings + overdeep strip samples + truth soundings) above the profile section
# (per-surface z(t) lines + truth soundings in the corridor). Python only draws exported rows;
# all geometry was measured by pit_census.cpp.
#
#   python3 plot_cluster.py --chart C.chart --center X Y --span 2500 \
#     --surface canonical=runs/.../profile.canonical.csv --surface naive=... --surface tension=... \
#     --records census/pit.CHART.canonical.CHART2.chart.tsv --strip-csv census/pit....strip.csv \
#     [--cluster X0,Y0,X1,Y1] --out plots/name.png
import argparse
import csv

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt


def read_chart(path):
    scale_x = scale_y = 1.0
    contours = []  # (level, [(wx1,wy1,wx2,wy2), ...])
    soundings = []  # (wx, wy, depth)
    with open(path) as f:
        lines = f.read().splitlines()
    i = 0
    while i < len(lines):
        parts = lines[i].split()
        if parts[0] == "META":
            scale_x, scale_y = float(parts[1]), float(parts[2])
        elif parts[0] == "CONTOUR":
            level, nseg = float(parts[1]), int(parts[2])
            segs = []
            for j in range(nseg):
                ax, ay, bx, by = map(int, lines[i + 1 + j].split())
                segs.append((ax / scale_x, ay / scale_y, bx / scale_x, by / scale_y))
            contours.append((level, segs))
            i += nseg
        elif parts[0] == "SOUNDING":
            n = int(parts[1])
            for j in range(n):
                gx, gy, d = lines[i + 1 + j].split()
                soundings.append((int(gx) / scale_x, int(gy) / scale_y, float(d)))
            i += n
        i += 1
    return contours, soundings


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--chart", required=True)
    ap.add_argument("--center", nargs=2, type=float, required=True)
    ap.add_argument("--span", type=float, default=2500.0, help="half-width of the crop, m")
    ap.add_argument("--surface", action="append", default=[], help="name=profile.csv (repeatable)")
    ap.add_argument("--records", help="pit_census holdout records tsv (truth soundings + z)")
    ap.add_argument("--strip-csv", help="pit_census overdeep strip rows csv")
    ap.add_argument("--cluster", help="X0,Y0,X1,Y1 rectangle to outline")
    ap.add_argument("--corridor", type=float, default=200.0, help="profile corridor for truth soundings, m")
    ap.add_argument("--out", required=True)
    args = ap.parse_args()

    cx, cy = args.center
    x0, x1, y0, y1 = cx - args.span, cx + args.span, cy - args.span, cy + args.span
    contours, soundings = read_chart(args.chart)

    fig, (ax_map, ax_prof) = plt.subplots(1, 2, figsize=(13.5, 6.2), width_ratios=[1.15, 1.0])

    # ---- plan crop ------------------------------------------------------------------
    cmap = plt.get_cmap("viridis")
    levels = sorted({lvl for lvl, _ in contours})
    for lvl, segs in contours:
        col = cmap(levels.index(lvl) / max(1, len(levels) - 1))
        for (ax, ay, bx, by) in segs:
            if ax < x0 - 500 and bx < x0 - 500 or ax > x1 + 500 and bx > x1 + 500:
                continue
            if ay < y0 - 500 and by < y0 - 500 or ay > y1 + 500 and by > y1 + 500:
                continue
            ax_map.plot([ax, bx], [ay, by], color=col, lw=0.9, zorder=2)
    snd_x = [s[0] for s in soundings if x0 <= s[0] <= x1 and y0 <= s[1] <= y1]
    snd_y = [s[1] for s in soundings if x0 <= s[0] <= x1 and y0 <= s[1] <= y1]
    snd_d = [s[2] for s in soundings if x0 <= s[0] <= x1 and y0 <= s[1] <= y1]
    sc = ax_map.scatter(snd_x, snd_y, c=snd_d, cmap="viridis", s=14, edgecolors="k", linewidths=0.3, zorder=3)
    plt.colorbar(sc, ax=ax_map, label="charted sounding depth, m")
    if args.strip_csv:
        with open(args.strip_csv) as f:
            rows = list(csv.DictReader(f))
        ox = [float(r["x"]) for r in rows if x0 <= float(r["x"]) <= x1 and y0 <= float(r["y"]) <= y1]
        oy = [float(r["y"]) for r in rows if x0 <= float(r["x"]) <= x1 and y0 <= float(r["y"]) <= y1]
        oe = [float(r["excess"]) for r in rows if x0 <= float(r["x"]) <= x1 and y0 <= float(r["y"]) <= y1]
        if ox:
            so = ax_map.scatter(ox, oy, c=oe, cmap="Reds", s=7, marker="s", zorder=4)
            plt.colorbar(so, ax=ax_map, label="overdeep vs strip read, m")
    if args.records:
        with open(args.records) as f:
            rows = list(csv.DictReader(f))
        tx = [float(r["wx"]) for r in rows if x0 <= float(r["wx"]) <= x1 and y0 <= float(r["wy"]) <= y1]
        ty = [float(r["wy"]) for r in rows if x0 <= float(r["wx"]) <= x1 and y0 <= float(r["wy"]) <= y1]
        te = [float(r["excess"]) for r in rows if x0 <= float(r["wx"]) <= x1 and y0 <= float(r["wy"]) <= y1]
        if tx:
            st = ax_map.scatter(tx, ty, c=te, cmap="coolwarm", vmin=-20, vmax=20, s=22, marker="o",
                                edgecolors="k", linewidths=0.4, zorder=5)
            plt.colorbar(st, ax=ax_map, label="holdout excess, m")
    if args.cluster:
        bx0, by0, bx1, by1 = map(float, args.cluster.split(","))
        ax_map.add_patch(plt.Rectangle((bx0, by0), bx1 - bx0, by1 - by0, fill=False, color="crimson", lw=1.6,
                                       zorder=6))
    ax_map.plot([cx], [cy], marker="+", color="lime", ms=14, mew=2, zorder=7)
    ax_map.set_xlim(x0, x1)
    ax_map.set_ylim(y0, y1)
    ax_map.set_aspect("equal")
    ax_map.set_title(f"{args.chart.split('/')[-1]} crop @ ({cx:.0f},{cy:.0f}) ± {args.span:.0f} m")

    # ---- profile section ------------------------------------------------------------
    for spec in args.surface:
        name, path = spec.split("=", 1)
        with open(path) as f:
            rows = list(csv.DictReader(f))
        t = [float(r["t"]) for r in rows]
        z = [float(r["z"]) for r in rows]
        ax_prof.plot(t, z, lw=1.6, label=name)
        # truth soundings projected on the profile line (endpoints = first/last row)
        if args.records:
            p0 = (float(rows[0]["wx"]), float(rows[0]["wy"]))
            p1 = (float(rows[-1]["wx"]), float(rows[-1]["wy"]))
            import math

            dx, dy = p1[0] - p0[0], p1[1] - p0[1]
            n = math.hypot(dx, dy) or 1.0
            ux, uy = dx / n, dy / n
            with open(args.records) as f:
                rr = list(csv.DictReader(f))
            tt = [None] * len(rr)
            for i, r in enumerate(rr):
                wx, wy = float(r["wx"]), float(r["wy"])
                proj = (wx - p0[0]) * ux + (wy - p0[1]) * uy
                perp = abs(-(wx - p0[0]) * uy + (wy - p0[1]) * ux)
                if perp <= args.corridor and 0 <= proj <= n:
                    tt[i] = (proj, float(r["truth"]))
            pts = [p for p in tt if p]
            if pts:
                ax_prof.scatter([p[0] for p in pts], [p[1] for p in pts], color="k", s=26, zorder=5,
                                label="truth soundings")
    ax_prof.set_xlabel("t along profile, m")
    ax_prof.set_ylabel("surface depth, m")
    ax_prof.set_title("profile through the worst place (profile direction = downslope)")
    ax_prof.grid(alpha=0.3)
    ax_prof.legend(fontsize=8)

    plt.tight_layout()
    plt.savefig(args.out, dpi=140)
    print(f"written {args.out}")


if __name__ == "__main__":
    main()
