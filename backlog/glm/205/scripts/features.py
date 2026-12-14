#!/usr/bin/env python3
"""#205 study plumbing (not pipeline logic): per-chart frozen crop centre and chart-derived length scales.

Reads the raw bench tables of one tag and prints two TSVs:
  centers.txt   <chart> <x> <y>   the frozen crop centre (written once, then read by scripts/sweep.sh)
  features.tsv  per chart: hidden rung, strip-width quantiles, contour-link median at the hidden rung,
                sounding nearest-neighbour spacing inside the bracket band, and the mesh median edge.

The centre is answer-free: the hidden rung's own samples are chart geometry, and only their strip width
(`width` column, a chart quantity) is used to pick a representative point — never a deviation.
"""
import math
import os
import statistics
import subprocess
import sys

ROOT = subprocess.check_output(["git", "rev-parse", "--show-toplevel"], text=True).strip()
DATA = os.path.join(ROOT, "data-local/crossband_typed_194")


def read_records(path):
    rows = []
    with open(path) as fh:
        head = fh.readline().rstrip("\n").split("\t")
        idx = {k: i for i, k in enumerate(head)}
        for line in fh:
            p = line.rstrip("\n").split("\t")
            if len(p) < len(head):
                continue
            rows.append({k: float(p[i]) for k, i in idx.items()})
    return rows


def quantile(vals, q):
    s = sorted(vals)
    if not s:
        return float("nan")
    return s[min(len(s) - 1, int(round(q * (len(s) - 1))))]


def chart_scales(chart):
    """Contour-link median at the hidden rung and sounding spacing inside the bracket band (chart-only)."""
    out = subprocess.run(
        [os.path.join(ROOT, "build/release/contour_density"), os.path.join(DATA, chart + ".chart")],
        capture_output=True, text=True
    ).stdout
    scale = None
    link = {}
    for line in out.splitlines():
        if "scale=" in line:
            scale = float(line.split("scale=")[1].split("units/m")[0])
        parts = line.split()
        if len(parts) == 7 and parts[0].replace(".", "").isdigit():
            link[float(parts[0])] = float(parts[2])
    if scale is None:
        return float("nan"), float("nan")
    return link, scale


def soundings(chart):
    pts = []
    with open(os.path.join(DATA, chart + ".chart")) as fh:
        n = 0
        for line in fh:
            t = line.split()
            if not t:
                continue
            if t[0] == "SOUNDING":
                n = int(t[1])
                continue
            if n > 0:
                pts.append((float(t[0]), float(t[1]), float(t[2])))
                n -= 1
    return pts


def nn_spacing(pts, scale):
    """Median nearest-neighbour distance (m) over a subsample — O(n^2) on a stride-subsample."""
    step = max(1, len(pts) // 400)
    sub = pts[::step]
    d = []
    for i, a in enumerate(sub):
        best = float("inf")
        for j, b in enumerate(sub):
            if i == j:
                continue
            dd = math.hypot(b[0] - a[0], b[1] - a[1]) / scale
            best = min(best, dd)
        if best < float("inf"):
            d.append(best)
    return statistics.median(d) if d else float("nan")


def main(tag):
    outdir = os.path.join(ROOT, "data-local/205", tag)
    charts = sorted({os.path.basename(p).split("__")[1] for p in os.listdir(outdir) if p.endswith(".rec.tsv")})
    centers, feats = [], []
    for chart in charts:
        path = [os.path.join(outdir, p) for p in os.listdir(outdir) if p.endswith(".rec.tsv") and f"__{chart}__" in p][0]
        rows = [r for r in read_records(path) if int(r["dir"]) == 1 and int(r["bracketed"]) == 1]
        widths = [r["width"] for r in rows]
        cx = statistics.median([r["x"] for r in rows])
        cy = statistics.median([r["y"] for r in rows])
        med_w = statistics.median(widths)
        # representative point: the sample whose strip width is the median width, closest to the rung centroid
        cand = [r for r in rows if abs(r["width"] - med_w) <= 0.02 * max(1.0, med_w)]
        if not cand:
            cand = rows
        pick = min(cand, key=lambda r: math.hypot(r["x"] - cx, r["y"] - cy))
        centers.append(f"{chart} {pick['x']:.2f} {pick['y']:.2f}")
        log = path.replace(".rec.tsv", ".log")
        med_edge, lt = float("nan"), float("nan")
        with open(log) as fh:
            for line in fh:
                if line.startswith("DIAG tension L_t="):
                    lt = float(line.split("L_t=")[1].split()[0])
                    med_edge = float(line.split("medianEdgeM=")[1].split()[0])
        link, scale = chart_scales(chart)
        snd = soundings(chart)
        feats.append((chart, med_edge, lt, med_w, quantile(widths, 0.9),
                      sum(1 for w in widths if w > 350.0) / max(1, len(widths)), link, scale, snd))
    with open(os.path.join(ROOT, "backlog/glm/205/centers.txt"), "w") as fh:
        fh.write("# #205 frozen crop centre per coarse chart (answer-free, see scripts/features.py)\n")
        fh.write("\n".join(centers) + "\n")
    cols = ["chart", "medianEdgeM", "L_t_m", "stripW_p50", "stripW_p90", "share_w_gt_350", "snd_med_m"]
    rows = []
    for chart, med_edge, lt, p50, p90, share, link, scale, snd in feats:
        rows.append((chart, med_edge, lt, p50, p90, share, nn_spacing(snd, scale)))
    with open(os.path.join(ROOT, "backlog/glm/205/features.tsv"), "w") as fh:
        fh.write("\t".join(cols) + "\n")
        for r in rows:
            cells = [r[0]] + [f"{v:.3f}" if k.startswith("share") else (f"{v:.1f}" if isinstance(v, float) else str(v))
                              for k, v in zip(cols[1:], r[1:])]
            fh.write("\t".join(cells) + "\n")
    print("chart\tmedianEdgeM\tL_t_m\tstripW_p50\tstripW_p90\tshare_w>350\tsnd_med_m")
    for chart, med_edge, lt, p50, p90, share, snd in rows:
        print(f"{chart}\t{med_edge:.1f}\t{lt:.1f}\t{p50:.1f}\t{p90:.1f}\t{share:.3f}\t{snd:.1f}")


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else "base")
