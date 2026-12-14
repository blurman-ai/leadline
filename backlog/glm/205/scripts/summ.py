#!/usr/bin/env python3
"""#205 study plumbing: one row per (tag, pair) from the raw bench + iso_quality outputs.

Columns: position over the WHOLE chart from the frozen per-sample table (.rec.tsv, direction 1 =
hidden rung -> reconstruction, direction 0 = reconstruction -> hidden rung), smoothness on the tag's
frozen crop (.plot, scored with `iso_quality --chart <cell> --holdout <L>`, i.e. #198 turns with the
#199 derived near-of-a-source-break excuse), and the solver diagnostics of the holdout solve.

Usage: summ.py <tag-dir> [<tag-dir> ...]   -> TSV on stdout
"""
import os
import subprocess
import sys

ROOT = subprocess.check_output(["git", "rev-parse", "--show-toplevel"], text=True).strip()
DATA = os.path.join(ROOT, "data-local/crossband_typed_194")
ISO = os.path.join(ROOT, "build/release/iso_quality")


def quantile(vals, q):
    s = sorted(vals)
    if not s:
        return float("nan")
    return s[min(len(s) - 1, int(round(q * (len(s) - 1))))]


def position(path):
    out = {}
    for direction in (0, 1):
        vals = []
        with open(path) as fh:
            head = fh.readline().rstrip("\n").split("\t")
            idx = {k: i for i, k in enumerate(head)}
            for line in fh:
                p = line.rstrip("\n").split("\t")
                if len(p) < len(head) or int(float(p[idx["dir"]])) != direction:
                    continue
                vals.append(abs(float(p[idx["dev"]])))
        out[direction] = (len(vals), sum(vals) / len(vals) if vals else float("nan"),
                          quantile(vals, 0.95), max(vals) if vals else float("nan"))
    return out


def smoothness(plot, chart, level):
    """#198+#199 RECON row of one plot crop. `iso_quality` picks its header from the break-field context
    but prints a wide (no-field) row whenever the sample carries no breaks — including an empty sample —
    so the field columns are read only when the row length matches the header (side finding, LEDGER)."""
    run = subprocess.run([ISO, "--chart", os.path.join(DATA, chart + ".chart"), "--holdout", level, plot],
                         capture_output=True, text=True)
    out = {"segs": -1, "maxTurn10": float("nan"), "spikes50": -1, "unexc50": -1, "maxUnexc10": float("nan"),
           "gate": "?"}
    header = None
    for line in run.stdout.splitlines():
        parts = line.split()
        if not parts:
            continue
        if parts[0] == "file" and "gate" in parts:
            header = parts
            continue
        if header is None or not parts[0].endswith(".plot") or parts[1] != "RECON":
            continue
        out["gate"] = parts[-1]
        out["segs"] = int(parts[2])
        out["maxTurn10"] = float(parts[4]) if len(parts) > 4 else float("nan")
        if len(parts) == len(header):  # field row: maxTurn10 spikes50 unexc50 maxUnexc10
            out["spikes50"] = int(parts[5])
            out["unexc50"] = int(parts[6])
            out["maxUnexc10"] = float(parts[7])
    return out


def diag(path):
    """Second (holdout) solve of the log: L_t, median edge, free nodes, true PCG residual, nonP1 share."""
    hits = []
    with open(path) as fh:
        for line in fh:
            if line.startswith("DIAG tension L_t="):
                hits.append(("lt", float(line.split("L_t=")[1].split()[0]),
                             float(line.split("medianEdgeM=")[1].split()[0])))
            elif line.startswith("DIAG pcg iters="):
                parts = line.split()
                hits.append(("pcg", int(parts[3].split("=")[1]), float(parts[5].split("=")[1])))
            elif line.startswith("DIAG final audit:"):
                p = line.split()
                hits.append(("audit", int(p[3].split("=")[1]), int(p[6])))
    lt = [h for h in hits if h[0] == "lt"]
    pcg = [h for h in hits if h[0] == "pcg"]
    audit = [h for h in hits if h[0] == "audit"]
    return {
        "L_t": lt[-1][1] if lt else float("nan"),
        "medianEdge": lt[-1][2] if lt else float("nan"),
        "free": pcg[-1][1] if pcg else -1,
        "rNb": pcg[-1][2] if pcg else float("nan"),
        "nonP1": audit[-1][1] if audit else -1,
        "audit_of": audit[-1][2] if audit else -1,
    }


def level_of(plot):
    with open(plot) as fh:
        for tok in fh.readline().split():
            if tok.startswith("holdout="):
                return tok.split("=")[1]
    raise SystemExit("no holdout= in " + plot)


def main(dirs):
    cols = ["tag", "pair", "segs", "n1", "d1_mean", "d1_p95", "d1_max", "d0_mean", "d0_p95", "d0_max",
            "maxTurn10", "spikes50", "unexc50", "maxUnexc10", "gate", "L_t", "medianEdge", "free", "rNb", "nonP1"]
    print("\t".join(cols))
    for d in dirs:
        tag = os.path.basename(d.rstrip("/"))
        for name in sorted(os.listdir(d)):
            if not name.endswith(".rec.tsv"):
                continue
            parts = name.split("__")  # <tag>__<coarse>__<truth>.rec.tsv
            pair = parts[1] + "__" + parts[2].replace(".rec.tsv", "")
            chart = parts[1]
            rec = os.path.join(d, name)
            plot = rec.replace(".rec.tsv", ".plot")
            log = rec.replace(".rec.tsv", ".log")
            pos = position(rec)
            sm = smoothness(plot, chart, level_of(plot))
            dg = diag(log)
            row = [tag, pair, str(sm["segs"]), str(pos[1][0]), f"{pos[1][1]:.1f}", f"{pos[1][2]:.1f}",
                   f"{pos[1][3]:.1f}", f"{pos[0][1]:.1f}", f"{pos[0][2]:.1f}", f"{pos[0][3]:.1f}",
                   f"{sm['maxTurn10']:.2f}", str(sm["spikes50"]), str(sm["unexc50"]), f"{sm['maxUnexc10']:.2f}",
                   sm["gate"], f"{dg['L_t']:.1f}", f"{dg['medianEdge']:.1f}", str(dg["free"]),
                   f"{dg['rNb']:.2e}", str(dg["nonP1"])]
            print("\t".join(row))


if __name__ == "__main__":
    main(sys.argv[1:])
