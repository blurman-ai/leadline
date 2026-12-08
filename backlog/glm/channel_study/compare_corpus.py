#!/usr/bin/env python3
"""Compare two snapshots of the channel-study corpus produced by run_corpus.sh.

    python3 backlog/glm/channel_study/compare_corpus.py BASELINE_TAG CURRENT_TAG [--groups probe,crossband,focus]
                                                            [--variants a,b]

Prints one markdown table per group with `baseline -> current (delta)` per metric and marks every metric
that got worse with `!` (lower is better for every metric; `=` means unchanged). Cells missing from
either snapshot are listed as MISSING. Exit code 1 when a guard metric got worse -- crossband Band-5
`p95_over` or `rmse`, or any metric on `US3EC08M` -- so the script works as a gate. It only reads what
the C++ tools wrote: no geometry is computed here.
"""

import argparse
import os
import sys

RUNS = os.path.join(os.path.dirname(os.path.abspath(__file__)), "runs")
PROBE_KEYS = ["recon_br_mean", "recon_br_p95", "ref_br_mean", "ref_br_p95"]
TITLES = {
    "probe": "Probe charts (naive_worst_probe)",
    "crossband": "Cross-band pairs (crossband_bench)",
    "focus": "Channel / harbour focus charts (naive_worst_probe)",
}
# metric -> (stderr line prefix, key in that line, decimals); values are metres except comps (count)
XB_KEYS = {
    "recon": ("XB holdout ", "recon_br_mean", 2),
    "recon_p95": ("XB holdout ", "recon_br_p95", 2),
    "ref": ("XB holdout ", "ref_br_mean", 2),
    "ref_p95": ("XB holdout ", "ref_br_p95", 2),
    "b5_rmse": ("XB snd ", "rmse", 3),
    "b5_over": ("XB snd ", "p95_over", 3),
    "turn_deg": ("XB holdout_iso ", "turn_deg", 2),
    "comps": ("XB holdout_iso ", "comps", 0),
}
DECIMALS = {m: 2 for m in PROBE_KEYS} | {m: spec[2] for m, spec in XB_KEYS.items()}
XB_GUARD = ["b5_over", "b5_rmse"]
GUARD_ITEM = "US3EC08M"


def tolerance(metric):
    return 0.5 * 10 ** (-DECIMALS[metric])


def read_lines(path):
    if not os.path.isfile(path):
        return None
    with open(path, encoding="utf-8", errors="replace") as f:
        return f.readlines()


def values(tokens, keys):
    """`key=value` pairs of a token list (missing keys stay absent)."""
    out = {}
    for token in tokens:
        key, sep, value = token.partition("=")
        if sep and key in keys:
            try:
                out[key] = float(value)
            except ValueError:
                pass
    return out


def probe_metrics(path):
    lines = read_lines(path)
    if lines is None:
        return None
    for line in lines:
        if line.startswith("META "):
            tokens = line.split()
            return values((f"{k}={v}" for k, v in zip(tokens, tokens[1:])), PROBE_KEYS)  # `recon_br_mean 41.1`
    return {}


def xb_metrics(path):
    lines = read_lines(path)
    if lines is None:
        return None
    out = {}
    for line in lines:
        for metric, (prefix, key, _) in XB_KEYS.items():
            if metric not in out and line.startswith(prefix):
                found = values(line.split(), [key]).get(key)
                if found is not None:
                    out[metric] = found
    return out


def load(tag, group, item, variant):
    stem = os.path.join(RUNS, tag, group, f"{item}.{variant}")
    return xb_metrics(stem + ".log") if group == "crossband" else probe_metrics(stem + ".txt")


def cell(base, cur, metric):
    if base is None or cur is None:
        return "n/a", False, False
    a, b = base.get(metric), cur.get(metric)
    if a is None or b is None:
        return "n/a", False, False
    d, nd = b - a, DECIMALS[metric]
    changed, worse = abs(d) > tolerance(metric), d > tolerance(metric)
    mark = " !" if worse else ("" if changed else " =")
    return f"{a:.{nd}f} -> {b:.{nd}f} ({d:+.{nd}f}){mark}", changed, worse


def guard_metrics(group, item):
    if group == "crossband":
        return XB_GUARD
    return PROBE_KEYS if item.startswith(GUARD_ITEM) else []


def table(tag_a, tag_b, group, items, variants):
    metrics = PROBE_KEYS if group != "crossband" else list(XB_KEYS)
    lines = [f"\n### {TITLES.get(group, group)}: `{tag_a}` -> `{tag_b}`\n",
             "| Chart / pair | Variant | " + " | ".join(metrics) + " |", "|---|---|" + "---|" * len(metrics)]
    missing = flagged = 0
    identical = True
    for item in items:
        for variant in variants:
            a, b = load(tag_a, group, item, variant), load(tag_b, group, item, variant)
            if a is None or b is None:
                missing += 1
                lines.append(f"| {item} | {variant} | MISSING in {tag_a if a is None else tag_b} |")
                continue
            cells = [cell(a, b, m) for m in metrics]
            identical = identical and not any(c[1] for c in cells)
            if any(c[2] for m, c in zip(metrics, cells) if m in guard_metrics(group, item)):
                flagged += 1
                lines.append(f"| {item} | {variant} | **GUARD** " + " | ".join(c[0] for c in cells) + " |")
            else:
                lines.append(f"| {item} | {variant} | " + " | ".join(c[0] for c in cells) + " |")
    print("\n".join(lines))
    return missing, flagged, identical


def ok_cells(tag):
    cells = []
    with open(os.path.join(RUNS, tag, "status.tsv"), encoding="utf-8") as f:
        for line in f:
            parts = line.rstrip("\n").split("\t")
            if len(parts) >= 4 and parts[0] == "ok":
                cells.append((parts[1], parts[2], parts[3]))
    return cells


def main():
    ap = argparse.ArgumentParser(description="Compare two run_corpus.sh snapshots (baseline -> current).")
    ap.add_argument("baseline")
    ap.add_argument("current")
    ap.add_argument("--groups", default="probe,crossband,focus")
    ap.add_argument("--variants", default=None, help="default: every variant present in the baseline snapshot")
    args = ap.parse_args()

    cells = ok_cells(args.baseline)
    if not cells:
        sys.exit(f"no ok cells in {os.path.join(RUNS, args.baseline, 'status.tsv')}")
    variants = args.variants.split(",") if args.variants else sorted({c[2] for c in cells})
    missing = flagged = 0
    identical = True
    for group in (g for g in args.groups.split(",") if g):
        items = sorted({c[1] for c in cells if c[0] == group})
        if items:
            m, f, i = table(args.baseline, args.current, group, items, variants)
            missing, flagged, identical = missing + m, flagged + f, identical and i
    verdict = "All metrics identical to the baseline." if identical and not missing else "Metrics differ from the baseline."
    print(f"\nCells missing: {missing}. Guard cells worse: {flagged}. {verdict}")
    sys.exit(1 if flagged or missing else 0)


if __name__ == "__main__":
    main()
