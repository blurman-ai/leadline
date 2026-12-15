#!/usr/bin/env python3
"""#217 summary: audit census tables + source-chart local regime features + separability.

Reads backlog/glm/217/audit_raw.txt (written by run_audit.sh), writes tables.md.
No hidden/truth data is read; every feature is derived from the source chart + product P1 mesh.
"""
import collections
import math
import os
import statistics

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
RAW = os.path.join(ROOT, "backlog/glm/217/audit_raw.txt")
OUT = os.path.join(ROOT, "backlog/glm/217/tables.md")

SAMPLE_COLS = [
    "tag", "chart", "zone", "face", "wx", "wy", "z", "wM", "steep", "bendLo", "bendHi",
    "parallel", "dLo", "dHi", "sndN", "sndDensity", "sndNN", "sndPlaneRms", "p1ChordDev",
    "dWall", "dLand", "mCorrCh", "mNetCh", "mChainCh", "mFloodCh", "mChannel", "chainAxis",
    "directLabel", "fusionLabel",
]


def ramp(x, a, b):
    """C1 smoothstep membership: 0 at <=a, 1 at >=b."""
    if not math.isfinite(x):
        return 0.5
    if x <= a:
        return 0.0
    if x >= b:
        return 1.0
    t = (x - a) / (b - a)
    return t * t * (3.0 - 2.0 * t)


def channel_score(r):
    return max(0.0, min(1.0, 0.7 * r["mChainCh"] + 0.6 * r["mNetCh"] + 0.15 * r["mCorrCh"]))


def memberships(r):
    """Soft local regime weights in [0,1], normalized to a partition of unity.

    All inputs are source-chart-only (strip geometry, contour parallelism, sounding density/planarity,
    P1 contour-chord deviation, #142/#143 weighted channel witness). Thresholds are fixed geometric
    scales, not fitted to any hidden rung. On real charts the #143 corridor/flood witnesses fire
    broadly (see tables section 1), so the channel score here weights the strong #142 chain witness
    and the #108 network above the weak corridor vote; flood-flat alone is not Channel evidence.
    """
    w = r["wM"] if math.isfinite(r["wM"]) and r["wM"] >= 0 else 0.0
    st = r["steep"] if math.isfinite(r["steep"]) and r["steep"] >= 0 else 0.0
    par = r["parallel"] if math.isfinite(r["parallel"]) else 90.0
    dens = r["sndDensity"] if math.isfinite(r["sndDensity"]) else 0.0
    pl = r["sndPlaneRms"]
    pdev = r["p1ChordDev"] if math.isfinite(r["p1ChordDev"]) else 0.0
    mc = channel_score(r)

    wide = ramp(w, 800.0, 3000.0)
    low_slope = 1.0 - ramp(st, 0.004, 0.02)
    dens_r = ramp(dens, 0.5, 2.0)
    flat_snd = 0.5 if not math.isfinite(pl) else 1.0 - ramp(pl, 1.0, 6.0)
    relief = ramp(st, 0.0015, 0.01)
    curved_r = ramp(par, 3.0, 9.0)
    shape = ramp(pdev, 0.8, 3.0)
    comb = max(shape, 0.8 * curved_r)
    non_ch = 1.0 - mc

    shelf = non_ch * wide * low_slope * (0.2 + 0.8 * dens_r) * flat_snd
    curved = non_ch * comb * relief * max(0.0, 1.0 - wide * low_slope)
    linear = non_ch * (1.0 - comb) * relief * max(0.0, 1.0 - 0.8 * shelf)
    raw = [shelf, linear, curved, mc]
    s = sum(raw)
    if s <= 1e-9:
        return (0.0, 0.0, 0.0, 0.0)
    return tuple(v / s for v in raw)


def quant(vals, q):
    vals = sorted(v for v in vals if math.isfinite(v))
    if not vals:
        return float("nan")
    return vals[min(len(vals) - 1, int(round(q * (len(vals) - 1))))]


def fmt(v, nd=2):
    return "nan" if not math.isfinite(v) else f"{v:.{nd}f}"


