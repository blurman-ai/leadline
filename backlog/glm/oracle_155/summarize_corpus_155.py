#!/usr/bin/env python3
"""Summarize the #155 oracle crossband corpus."""
import glob
import math
import os
import re
import sys

CHARTS = ["JP34NC8G", "GR3CFQQK", "GR4APP12", "NO3B1208", "AU439145", "US3EC08M"]
BUDGETS = [256, 1024, 4096, 16384]


def parse_xb(text):
    rows = []
    for line in text.splitlines():
        if not line.startswith("XB holdout level="):
            continue
        try:
            rows.append({k: v for k, v in re.findall(r"(\w+)=([^\s]+)", line)})
        except ValueError:
            pass
    return rows[0] if rows else None


def num(row, key):
    try:
        return float(row[key])
    except (KeyError, TypeError, ValueError):
        return math.nan


def load(outdir):
    cells = {}
    for path in sorted(glob.glob(os.path.join(outdir, "*.txt"))):
        name = os.path.basename(path)[:-4]
        match = re.fullmatch(r"([A-Z0-9]+)\.(naive|oracle(\d+))", name)
        if not match:
            continue
        with open(path, encoding="utf-8", errors="replace") as handle:
            text = handle.read()
        row = parse_xb(text)
        if row is None:
            continue
        row["done"] = "TIME wall=" in text
        chart, variant, budget = match.group(1), match.group(2), match.group(3)
        cells[(chart, "naive" if variant == "naive" else int(budget))] = row
    return cells


def fmt(value, digits=2):
    return "-" if not math.isfinite(value) else f"{value:.{digits}f}"


def table(headers, rows):
    widths = [len(h) for h in headers]
    for row in rows:
        widths = [max(w, len(str(v))) for w, v in zip(widths, row)]
    lines = ["| " + " | ".join(str(h).ljust(w) for h, w in zip(headers, widths)) + " |",
             "|" + "|".join("-" * (w + 2) for w in widths) + "|"]
    lines += ["| " + " | ".join(str(v).ljust(w) for v, w in zip(row, widths)) + " |" for row in rows]
    return "\n".join(lines)


def summarize(outdir):
    cells = load(outdir)
    out = ["# #155 oracle corpus summary", ""]
    mean_rows, ratio_rows, ref_rows = [], [], []
    for chart in CHARTS:
        base = cells.get((chart, "naive"))
        base_mean = num(base, "recon_br_mean")
        mean_row, ratio_row, ref_row = [chart], [chart], [chart]
        for key in ["naive"] + BUDGETS:
            row = cells.get((chart, key))
            mean_row.append(fmt(num(row, "recon_br_mean")))
            ref_row.append(fmt(num(row, "ref_br_mean")))
            if key == "naive":
                ratio_row.append("1.00")
            else:
                r = num(row, "recon_br_mean") / base_mean if math.isfinite(base_mean) and base_mean else math.nan
                ratio_row.append(fmt(r, 3))
        mean_rows.append(mean_row)
        ratio_rows.append(ratio_row)
        ref_rows.append(ref_row)
    labels = ["chart", "naive"] + [str(b) for b in BUDGETS]
    out += ["## recon_br mean (m)", "", table(labels, mean_rows), ""]
    out += ["## recon_br mean / naive", "", table(labels, ratio_rows), ""]
    out += ["## ref_br mean (m)", "", table(labels, ref_rows), ""]
    detail = []
    for chart in CHARTS:
        for key in ["naive"] + BUDGETS:
            row = cells.get((chart, key))
            if not row:
                continue
            detail.append([
                chart, str(key), row.get("level", "-"), row.get("l1", "-"), row.get("l2", "-"),
                fmt(num(row, "recon_br_mean")), fmt(num(row, "recon_br_p95")),
                fmt(num(row, "ref_br_mean")), fmt(num(row, "ref_br_p95")),
                row.get("oracle_n", "0"), row.get("oracle_skipped", "0"),
                fmt(num(row, "oracle_spacing_m")), row.get("oracle_depth", "-"),
            ])
    out += ["## cells", "",
            table(["chart", "budget", "level", "l1", "l2", "recon mean", "recon p95", "ref mean", "ref p95",
                   "oracle n", "skipped", "spacing m", "oracle depth"], detail), ""]
    expected = len(CHARTS) * (len(BUDGETS) + 1)
    failed = sorted(os.path.basename(p) for p in glob.glob(os.path.join(outdir, "*.status")))
    out += ["```", f"CELLS present={len(cells)} of {expected} failed={len(failed)}"]
    if failed:
        out.append("FAILED " + " ".join(failed))
    out.append("```")
    return "\n".join(out)


def summarize_tsv(outdir):
    cells = load(outdir)
    cols = ["chart", "budget", "level", "l1", "l2", "recon_br_n", "recon_br_mean", "recon_br_p95",
            "ref_br_n", "ref_br_mean", "ref_br_p95", "oracle_n", "oracle_skipped", "oracle_spacing_m",
            "oracle_depth", "done"]
    print("\t".join(cols))
    for chart in CHARTS:
        for key in ["naive"] + BUDGETS:
            row = cells.get((chart, key))
            if not row:
                continue
            values = [chart, str(key)] + [row.get(c, "-") for c in cols[2:-1]] + [row.get("done", "False")]
            print("\t".join(str(v) for v in values))


def main(argv):
    if len(argv) < 2:
        print("usage: summarize_corpus_155.py [--tsv] <corpus155 dir>", file=sys.stderr)
        return 2
    outdir = argv[-1]
    if "--tsv" in argv:
        summarize_tsv(outdir)
    else:
        print(summarize(outdir))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
