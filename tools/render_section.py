#!/usr/bin/env python3
"""Plot a seabed cross-section (разрез): TIN depth vs distance along a cut line. Reads section_profile.csv
(produced by the C++ section_profile tool) and draws it. A channel reads as a V/U dip, a ridge as a bump,
a slope as a ramp — so the author eyeballs whether the classification matches the actual section.

Plotting only (CLAUDE.md): depth values are sampled over the TIN in C++; this script just draws.

Usage: render_section.py <section_profile.csv> <out.png> [title] [contour-levels "5,10,20"]
"""
import csv
import sys

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402


def read_profile(path):
    d, z = [], []
    with open(path) as fh:
        for r in csv.DictReader(fh):
            d.append(float(r["dist_m"]))
            z.append(float(r["depth_m"]))
    return d, z


def main():
    csv_path, out = sys.argv[1], sys.argv[2]
    title = sys.argv[3] if len(sys.argv) > 3 else "seabed cross-section (разрез)"
    levels = [float(v) for v in sys.argv[4].split(",")] if len(sys.argv) > 4 and sys.argv[4] else []
    d, z = read_profile(csv_path)
    if not d:
        print("no on-mesh samples in profile — nothing to draw")
        return
    fig, ax = plt.subplots(figsize=(11, 4.2))
    zmax = max(z)
    ax.fill_between(d, z, zmax, color="#9ecae1", alpha=0.45, zorder=1)  # water column above seabed
    ax.plot(d, z, color="#08306b", lw=1.6, zorder=3, label="seabed (TIN)")
    for lv in levels:  # source isobath levels crossing this section -> horizontal guides
        if min(z) <= lv <= zmax:
            ax.axhline(lv, color="#bbbbbb", lw=0.7, ls="--", zorder=2)
            ax.text(d[-1], lv, f" {lv:g} m", fontsize=6, color="#666", va="center")
    ax.invert_yaxis()  # depth increases downward
    ax.set_xlabel("distance along section, m")
    ax.set_ylabel("depth, m (down)")
    ax.set_title(title)
    ax.grid(True, alpha=0.25)
    ax.margins(x=0)
    fig.text(0.5, 0.005, "Advisory reconstruction from public NOAA ENC (S-57) — NOT for navigation.",
             ha="center", fontsize=7, style="italic")
    fig.savefig(out, dpi=140, bbox_inches="tight")
    plt.close(fig)
    print(f"wrote {out}  ({len(d)} samples, depth {min(z):.1f}..{zmax:.1f} m)")


if __name__ == "__main__":
    main()
