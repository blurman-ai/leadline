#!/usr/bin/env python3
"""Render the archived blind-pit cross-section rows; no pipeline geometry is computed here."""
import csv
import sys

import matplotlib.pyplot as plt


def main() -> None:
    rows = {}
    with open(sys.argv[1], newline="") as f:
        for row in csv.DictReader(f):
            rows.setdefault(row["method"], []).append((float(row["x"]), float(row["surface"]), float(row["truth"])))
    fig, ax = plt.subplots(figsize=(12, 7))
    truth_done = False
    for method in ("naive", "canonical", "strip", "tension"):
        pts = rows.get(method, [])
        if not pts:
            continue
        if not truth_done:
            ax.plot([p[0] for p in pts], [p[2] for p in pts], color="black", lw=2.5, label="hidden analytic truth")
            truth_done = True
        ax.plot([p[0] for p in pts], [p[1] for p in pts], lw=1.8, label=method)
    ax.axvspan(742, 818, color="orange", alpha=0.10, label="closed-ring interior")
    ax.set_xlabel("x along pit centreline (m)")
    ax.set_ylabel("depth (m, positive down)")
    ax.set_title("#191 blind pit: derivative-aware tension removes the artificial 10 m shelf")
    ax.invert_yaxis()
    ax.grid(alpha=0.25)
    ax.legend()
    fig.tight_layout()
    fig.savefig(sys.argv[2], dpi=160)


if __name__ == "__main__":
    main()
