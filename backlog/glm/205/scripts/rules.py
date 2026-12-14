#!/usr/bin/env python3
"""#205 study plumbing: the three blind (no-answer) rule candidates as bench flags.

Operands are chart-derived only (see scripts/features.py): w = hidden-rung bracket-strip width p50,
s = sounding nearest-neighbour median, medianEdge = the base solve's mesh median edge. No deviation,
no truth, no hidden isobath geometry enters a rule.

Usage: rules.py [rule]   -> lines "<chart> <rule> <flags...>"
"""
import os
import subprocess
import sys

ROOT = subprocess.check_output(["git", "rev-parse", "--show-toplevel"], text=True).strip()


def clamp(v, lo, hi):
    return max(lo, min(hi, v))


def main(only=None):
    rows = []
    with open(os.path.join(ROOT, "backlog/glm/205/features.tsv")) as fh:
        head = fh.readline().rstrip("\n").split("\t")
        for line in fh:
            p = line.rstrip("\n").split("\t")
            rows.append(dict(zip(head, p)))
    for r in rows:
        chart = r["chart"]
        med_edge = float(r["medianEdgeM"])
        w = float(r["stripW_p50"])
        s = float(r["snd_med_m"])
        rules = {
            # R1: tension length = a quarter of the bracket strip, clamped against the mesh edge;
            # node cap = strip width / 6 (a sixth of the strip is a six-node strip).
            "R1": f"--tension-scale {clamp(0.25 * w / med_edge, 2.0, 8.0):.2f} "
                  f"--tension-max-spacing {clamp(w / 6.0, 50.0, 350.0):.0f}",
            # R2: keep the default tension scale, apply only the chart-derived node cap.
            "R2": f"--tension-scale 2.5 --tension-max-spacing {clamp(w / 6.0, 50.0, 350.0):.0f}",
            # R3: tension length from the chart sampling density instead (0.4 x sounding spacing).
            "R3": f"--tension-scale {clamp(0.4 * s / med_edge, 2.0, 8.0):.2f}",
        }
        for name, flags in rules.items():
            if only is None or only == name:
                print(f"{chart} {name} {flags}")


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else None)