def parse():
    audits = collections.defaultdict(dict)
    samples = []
    for line in open(RAW):
        if line.startswith("CHART\t"):
            p = line.rstrip("\n").split("\t")
            audits[p[1]]["CHART"] = dict(x.split("=") for x in p[2:])
        elif line.startswith("AUDIT\t"):
            p = line.rstrip("\n").split("\t")
            audits[p[1]][p[2]] = dict(x.split("=") for x in p[3:])
        elif line.startswith("ZONE\t"):
            pass
        elif line.startswith("SAMPLE\t"):
            p = line.rstrip("\n").split("\t")
            d = dict(zip(SAMPLE_COLS, p))
            for k in SAMPLE_COLS:
                if k in ("tag", "chart", "zone", "directLabel", "fusionLabel"):
                    continue
                try:
                    d[k] = float(d[k])
                except ValueError:
                    d[k] = float("nan")
            samples.append(d)
    return audits, samples


def audit_table(audits, order):
    lines = []
    lines.append("## 1. Audit of existing classifiers (#142/#143) on the frozen charts")
    lines.append("")
    lines.append("Counts are faces unless marked; `corrCh>0` = faces where the multi-scale corridor witness "
                 "(`probes 1/1.5/2.0`) gave any Channel vote; `chain` = #142 pocket seeding + greedy chaining at "
                 "win knobs (H=200, rimTol=2, minCut=1, step=50).")
    lines.append("")
    lines.append("| chart | faces | classifyAll Ch / Ri | corrCh>0 | network paths ch/ri | network faces ch/ri | "
                 "skel raw / flats | pockets / seedPass / chains / crossed | fusionBest Ch | changed vs classifyAll |")
    lines.append("|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|")
    for name in order:
        a = audits[name]
        c = a.get("CHART", {})
        ls = a.get("classifyAll", {})
        veto = a.get("channelVeto", {})
        net = a.get("network", {})
        sk = a.get("skeleton", {})
        fl = a.get("floodFlat", {})
        ch = a.get("chain", {})
        fb = a.get("fusionBest", {})
        lines.append(
            f"| {name} | {c.get('faces','?')} | {ls.get('Channel','?')} / {ls.get('Ridge','?')} | "
            f"{veto.get('corridorChannelNonzero','?')} | {net.get('channelPaths','?')}/{net.get('ridgePaths','?')} | "
            f"{net.get('channelFaces','?')}/{net.get('ridgeFaces','?')} | {sk.get('rawSegs','?')} / "
            f"{sk.get('flatsRaw','?')} | {ch.get('pockets','?')} / {ch.get('seedPass','?')} / {ch.get('chains','?')} / "
            f"{ch.get('crossedFaces','?')} | {fb.get('Channel','?')} | {fb.get('changedVsClassifyAll','?')} |"
        )
    lines.append("")
    lines.append("`pocketsGE2` / `pitFaces` from the flood-flat witness and `maxLenM` of chains are in the raw "
                 "`AUDIT` lines in `audit_raw.txt`.")
    lines.append("")
    return lines


def zone_selector(name):
    table = {
        "JP44 shelf (10 m)": lambda r: r["chart"] == "JP44MONC",
        "trench_80 linear slope": lambda r: r["chart"] == "trench_80",
        "GR4 bend (hidden 100 m)": lambda r: r["chart"] == "GR4APP12",
        "GR3 basin": lambda r: r["chart"] == "GR3CFQQK",
        "v2 channel zone": lambda r: r["chart"] == "v2",
        "v2 channel-positive": lambda r: r["chart"] == "v2" and channel_score(r) > 0.15,
        "v1 whole": lambda r: r["chart"] == "v1",
        "v1 channel-positive": lambda r: r["chart"] == "v1" and channel_score(r) > 0.15,
        "US3EC08M whole": lambda r: r["chart"] == "US3EC08M",
        "US3EC08M channel-positive": lambda r: r["chart"] == "US3EC08M" and channel_score(r) > 0.15,
        "AU439145 whole": lambda r: r["chart"] == "AU439145",
        "NO3B1208 whole": lambda r: r["chart"] == "NO3B1208",
        "JP34NC8G whole": lambda r: r["chart"] == "JP34NC8G",
    }
    return table[name]


