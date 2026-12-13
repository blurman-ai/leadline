#!/usr/bin/env python3
"""Zone B experiments: per config, dir-1 deviation in B, signed cross, inserted nodes in the shoulder
(s in (300, 700) of sections s40/s60, i.e. between the 50 m rung and the truth 100 m position) and the
100 m crossing on each section (full-chart truth: s40=520, s60=599)."""
import csv, math, os, subprocess, sys
os.chdir("/home/localadm/projects/leadline/.worktrees/night-hinge")
D = "data-local/crossband_typed"
SEC = {"s40": (35035, 41430, 36622, 41498), "s60": (34926, 41635, 36624, 41530)}
def ext(a, b, c, d):
    L = math.hypot(c - a, d - b); ux, uy = (c - a) / L, (d - b) / L
    return [a - 300 * ux, b - 300 * uy, c + 300 * ux, d + 300 * uy]
def run(name, flags, variant="canonical"):
    res = {}
    for sn, seg in SEC.items():
        out = f"diag/zoneB/x.{sn}.tsv"; rec = "diag/zoneB/x.hr.tsv"
        cmd = ["setarch", "-R", "./build/release/crossband_bench", "--coarse", f"{D}/GR4APP12.chart", "--truth", f"{D}/GR5V6K03.chart",
               "--variant", variant, "--densify-max-depth", "0", "--holdout", "0", "--holdout-records", rec,
               "--section"] + [str(v) for v in ext(*seg)] + ["diag/zoneB/x.full.tsv", "--holdout-section", out] + flags
        r = subprocess.run(["bash", "-c", 'ulimit -v 3072000; exec "$@"', "x"] + cmd, capture_output=True, text=True)
        if r.returncode: print(name, "rc", r.returncode, r.stderr[-300:]); return
        R = list(csv.DictReader(open(out), delimiter="\t"))
        ins = {(r[f"c{i}_ins"], round(float(r[f"c{i}_z"]), 2), round(float(r[f"c{i}_d"]) - float(r["s"]), 0)) for r in R
               if 300 < float(r["s"]) < 700 for i in range(3) if r[f"c{i}_ins"] == "1"}
        cr = [round(float(a["s"]) + (100 - float(a["z"])) / (float(b["z"]) - float(a["z"])) * (float(b["s"]) - float(a["s"])))
              for a, b in zip(R, R[1:]) if (float(a["z"]) - 100) * (float(b["z"]) - 100) < 0]
        def zat(t): return round(float(min(R, key=lambda r: abs(float(r["s"]) - t))["z"]), 1)
        res[sn] = (len({(i[1]) for i in ins}), cr, [zat(t) for t in (400, 500, 600, 700)])
    B = [r for r in csv.DictReader(open(rec), delimiter="\t") if r["dir"] == "1" and r["bracketed"] == "1"
         and 35000 <= float(r["x"]) < 36000 and 41000 <= float(r["y"]) < 42000]
    dev = sum(float(r["dev"]) for r in B) / len(B); cr = sum(float(r["cross"]) for r in B) / len(B)
    print(f"{name:28} B dev={dev:6.1f} cross={cr:6.1f} | " + " | ".join(
        f"{sn}: shoulder_nodes={v[0]} z100_at={v[1]} z(400..700)={v[2]}" for sn, v in res.items()), flush=True)
CONF = [l.split("|") for l in sys.argv[1:]]
for c in CONF:
    run(c[0].strip(), c[1].split() if len(c) > 1 else [], c[2].strip() if len(c) > 2 else "canonical")
