"""Render a crisp 1920x1080 isolated OFF -> ON comparison of computed isobaths
for a single leadline CLI toggle (e.g. P8 anisotropy, P1, P2/P10, channel beds).

Shows real ISO2 output directly: OFF (warm dashed/coral) vs ON (cyan solid),
on a fixed chart window. Includes BRIEF §0.5 advisory plate
and bottom-right academic source chip.
"""
import argparse
import os
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.collections import LineCollection
import numpy as np


def read_iso(path):
    out = {}
    scale = 1.0
    lv = None
    with open(path) as f:
        for line in f:
            parts = line.split()
            if not parts:
                continue
            if parts[0] == "ISO2":
                scale = float(parts[1])
            elif parts[0] == "META":
                continue
            elif parts[0] == "L":
                lv = round(float(parts[1]), 2)
                out.setdefault(lv, [])
            elif lv is not None and len(parts) >= 4:
                out[lv].append([
                    float(parts[0]) / scale, float(parts[1]) / scale,
                    float(parts[2]) / scale, float(parts[3]) / scale, float(parts[4]),
                ])
    return {k: (np.array(v)[:, :4].reshape(-1, 2, 2), np.array(v)[:, 4]) for k, v in out.items() if v}


def midpoint_distances(points, segments):
    """Distance to whole segments, independent of the target line's tessellation."""
    start = segments[:, 0]
    direction = segments[:, 1] - start
    length_squared = np.sum(direction ** 2, axis=1)
    length_squared[length_squared == 0] = 1
    distances = np.empty(len(points))
    for first in range(0, len(points), 96):
        batch = slice(first, first + 96)
        delta = points[batch, None, :] - start
        along = np.einsum("ijk,jk->ij", delta, direction) / length_squared
        delta -= np.clip(along, 0, 1)[..., None] * direction
        distances[batch] = np.sqrt(np.einsum("ijk,ijk->ij", delta, delta).min(axis=1))
    return distances


def find_best_box(a, b, half_w=950.0, margin_from_edge=120.0):
    all_pts = np.concatenate([segs.reshape(-1, 2) for segs, _ in b.values()])
    x0_all, y0_all = all_pts.min(axis=0)
    x1_all, y1_all = all_pts.max(axis=0)

    best = (0.0, 0.0, None)
    for lv in sorted(a):
        if lv not in b:
            continue
        sb = b[lv][0].mean(1)
        dists = midpoint_distances(sb, a[lv][0])
        order = np.argsort(dists)[::-1]
        for idx in order[:50]:
            x, y = sb[idx]
            if (x0_all + margin_from_edge < x < x1_all - margin_from_edge and
                    y0_all + margin_from_edge < y < y1_all - margin_from_edge):
                if dists[idx] > best[0]:
                    best = (float(dists[idx]), lv, (float(x), float(y)))
                break
    if best[2] is None:
        raise ValueError("No nonzero contour separation at shared levels inside the search bounds")
    cx, cy = best[2]
    return cx, cy, half_w, best[1], best[0]