def feature_table(samples):
    names = list({
        "JP44 shelf (10 m)": 0,
    }.keys()) + [
        "trench_80 linear slope", "GR4 bend (hidden 100 m)", "GR3 basin",
        "v2 channel zone", "v2 channel-positive", "v1 whole",
        "v1 channel-positive", "US3EC08M whole", "US3EC08M channel-positive",
        "AU439145 whole", "NO3B1208 whole", "JP34NC8G whole",
    ]
    lines = ["## 2. Source-chart local regime features by control zone (p50 / p90)", ""]
    lines.append("All columns are source-chart-only (no held-out truth): `w` = nearest-point distance between "
                 "the bracketing contour rungs; `steep` = Δz/w; `parallel` = angle between smoothed axial tangents "
                 "of the two bracketing contours; `sndDensity` = cartographic soundings/km² in R=1 km; "
                 "`sndPlaneRms` = RMS residual of their best-fit plane; `p1ChordDev` = |P1 depth − linear contour "
                 "chord|; `dWall` = distance to nearest wall/coast segment; `mChannel` = #143 best-cell Channel "
                 "membership (sum-rule raw score / 4).")
    lines.append("")
    lines.append("| zone / population | n | w p50/p90 (m) | steep p50/p90 | parallel p50/p90 (°) | snd/km² p50/p90 | "
                 "sndPlaneRms p50/p90 (m) | p1ChordDev p50/p90 (m) | dWall p50/p90 (m) | mChannel p50/p90 |")
    lines.append("|---|---:|---|---:|---|---:|---|---|---|---|")
    all_rows = {}
    for name in names:
        rs = [r for r in samples if zone_selector(name)(r)]
        all_rows[name] = rs
        if not rs:
            continue
        def pair(k, nd=2):
            return f"{fmt(quant([r[k] for r in rs], 0.5), nd)} / {fmt(quant([r[k] for r in rs], 0.9), nd)}"
        lines.append(f"| {name} | {len(rs)} | {pair('wM', 1)} | {pair('steep', 4)} | {pair('parallel', 1)} | "
                     f"{pair('sndDensity', 2)} | {pair('sndPlaneRms', 2)} | {pair('p1ChordDev', 2)} | "
                     f"{pair('dWall', 0)} | {pair('mChannel', 3)} |")
    lines.append("")
    return lines, all_rows


def regime_table(all_rows):
    names = ["shelf", "linear", "curved", "channel"]
    lines = ["## 3. Soft regime separability (source-chart-only features, no answer)", ""]
    lines.append("Regime weights are C1-continuous ramps normalized to a partition of unity "
                 "(`summarize.py`; fixed geometric scales: w 0.8–3 km, steep 0.4–2 %, parallel 3–9°, "
                 "sounding density 0.5–2 /km², plane RMS 1–6 m, P1 chord deviation 0.8–3 m, channel score "
                 "`clamp(0.7*m_chain+0.6*m_network+0.15*m_corridor,0,1)`). Entry = fraction of rows whose "
                 "argmax is that regime.")
    lines.append("")
    lines.append("| zone / population | n | shelf | linear | curved | channel |")
    lines.append("|---|---:|---:|---:|---:|---:|")
    for name, rs in all_rows.items():
        if not rs:
            continue
        wins = collections.Counter()
        for r in rs:
            mem = memberships(r)
            wins[names[max(range(4), key=lambda i: mem[i])]] += 1
        n = len(rs)
        lines.append(f"| {name} | {n} | " +
                     " | ".join(f"{wins[k]/n:.0%}" for k in names) + " |")
    lines.append("")
    return lines


def main():
    audits, samples = parse()
    order = ["AU439145", "GR3CFQQK", "GR4APP12", "JP34NC8G", "JP44MONC", "NO3B1208",
             "US3EC08M", "trench_80", "v1", "v2"]
    lines = ["# #217 measured tables", "",
             "Raw: `backlog/glm/217/audit_raw.txt` (per-chart files under `raw/`). Deterministic. "
             "Population labels are explicit; no hidden/truth data enters the features.", ""]
    lines += audit_table(audits, order)
    ft, all_rows = feature_table(samples)
    lines += ft
    lines += regime_table(all_rows)
    with open(OUT, "w") as fh:
        fh.write("\n".join(lines) + "\n")
    print("wrote", OUT)


if __name__ == "__main__":
    main()
