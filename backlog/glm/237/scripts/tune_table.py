#!/usr/bin/env python3
"""#237 per-chart tune table from scorer JSONs."""
import json
from pathlib import Path
R = Path(__file__).resolve().parent.parent
runs = [("final", "S236/orch/axis_eval_rA_final_tune.json"), ("deep0", "S236/orch/axis_eval_deep0_tune.json"),
        ("R1", "S237/orch/axis_eval_R1_tune.json"), ("R2", "S237/orch/axis_eval_R2_tune.json")]
D = {n: json.load(open(R / p))["tune"] for n, p in runs}
f = lambda v: "-" if v is None else "%.2f" % v
print("| chart | " + " | ".join(f"{n} cells / axes / P / R / no-label" for n, _ in runs) + " |")
print("|---|" + "---|" * len(runs))
for k in sorted(k for k in D["R2"] if not k.startswith("_")):
    cells = []
    for n, _ in runs:
        d = D[n][k]
        cells.append(f"{d['n_pred_channel']} / {d['n_axes']} / {f(d['precision'])} / {f(d['recall'])} / {d['no_label_DRGARE_pred']}")
    print(f"| {k} | " + " | ".join(cells) + " |")
print("runtime s:", {n: round(sum(D[n][k]["seconds"] for k in D[n] if not k.startswith("_"))) for n, _ in runs})