def clip_segs(level, x0, x1, y0, y1):
    segs, confidence = level
    mnx = segs[:, :, 0].min(axis=1)
    mxx = segs[:, :, 0].max(axis=1)
    mny = segs[:, :, 1].min(axis=1)
    mxy = segs[:, :, 1].max(axis=1)
    keep = (mxx >= x0) & (mnx <= x1) & (mxy >= y0) & (mny <= y1)
    return segs[keep], confidence[keep]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--off", required=True)
    ap.add_argument("--on", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--title", required=True)
    ap.add_argument("--subtitle", required=True)
    ap.add_argument("--off-label", required=True)
    ap.add_argument("--on-label", required=True)
    ap.add_argument("--source", required=True)
    ap.add_argument("--box", nargs=3, type=float, metavar=("CX", "CY", "HALF"))
    ap.add_argument("--half", type=float, default=950.0)
    args = ap.parse_args()

    a, b = read_iso(args.off), read_iso(args.on)
    if args.box:
        cx, cy, hw = args.box
        best_lv, best_shift = None, None
    else:
        cx, cy, hw, best_lv, best_shift = find_best_box(a, b, half_w=args.half)

    hh = hw * 0.80
    x0, x1, y0, y1 = cx - hw, cx + hw, cy - hh, cy + hh

    bg = "#0b1420"
    panel = "#101d2e"
    fig = plt.figure(figsize=(19.2, 10.8), dpi=100, facecolor=bg)

    # Header
    fig.text(0.025, 0.94, args.title, color="#f4f8fc", fontsize=26, fontweight="bold", va="top")
    sub = args.subtitle
    if best_shift is not None:
        sub += f"  ·  Sampled ON → OFF contour separation: {best_shift:.1f} m at {best_lv:g} m isobath"
    fig.text(0.025, 0.892, sub, color="#b8cde0", fontsize=14, va="top")

    # Three panels: OFF | ON | OVERLAY
    specs = [
        (0.025, 0.14, 0.305, 0.68, "off", args.off_label, "#eb6056"),
        (0.3475, 0.14, 0.305, 0.68, "on", args.on_label, "#4ec6f0"),
        (0.67, 0.14, 0.305, 0.68, "both", "OVERLAY", "#f7c85c"),
    ]
    for left, bottom, w, h, mode, label, accent in specs:
        ax = fig.add_axes([left, bottom, w, h], facecolor=panel)
        ax.set_xlim(x0, x1)
        ax.set_ylim(y0, y1)
        ax.set_aspect("equal", adjustable="box")
        ax.set_xticks([])
        ax.set_yticks([])
        for sp in ax.spines.values():
            sp.set_edgecolor("#283c52")
            sp.set_linewidth(1.0)

        # Panel top label bar
        fig.text(left, 0.715, label, color="#f2f7fb", fontsize=13.5, fontweight="bold", va="bottom")
        fig.patches.append(plt.Rectangle((left, 0.70), w, 0.004,
                                         transform=fig.transFigure, facecolor=accent, edgecolor="none"))

        for lv in sorted(set(a) | set(b)):
            if mode in ("off", "both") and lv in a:
                segs, confidence = clip_segs(a[lv], x0, x1, y0, y1)
                if len(segs):
                    col = "#eb6056" if mode == "both" else "#d9e8f5"
                    ls = "--" if mode == "both" else "-"
                    lw = 1.6 if mode == "both" else 1.4
                    ax.add_collection(LineCollection(segs, colors=col, linewidths=lw, linestyles=ls, alpha=0.36 + 0.64 * confidence, zorder=3))
            if mode in ("on", "both") and lv in b:
                segs, confidence = clip_segs(b[lv], x0, x1, y0, y1)
                if len(segs):
                    col = "#4ec6f0" if mode == "both" else "#7cd6f5"
                    lw = 1.7 if mode == "both" else 1.4
                    ax.add_collection(LineCollection(segs, colors=col, linewidths=lw, alpha=0.36 + 0.64 * confidence, zorder=4))

        # Scale bar inside first panel
        if mode == "off":
            bar_m = 10 ** np.floor(np.log10(hw / 2))
            bx0, by0 = x0 + 0.06 * (x1 - x0), y0 + 0.06 * (y1 - y0)
            ax.plot([bx0, bx0 + bar_m], [by0, by0], color="#e8f1f8", lw=3.0, zorder=6)
            ax.text(bx0 + bar_m / 2, by0 + 0.025 * (y1 - y0), f"{bar_m:.0f} m",
                    color="#e8f1f8", fontsize=10, fontweight="bold", ha="center", va="bottom", zorder=6)


    # Bottom footer plates
    fig.text(0.025, 0.036,
             "Advisory reconstruction — not authoritative navigation depth  ·  Fainter lines indicate lower confidence",
             color="#c7d6e4", fontsize=11.5, va="center",
             bbox=dict(boxstyle="round,pad=0.35", facecolor="#132234", edgecolor="#2a3f57", lw=0.8))
    fig.text(0.975, 0.036, f"{args.source}",
             color="#ffd97d", fontsize=11.5, fontweight="bold", va="center", ha="right",
             bbox=dict(boxstyle="round,pad=0.35", facecolor="#132234", edgecolor="#4d4428", lw=0.8))

    os.makedirs(os.path.dirname(args.out), exist_ok=True)
    fig.savefig(args.out, dpi=100, facecolor=bg)
    plt.close(fig)
    print(f"WROTE {args.out} (crop center=({cx:.0f},{cy:.0f}), half={hw:.0f}m)"
          + sub.removeprefix(args.subtitle))


if __name__ == "__main__":
    main()
