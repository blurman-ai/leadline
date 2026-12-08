#!/usr/bin/env python3
"""Flatten the META / XB summary lines of every cell under runs/ into one TSV (`summary_runs.tsv`), so the
numbers quoted in REPORT.md stay in git although the raw dumps (runs/, ~1.4 GB, gitignored) stay local.

    python3 backlog/glm/channel_study/prototypes/summarize_runs.py

Columns: run (path under runs/), kind, tag, item, variant, note, then the tool metrics (metres) and the
cell's wall time / RSS. Reads only what the C++ tools wrote; computes nothing geometric. Cells of the
`baseline`, `measure`, `sweep`, `sweep2` tags were run with ASLR on (see DEFECT_ASLR.md for the wobble).
"""
import csv
import os
import re
import sys

STUDY = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, STUDY)
import compare_corpus as cc  # noqa: E402

THALGATE = {
    "axis_kept": re.compile(r"axis segs kept=(\d+)"),
    "axis_skipped": re.compile(r"axis segs kept=\d+ skipped=(\d+)"),
    "pits_kept": re.compile(r"pit lifts kept=(\d+)"),
    "pits_skipped": re.compile(r"pit lifts kept=\d+ skipped=(\d+)"),
}
COLUMNS = ["run", "kind", "tag", "item", "variant", "note", "holdout", "l1", "l2", "recon", "recon_p95", "ref",
           "ref_p95", "b5_rmse", "b5_over", "turn_deg", "comps", "axis_kept", "axis_skipped", "pits_kept",
           "pits_skipped", "wall_s", "rss_mb"]
# probe META keys (compare_corpus.PROBE_KEYS) -> this table's column names
PROBE_COLUMNS = dict(zip(cc.PROBE_KEYS, ["recon", "recon_p95", "ref", "ref_p95"]))


def meta_scalars(path):
    """holdout / l1 / l2 of a probe dump's META line (`key value` pairs)."""
    if not os.path.isfile(path):
        return {}
    with open(path, encoding="utf-8", errors="replace") as f:
        for line in f:
            if line.startswith("META "):
                tokens = line.split()
                return {k: v for k, v in zip(tokens, tokens[1:]) if k in ("holdout", "l1", "l2")}
    return {}


def log_scalars(path):
    """THALGATE counters and the TIME marker of a cell's .log."""
    out = {}
    if not os.path.isfile(path):
        return out
    with open(path, encoding="utf-8", errors="replace") as f:
        text = f.read()
    for key, pattern in THALGATE.items():
        found = pattern.search(text)
        if found:
            out[key] = found.group(1)
    time = re.search(r"^TIME wall=([0-9.]+) rss=(\d+)", text, re.M)
    if time:
        out["wall_s"], out["rss_mb"] = time.group(1), f"{int(time.group(2)) / 1024:.0f}"
    return out


def tag_note(rel):
    """(tag, note) from the run path: `sweep3/g300/X` -> ('sweep3', 'thalweg=1.0 gate=300')."""
    parts = rel.split(os.sep)
    gate = re.fullmatch(r"g(\d+)", parts[1]) if len(parts) > 2 else None
    note = "tension defaults" if parts[-1].endswith(".tension") else ""
    if gate:
        note = f"thalweg=1.0 gate={int(gate.group(1))}"
    elif parts[-1].endswith(".tension_thalweg1"):
        note = "thalweg=1.0, gate off"
    return parts[0], note


def main():
    rows = []
    for root, _dirs, files in os.walk(cc.RUNS):
        for name in sorted(files):
            path = os.path.join(root, name)
            if name.endswith(".txt"):
                kind, metrics = "probe", cc.probe_metrics(path)
                log = path[:-4] + ".log"
            elif name.endswith(".log"):
                kind, metrics = "crossband", cc.xb_metrics(path)
                log = path
            else:
                continue
            if not metrics:
                continue
            rel = os.path.relpath(path, cc.RUNS)
            stem = rel.rsplit(".", 1)[0]
            tag, note = tag_note(rel)
            scalars = log_scalars(log)
            scalars.update(meta_scalars(path) if kind == "probe" else {})
            name, dot, variant = os.path.basename(stem).partition(".")
            metrics = {PROBE_COLUMNS.get(k, k): v for k, v in metrics.items()}
            row = {"run": stem, "kind": kind, "tag": tag, "item": name, "variant": variant if dot else "custom",
                   "note": note}
            row.update({key: metrics.get(key, "") for key in cc.PROBE_KEYS + list(cc.XB_KEYS)})
            row.update(scalars)
            rows.append(row)
    rows.sort(key=lambda r: r["run"])
    out = os.path.join(STUDY, "summary_runs.tsv")
    with open(out, "w", newline="", encoding="utf-8") as f:
        writer = csv.DictWriter(f, fieldnames=COLUMNS, delimiter="\t", extrasaction="ignore", restval="")
        writer.writeheader()
        writer.writerows(rows)
    print(f"{len(rows)} cells -> {os.path.relpath(out)}")


if __name__ == "__main__":
    main()
