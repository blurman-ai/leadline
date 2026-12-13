#!/usr/bin/env python3
"""#195 hidden-isobath tuning across charts.
Measure: every dir-1 sample (positions fixed on the hidden rung, identical for every config), deviation capped at 2 km.
Train zones: per chart, 1x1 km windows (>=30 pts) at base-deviation ranks 0, 5%, 25%, 50%.
Held-out: every other dir-1 sample of the hidden rung (outside train windows), per chart.
Objective = geometric mean over train zones of zone_mean / base_zone_mean (base = current canonical
defaults, so km-scale zones do not dominate). Held-out reported the same way per chart. Naive is only a tripwire.
Modes: zones | ablate | tune."""
import csv, json, math, os, subprocess, sys, time
from collections import defaultdict
os.chdir(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
PAIRS = ["GR4APP12__GR5V6K03", "JP34NC8G__JP54NC8J", "JP44MONC__JP54MONC", "GR3CFQQK__GR5QQK08"]
W = 1000.0
CAP = 2000.0  # every hidden-rung sample counts (positions are config-independent); deviation capped
T = "diag/tune/multi"
os.makedirs(T, exist_ok=True)
DEFAULT = dict(fc=4.0, tscale=2.5, power="adaptive", aniso=1.0, curv=-0.5, navier=1, closed=4.0, bank=0.0,
               thalweg=0.0, budget=4096, profile=1, warp=0, twidth=0.10, swidth=0.15)
BESTA = dict(DEFAULT, fc=1, tscale=10, power=1.7, aniso=0, curv=-1, closed=8, thalweg=1, budget=16384, profile=0, swidth=0.05)
GRID = dict(fc=[0, 1, 2, 4, 8], tscale=[1, 2.5, 5, 10, 20], power=["adaptive", 1.0, 1.2, 1.4, 1.7, 2.0],
            aniso=[0, 0.5, 1, 2, 3], curv=[-1, -0.5, 0, 0.5], closed=[0, 4, 8], thalweg=[0, 1, 2],
            budget=[2048, 4096, 8192, 16384, 32768], profile=[0, 1], twidth=[0.05, 0.10, 0.2], swidth=[0.05, 0.10, 0.15, 0.3])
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
def run(pair, extra, rec):
    c, t = pair.split("__")
    cmd = ["setarch", "-R", "./build/release/crossband_bench", "--coarse", f"data-local/crossband_typed/{c}.chart",
           "--truth", f"data-local/crossband_typed/{t}.chart", "--densify-max-depth", "0", "--holdout", "0",
           "--holdout-records", rec] + extra
    r = subprocess.run(["bash", "-c", 'ulimit -v 3072000; exec "$@"', "x"] + cmd, capture_output=True, text=True)
    if r.returncode != 0: return None
    pts = [(float(w["x"]), float(w["y"]), min(CAP, float(w["dev"]))) for w in csv.DictReader(open(rec), delimiter="\t")
           if w["dir"] == "1"]
    os.remove(rec)
    return pts
def key(x, y): return (int(x // W), int(y // W))
def measure(ptsByPair, zones):
    out = {}
    for pair, pts in ptsByPair.items():
        if pts is None: out[pair] = None; continue
        zs = defaultdict(list); held = []
        tz = {tuple(z) for z in zones[pair]}
        for x, y, d in pts:
            k = key(x, y)
            (zs[k] if k in tz else held).append(d)
        out[pair] = {"zones": {f"{k[0]},{k[1]}": sum(v) / len(v) for k, v in zs.items()},
                     "held": sum(held) / len(held), "all": sum(p[2] for p in pts) / len(pts), "n": len(pts)}
    return out
def evaluate(p, zones, cache, tag):
    k = json.dumps(p, sort_keys=True)
    if k in cache: return cache[k]
    t0 = time.time()
    m = measure({pr: run(pr, ["--variant", "canonical"] + flags(p), f"{T}/{tag}.tmp.tsv") for pr in PAIRS}, zones)
    m["wall"] = round(time.time() - t0, 1)
    cache[k] = m
    json.dump(cache, open(f"{T}/{tag}.cache.json", "w"))
    return m
def score(m, base):
    if any(m[pr] is None for pr in PAIRS): return 1e9, 1e9, {}
    lt = [math.log(m[pr]["zones"][z] / base[pr]["zones"][z]) for pr in PAIRS for z in base[pr]["zones"]]
    lh = {pr: m[pr]["held"] / base[pr]["held"] for pr in PAIRS}
    return math.exp(sum(lt) / len(lt)), math.exp(sum(math.log(v) for v in lh.values()) / len(lh)), lh
def line(name, m, base):
    tr, he, lh = score(m, base)
    return f"{name:34} train={tr:.3f} held={he:.3f} " + " ".join(f"{pr[:4]}:held={m[pr]['held']:.1f}({lh[pr]:.3f}) all={m[pr]['all']:.1f}" for pr in PAIRS)
mode = sys.argv[1]
if mode == "zones":
    zones, desc = {}, []
    for pr in PAIRS:
        pts = run(pr, ["--variant", "canonical"], f"{T}/z.tmp.tsv")
        w = defaultdict(list)
        for x, y, d in pts: w[key(x, y)].append(d)
        ranked = sorted([(sum(v) / len(v), k) for k, v in w.items() if len(v) >= 30], reverse=True)
        pick = [ranked[min(len(ranked) - 1, int(f * len(ranked)))] for f in (0.0, 0.05, 0.25, 0.5)]
        zones[pr] = [list(k) for _, k in pick]
        desc += [f"{pr} {k[0]*W:.0f},{k[1]*W:.0f} base={m:.1f}" for m, k in pick]
    json.dump(zones, open(f"{T}/zones.json", "w"))
    print("\n".join(desc))
    sys.exit()
zones = {pr: [tuple(z) for z in v] for pr, v in json.load(open(f"{T}/zones.json")).items()}
cache = json.load(open(f"{T}/{mode}.cache.json")) if os.path.exists(f"{T}/{mode}.cache.json") else {}
log = open(f"{T}/{mode}.log", "a")
def say(s): print(s, flush=True); log.write(s + "\n"); log.flush()
base = evaluate(DEFAULT, zones, cache, mode)
naive = measure({pr: run(pr, ["--variant", "naive"], f"{T}/{mode}.tmp.tsv") for pr in PAIRS}, zones)
say(line("base (defaults)", base, base)); say(line("naive (tripwire)", naive, base))
if mode == "ablate":
    say(line("bestA (GR4 zone A)", evaluate(BESTA, zones, cache, mode), base))
    for n in BESTA:
        if BESTA[n] != DEFAULT[n]:
            say(line(f"bestA minus {n} (={DEFAULT[n]})", evaluate(dict(BESTA, **{n: DEFAULT[n]}), zones, cache, mode), base))
    for n in BESTA:
        if BESTA[n] != DEFAULT[n]:
            say(line(f"defaults plus {n}={BESTA[n]}", evaluate(dict(DEFAULT, **{n: BESTA[n]}), zones, cache, mode), base))
elif mode == "tune":
    best = dict(DEFAULT); bs = score(base, base)[0]
    for sweep in range(2):
        improved = False
        for n, vals in GRID.items():
            for v in vals:
                if v == best[n]: continue
                c = dict(best, **{n: v}); m = evaluate(c, zones, cache, mode); s = score(m, base)[0]
                if s < bs - 0.002: best, bs, improved = c, s, True
            say(f"sweep {sweep} after {n}: " + line(json.dumps({k: v for k, v in best.items() if v != DEFAULT[k]}), evaluate(best, zones, cache, mode), base))
        if not improved: break
    say("BEST " + json.dumps(best, sort_keys=True))
    say(line("BEST", evaluate(best, zones, cache, mode), base))
