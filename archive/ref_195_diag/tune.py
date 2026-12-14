#!/usr/bin/env python3
"""Local parameter tuning on the hidden-isobath bench (same chart: one rung hidden, surface rebuilt,
reconstructed isobath vs the hidden one). Objective = mean deviation (m) of bracketed samples of both
directions inside a zone window. Coordinate descent over solve + scheduler parameters, sequential runs,
cache of every evaluation. Also records the other zone and the chart-wide recon/ref means (transfer check)."""
import csv, json, os, re, subprocess, sys, time
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
os.chdir(ROOT)
CHART, TRUTH = sys.argv[1], sys.argv[2]
ZONES = {k: tuple(map(float, v.split(","))) for k, v in (z.split("=") for z in sys.argv[3].split(";"))}
ORDER = sys.argv[4].split(",")  # zones to optimize, in order
TAG = sys.argv[5]
CACHE = f"diag/tune/{TAG}.cache.json"
LOG = f"diag/tune/{TAG}.log"
cache = json.load(open(CACHE)) if os.path.exists(CACHE) else {}
DEFAULT = dict(fc=4.0, tscale=2.5, power="adaptive", aniso=1.0, curv=-0.5, navier=1, closed=4.0, bank=0.0,
               thalweg=0.0, budget=4096, profile=1, warp=0, twidth=0.10, swidth=0.15)
GRID = dict(fc=[0, 1, 2, 4, 8, 16], tscale=[0.5, 1, 2.5, 5, 10], power=["adaptive", 1.0, 1.2, 1.4, 1.7, 2.0],
            aniso=[0, 0.5, 1, 2, 3], curv=[-1, -0.5, 0, 0.5, 1], navier=[0, 1], closed=[0, 4, 8], bank=[0, 0.5, 1, 2],
            thalweg=[0, 0.5, 1, 2], budget=[1024, 2048, 4096, 8192, 16384], profile=[0, 1], warp=[0, 1],
            twidth=[0.05, 0.10, 0.2], swidth=[0.05, 0.10, 0.15, 0.3])
def flags(p):
    f = ["--tension-fc-normal", str(p["fc"]), "--tension-scale", str(p["tscale"]), "--tension-aniso", str(p["aniso"]),
         "--tension-curv-gain", str(p["curv"]), "--tension-closed-contour", str(p["closed"]), "--tension-bank", str(p["bank"]),
         "--tension-thalweg", str(p["thalweg"]), "--sched-budget", str(p["budget"]), "--sched-width", str(p["twidth"]),
         "--sched-spacing-width", str(p["swidth"])]
    f += ["--tension-adaptive-power"] if p["power"] == "adaptive" else ["--no-tension-adaptive-power", "--tension-power", str(p["power"])]
    f += ["--tension-navier-contours"] if p["navier"] else ["--no-tension-navier-contours"]
    f += ["--sched-profile"] if p["profile"] else ["--no-sched-profile"]
    if p["warp"]: f += ["--sched-profile-warp"]
    return f
def key(p): return json.dumps(p, sort_keys=True)
def evaluate(p):
    k = key(p)
    if k in cache: return cache[k]
    rec = f"diag/tune/{TAG}.tmp.tsv"
    cmd = ["setarch", "-R", "./build/release/crossband_bench", "--coarse", f"data-local/crossband_typed/{CHART}.chart",
           "--truth", f"data-local/crossband_typed/{TRUTH}.chart", "--variant", "canonical", "--densify-max-depth", "0",
           "--holdout", "0", "--holdout-records", rec] + flags(p)
    t0 = time.time()
    r = subprocess.run(["bash", "-c", "ulimit -v 3072000; exec \"$@\"", "x"] + cmd, capture_output=True, text=True)
    out = {"rc": r.returncode, "wall": round(time.time() - t0, 1)}
    m = re.search(r"recon_br_mean=([0-9.]+).*ref_br_mean=([0-9.]+)", r.stderr)
    if m: out["recon"], out["ref"] = float(m.group(1)), float(m.group(2))
    if r.returncode == 0 and os.path.exists(rec):
        acc = {z: [0, 0.0] for z in ZONES}
        for row in csv.DictReader(open(rec), delimiter="\t"):
            if row["bracketed"] != "1": continue
            x, y = float(row["x"]), float(row["y"])
            for z, (x0, y0, x1, y1) in ZONES.items():
                if x0 <= x < x1 and y0 <= y < y1: acc[z][0] += 1; acc[z][1] += float(row["dev"])
        for z, (n, s) in acc.items(): out[z] = round(s / n, 2) if n else None
        out.update({f"n_{z}": acc[z][0] for z in ZONES})
        os.remove(rec)
    cache[k] = out
    json.dump(cache, open(CACHE, "w"))
    with open(LOG, "a") as lg: lg.write(f"{json.dumps(out)} {k}\n")
    return out
def obj(res, z): return res.get(z) if res.get(z) is not None else 1e9
for zone in ORDER:
    best = dict(DEFAULT); bres = evaluate(best)
    with open(LOG, "a") as lg: lg.write(f"=== optimize {zone}: start {obj(bres, zone)}\n")
    for sweep in range(3):
        improved = False
        for name, vals in GRID.items():
            for v in vals:
                if v == best[name]: continue
                cand = dict(best); cand[name] = v
                res = evaluate(cand)
                if obj(res, zone) < obj(bres, zone) - 0.05:
                    best, bres, improved = cand, res, True
            with open(LOG, "a") as lg: lg.write(f"--- {zone} sweep {sweep} after {name}: {obj(bres, zone)} {key(best)}\n")
        if not improved: break
    with open(LOG, "a") as lg: lg.write(f"=== BEST {zone}: {json.dumps(bres)} {key(best)}\n")
