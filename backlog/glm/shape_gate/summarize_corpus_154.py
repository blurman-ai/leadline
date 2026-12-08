#!/usr/bin/env python3
"""#154 two-axis corpus summary: shape quality first, depth RMSE as a guard.

Input  — backlog/glm/shape_gate/corpus154/<pair>.<variant>.txt   (crossband_bench stderr)
         backlog/glm/shape_gate/corpus154/<pair>.<variant>.records.tsv (per-truth-sounding rows)
Output — markdown tables on stdout (default) or one TSV row per cell with --tsv.

Shape axis (objective): the hidden-isobath hold-out bench — one charted rung is removed from the coarse
chart, the variant surface is rebuilt on the thinned chart, the hidden rung is reconstructed through
it and compared in world metres; plus the isobath-eye (mean turning angle, components, tiny islands) of
the reconstruction at that rung and at the Band-5 levels absent from the coarse ladder; plus the
flat-face census.
Guard axis: Band-5 SOUNDG RMSE, reported whole-chart and matched to the variants' insertions: each
pair's naive and variant records are joined sample by sample, so affected / untouched strata are
exactly the same soundings on both sides. A pair whose RMSE ratio is exactly 1.0000 is labelled
probe-blind (the surface did not move at a measured sounding), not evidence.
"""
import argparse
import glob
import gzip
import math
import os
import re
import sys

DEFAULT_VARIANTS = ["naive", "sched", "coarseonly", "earsonly", "guardoff", "strip"]
DEFAULT_PAIR_ORDER = [
    "JP34NC8G__JP54NC8H", "JP34NC8G__JP54NC8J",
    "GR3CFQQK__GR5QQK01", "GR3CFQQK__GR5QQK08",
    "GR4APP12__GR5V6K02", "GR4APP12__GR5V6K03",
    "NO3B1208__NO5D1211", "NO3B1208__NO5D1311", "NO3B1208__NO5E1209",
    "AU439145__AU5CPT01", "AU439145__AU5HAS01", "AU439145__AU5HIN01",
    "US3EC08M__US5BALAD", "US3EC08M__US5BALAE", "US3EC08M__US5BALAF",
]
AFFECTED_M = 150.0
BOOTSTRAP_REPLICAS = 10000
BOOTSTRAP_SEED = 16720261208


def kv(line):
    """key=value pairs of one XB line (values stay strings)."""
    return dict(re.findall(r"([A-Za-z_][A-Za-z0-9_]*)=([^\s|]+)", line))


def num(d, key, default=float("nan")):
    try:
        return float(d[key])
    except (KeyError, TypeError, ValueError):
        return default


def parse_log(path):
    """One cell's bench output -> flat dict of the numbers the tables need."""
    cell = {
        "shape_mean": math.nan, "shape_p95": math.nan, "shape_ref": math.nan,
        "shape_turn": math.nan, "shape_ref_turn": math.nan, "shape_comps": math.nan,
        "shape_ref_comps": math.nan, "shape_steiner": math.nan, "holdout_level": math.nan,
        "shape_n": math.nan, "shape_na": "",
        "iso_turn": math.nan, "iso_truth_turn": math.nan, "iso_comps": math.nan,
        "iso_truth_comps": math.nan, "iso_tiny": math.nan, "iso_levels": 0,
        "iso_dev": math.nan, "iso_dev_rev": math.nan,
        "flat": math.nan, "faces": math.nan, "nodes": math.nan, "growth": math.nan,
        "rmse": math.nan, "mean_abs": math.nan, "snd_n": math.nan, "wall": math.nan, "rss": math.nan,
        "guard_aff_n": math.nan, "guard_aff_rmse": math.nan,
        "guard_un_n": math.nan, "guard_un_rmse": math.nan,
        "done": False, "absent_iso": math.nan,
    }
    if not os.path.exists(path):
        return cell
    turn_sum = turn_w = 0.0
    comps = 0
    truth_turn_sum = truth_w = 0.0
    truth_comps = 0
    tiny = 0
    dev_sum = dev_n = 0.0
    dev_rev_sum = dev_rev_n = 0.0
    with open(path, encoding="utf-8", errors="replace") as fh:
        for line in fh:
            if line.startswith("TIME "):
                d = kv(line)
                cell["wall"] = num(d, "wall")
                cell["rss"] = num(d, "rss")
                cell["done"] = True
            elif line.startswith("XB pair="):
                cell["absent_iso"] = num(kv(line), "absent_iso")
            elif line.startswith("XB surf "):
                d = kv(line)
                cell["nodes"] = num(d, "nodes")
                cell["growth"] = num(d, "growth")
            elif line.startswith("XB snd n="):
                d = kv(line)
                cell["snd_n"] = num(d, "n")
                cell["rmse"] = num(d, "rmse")
                cell["mean_abs"] = num(d, "mean_abs")
            elif line.startswith("XB flat "):
                d = kv(line)
                cell["flat"] = num(d, "faces")
                cell["faces"] = num(d, "total")
            elif line.startswith("XB guard "):
                d = kv(line)
                cell["guard_aff_n"] = num(d, "affected_n")
                cell["guard_aff_rmse"] = num(d, "affected_rmse")
                cell["guard_un_n"] = num(d, "unaffected_n")
                cell["guard_un_rmse"] = num(d, "unaffected_rmse")
            elif line.startswith("XB iso level="):
                d = kv(line)
                n = num(d, "recon_segs")
                turn_sum += num(d, "turn_deg") * n
                turn_w += n
                comps += int(num(d, "comps"))
                tiny += int(num(d, "tiny"))
                tn = num(d, "truth_segs")
                truth_turn_sum += num(d, "truth_turn_deg") * tn
                truth_w += tn
                truth_comps += int(num(d, "truth_comps"))
                cell["iso_levels"] += 1
            elif line.startswith("XB iso_dev"):
                d = kv(line)
                if "recon_to_truth" in d:
                    dev_sum += num(d, "mean") * num(d, "n")
                    dev_n += num(d, "n")
                elif "truth_to_recon" in d:
                    dev_rev_sum += num(d, "mean") * num(d, "n")
                    dev_rev_n += num(d, "n")
            elif line.startswith("XB holdout level="):
                d = kv(line)
                cell["holdout_level"] = num(d, "level")
                cell["shape_n"] = num(d, "recon_br_n")
                cell["shape_mean"] = num(d, "recon_br_mean")
                cell["shape_p95"] = num(d, "recon_br_p95")
                cell["shape_ref"] = num(d, "ref_br_mean")
                cell["shape_steiner"] = num(d, "steiner")
                if "not_applicable" in d:
                    cell["shape_na"] = d["not_applicable"]
            elif line.startswith("XB holdout_iso"):
                d = kv(line)
                cell["shape_turn"] = num(d, "turn_deg")
                cell["shape_comps"] = num(d, "comps")
                cell["shape_ref_turn"] = num(d, "ref_turn_deg")
                cell["shape_ref_comps"] = num(d, "ref_comps")
    if turn_w > 0:
        cell["iso_turn"] = turn_sum / turn_w
        cell["iso_comps"] = comps
        cell["iso_tiny"] = tiny
        cell["iso_truth_turn"] = truth_turn_sum / truth_w
        cell["iso_truth_comps"] = truth_comps
    if dev_n > 0:
        cell["iso_dev"] = dev_sum / dev_n
    if dev_rev_n > 0:
        cell["iso_dev_rev"] = dev_rev_sum / dev_rev_n
    return cell


def read_records(path):
    """wx,wy -> (err, dsteiner); both variants write the same coarse-world positions.

    The corpus stores them gzipped; a plain .tsv from a fresh run is read the same way.
    """
    out = {}
    opener = None
    if os.path.exists(path):
        opener = open
    elif os.path.exists(path + ".gz"):
        opener = gzip.open
        path = path + ".gz"
    if opener is None:
        return out
    with opener(path, "rt", encoding="utf-8") as fh:
        next(fh, None)
        for line in fh:
            f = line.split("\t")
            if len(f) < 9:
                continue
            try:
                out[(f[0], f[1])] = (float(f[4]), float(f[8]))
            except ValueError:
                continue
    return out


def geomean(values):
    vals = [v for v in values if v > 0 and math.isfinite(v)]
    if not vals:
        return math.nan
    return math.exp(sum(math.log(v) for v in vals) / len(vals))


def ratio(a, b):
    if not math.isfinite(a) or not math.isfinite(b) or b <= 0:
        return math.nan
    return a / b


def read_pair_file(path):
    """Frozen corpus file: one <coarse>__<truth> pair per line, # comments allowed."""
    pairs = []
    with open(path, encoding="utf-8") as fh:
        for line in fh:
            pair = line.strip()
            if pair and not pair.startswith("#"):
                if "__" not in pair:
                    raise ValueError(f"bad corpus pair line in {path}: {pair}")
                pairs.append(pair)
    if not pairs:
        raise ValueError(f"no corpus pairs in {path}")
    return pairs


def percentile(sorted_values, q):
    """Linear-interpolated percentile of an already sorted non-empty list."""
    pos = (len(sorted_values) - 1) * q
    lo = int(math.floor(pos))
    hi = int(math.ceil(pos))
    if lo == hi:
        return sorted_values[lo]
    frac = pos - lo
    return sorted_values[lo] * (1.0 - frac) + sorted_values[hi] * frac


def xorshift64(state):
    """One deterministic xorshift64 step, modulo 2^64."""
    state ^= (state << 13) & 0xFFFFFFFFFFFFFFFF
    state ^= state >> 7
    state ^= (state << 17) & 0xFFFFFFFFFFFFFFFF
    return state & 0xFFFFFFFFFFFFFFFF


def bootstrap_seed(seed):
    state = seed & 0xFFFFFFFFFFFFFFFF
    return state if state else 0x9E3779B97F4A7C15


def bootstrap_geomean_ci(values, replicas=BOOTSTRAP_REPLICAS, seed=BOOTSTRAP_SEED):
    """Deterministic percentile-bootstrap 95% CI for the geomean of per-chart ratios.

    The resampling unit is one chart. The tiny xorshift64 generator is written out here so the
    interval is byte-reproducible and does not depend on Python or platform RNG implementation details.
    """
    vals = [v for v in values if v > 0 and math.isfinite(v)]
    if not vals:
        return math.nan, math.nan
    state = bootstrap_seed(seed)
    n = len(vals)
    boot = []
    for _ in range(replicas):
        log_sum = 0.0
        for _chart in range(n):
            state = xorshift64(state)
            log_sum += math.log(vals[state % n])
        boot.append(math.exp(log_sum / n))
    boot.sort()
    return percentile(boot, 0.025), percentile(boot, 0.975)


def bootstrap_clustered_geomean_ci(clusters, replicas=BOOTSTRAP_REPLICAS, seed=BOOTSTRAP_SEED + 1):
    """Percentile-bootstrap CI for a pair-level geomean, resampling whole coarse-chart clusters.

    Several Band-5 truth cells can share one coarse chart. Their guard ratios are not independent
    surface measurements, so the resampling unit remains the chart even though the point estimate is
    the historical pair-level geomean.
    """
    groups = [[v for v in vals if v > 0 and math.isfinite(v)] for vals in clusters.values()]
    groups = [vals for vals in groups if vals]
    if not groups:
        return math.nan, math.nan
    state = bootstrap_seed(seed)
    boot = []
    for _ in range(replicas):
        sampled = []
        for _chart in range(len(groups)):
            state = xorshift64(state)
            sampled.extend(groups[state % len(groups)])
        boot.append(math.exp(sum(math.log(v) for v in sampled) / len(sampled)))
    boot.sort()
    return percentile(boot, 0.025), percentile(boot, 0.975)


def load(outdir, pairs, variants):
    cells = {}
    for variant in variants:
        for pair in pairs:
            log = os.path.join(outdir, f"{pair}.{variant}.txt")
            if not os.path.exists(log):
                continue
            cells[(pair, variant)] = parse_log(log)
    return cells


def matched_strata(cells, outdir, pairs, variants):
    """naive vs variant RMSE on the SAME soundings, split by the variant's insertion distance."""
    strata = {}
    for variant in variants:
        if variant == "naive":
            continue
        for pair in pairs:
            base = read_records(os.path.join(outdir, f"{pair}.naive.records.tsv"))
            var = read_records(os.path.join(outdir, f"{pair}.{variant}.records.tsv"))
            if not base or not var:
                continue
            sq_n = {"aff": 0.0, "un": 0.0}
            sq_v = {"aff": 0.0, "un": 0.0}
            n = {"aff": 0, "un": 0}
            for key, (err_v, dsteiner) in var.items():
                if key not in base:
                    continue
                bucket = "aff" if 0.0 <= dsteiner <= AFFECTED_M else "un"
                sq_n[bucket] += base[key][0] ** 2
                sq_v[bucket] += err_v ** 2
                n[bucket] += 1
            rec = {}
            for bucket in ("aff", "un"):
                if n[bucket] > 0:
                    rec[bucket] = (n[bucket], math.sqrt(sq_n[bucket] / n[bucket]), math.sqrt(sq_v[bucket] / n[bucket]))
            strata[(pair, variant)] = rec
    return strata


def fmt(x, digits=3, width=0):
    if not math.isfinite(x):
        return "-".rjust(width)
    s = f"{x:.{digits}f}"
    return s.rjust(width)


def table(header, rows, aligns):
    out = ["| " + " | ".join(header) + " |", "|" + "|".join(aligns) + "|"]
    for row in rows:
        out.append("| " + " | ".join(row) + " |")
    return "\n".join(out)


def unique_charts(cells, pairs):
    """The hold-out bench depends only on the coarse chart: pairs sharing one coarse cell repeat it.

    Returns coarse cell -> first pair that ran it, in corpus order.
    """
    out = {}
    for pair in pairs:
        if (pair, "naive") in cells:
            out.setdefault(pair.split("__")[0], pair)
    return out


# The flip control: what 1024 P1 insertions alone carry. A variant's own share is its shape ratio
# against `coarseonly`, not against naive.
def versus_flip_control(cells, pairs, variants):
    charts = unique_charts(cells, pairs)
    if not any((pair, "coarseonly") in cells for pair in pairs):
        return []
    lines = []
    for variant in variants:
        if variant in ("naive", "coarseonly"):
            continue
        ratios = []
        turn = []
        for pair in charts.values():
            base = cells.get((pair, "coarseonly"))
            var = cells.get((pair, variant))
            if not base or not var:
                continue
            r = ratio(var["shape_mean"], base["shape_mean"])
            if math.isfinite(r):
                ratios.append(r)
            t = ratio(var["shape_turn"], base["shape_turn"])
            if math.isfinite(t):
                turn.append(t)
        shape_lo, shape_hi = bootstrap_geomean_ci(ratios, seed=BOOTSTRAP_SEED + 2)
        turn_lo, turn_hi = bootstrap_geomean_ci(turn, seed=BOOTSTRAP_SEED + 3)
        lines.append(f"VSFLIP variant={variant} shape_geomean_over_coarseonly={geomean(ratios):.4f} "
                     f"shape_ci95=[{shape_lo:.4f},{shape_hi:.4f}] "
                     f"turn_geomean_over_coarseonly={geomean(turn):.4f} turn_ci95=[{turn_lo:.4f},{turn_hi:.4f}]")
    return lines


def verdicts(cells, pairs, variants):
    charts = unique_charts(cells, pairs)
    lines = []
    for variant in variants:
        if variant == "naive":
            continue
        shape_r = []
        rmse_r = []
        rmse_clusters = {}
        blind = 0
        unmeasured = 0
        worse5 = 0
        for pair in charts.values():
            base = cells.get((pair, "naive"))
            var = cells.get((pair, variant))
            if not base or not var:
                continue
            r = ratio(var["shape_mean"], base["shape_mean"])
            if math.isfinite(r):
                shape_r.append(r)
                worse5 += 1 if r > 1.05 else 0
        for pair in pairs:
            base = cells.get((pair, "naive"))
            var = cells.get((pair, variant))
            if not base or not var:
                continue
            m = ratio(var["rmse"], base["rmse"])
            if math.isfinite(m):
                rmse_r.append(m)
                rmse_clusters.setdefault(pair.split("__")[0], []).append(m)
                blind += 1 if abs(m - 1.0) < 5e-5 else 0
            else:
                unmeasured += 1
        g_shape = geomean(shape_r)
        shape_lo, shape_hi = bootstrap_geomean_ci(shape_r)
        g_rmse = geomean(rmse_r)
        guard_lo, guard_hi = bootstrap_clustered_geomean_ci(rmse_clusters)
        worst_rmse = max(rmse_r) if rmse_r else math.nan
        better = sum(1 for r in shape_r if r < 1.0)
        worse = sum(1 for r in shape_r if r > 1.0)
        unchanged = len(shape_r) - better - worse
        shape_met = math.isfinite(shape_hi) and shape_hi < 1.0 and worse5 == 0
        guard_ok = math.isfinite(worst_rmse) and worst_rmse <= 1.02
        rule = "MET" if (shape_met and guard_ok) else "NOT MET"
        lines.append(
            f"VERDICT variant={variant} shape_geomean={g_shape:.4f} shape_ci95=[{shape_lo:.4f},{shape_hi:.4f}] "
            f"shape_signs better={better} worse={worse} unchanged={unchanged} of={len(shape_r)} "
            f"shape_charts_worse_than_+5%={worse5} guard_geomean={g_rmse:.4f} guard_ci95=[{guard_lo:.4f},{guard_hi:.4f}] "
            f"guard_worst={worst_rmse:.4f} guard_measured_pairs={len(rmse_r)} guard_unmeasured_pairs={unmeasured} "
            f"guard_probe_blind_pairs={blind} rule={rule}"
        )
    return lines


def summarize(outdir, pairs, variants):
    cells = load(outdir, pairs, variants)
    strata = matched_strata(cells, outdir, pairs, variants)
    if not cells:
        return "no cells in " + outdir
    out = []
    out.append(f"<!-- generated by summarize_corpus_154.py from {outdir} — do not hand-edit -->")
    out.append("")
    out.append("## Axis 1 — shape (objective): hidden-isobath reconstruction deviation, world m")
    out.append("")
    chart_count = len({pair.split("__")[0] for pair in pairs if (pair, "naive") in cells})
    out.append("The hold-out bench is a property of the COARSE chart: one charted rung is removed from it, "
               "the variant surface is rebuilt on the thinned chart and the hidden rung is reconstructed "
               f"through it. {chart_count} coarse charts carry the {len(pairs)} pairs, so this axis has "
               f"{chart_count} cells, not {len(pairs)}. "
               "The rung is the chart's longest drawn interior isobath (a deep rung drawn once measures "
               "spurious loops, see REPORT.md). `recon` = reconstruction → hidden rung, bracketed population; "
               "`ref` = the same backwards. Lower is better.")
    out.append("")
    charts = unique_charts(cells, pairs)
    rows = []
    for chart, pair in charts.items():
        row = [chart, f"{cells[(pair, 'naive')]['holdout_level']:.0f}"]
        for variant in variants:
            c = cells.get((pair, variant))
            row.append(fmt(c["shape_mean"]) if c and math.isfinite(c["shape_mean"]) else "-")
        rows.append(row)
    out.append(table(["coarse chart", "hidden rung"] + variants, rows, ["---", "---:"] + ["---:"] * len(variants)))
    out.append("")
    out.append("Backwards direction (`ref`, hidden rung → reconstruction):")
    out.append("")
    rows = []
    for chart, pair in charts.items():
        row = [chart]
        for variant in variants:
            c = cells.get((pair, variant))
            row.append(fmt(c["shape_ref"]) if c and math.isfinite(c["shape_ref"]) else "-")
        rows.append(row)
    out.append(table(["coarse chart"] + variants, rows, ["---"] + ["---:"] * len(variants)))
    out.append("")
    out.append("Ratio to naive (1.0000 = unchanged, below 1 = closer to the hidden rung):")
    out.append("")
    rows = []
    for chart, pair in charts.items():
        base = cells.get((pair, "naive"))
        row = [chart]
        for variant in variants:
            if variant == "naive":
                row.append("1.0000")
                continue
            c = cells.get((pair, variant))
            r = ratio(c["shape_mean"], base["shape_mean"]) if c and base else math.nan
            row.append(fmt(r, 4))
        rows.append(row)
    out.append(table(["coarse chart"] + variants, rows, ["---"] + ["---:"] * len(variants)))
    out.append("")
    out.append("## Axis 1b — isobath eye: reconstruction of the hidden rung and of the absent Band-5 levels")
    out.append("")
    out.append("`turn` = mean |turning angle| per vertex of the stitched isobath (a cartographer rejects "
               "zigzag), `comps` = stitched components (fragmentation), `tiny` = pieces shorter than 20 m. "
               "The `truth` column is the chart's own hidden rung: the reconstruction is a much finer "
               "polyline, so its per-vertex turn is comparable between variants, not against truth.")
    out.append("")
    rows = []
    for chart, pair in charts.items():
        row = [chart]
        for variant in variants:
            c = cells.get((pair, variant))
            row.append(fmt(c["shape_turn"], 2) if c and math.isfinite(c["shape_turn"]) else "-")
        row.append(fmt(cells[(pair, "naive")]["shape_ref_turn"], 2) if (pair, "naive") in cells else "-")
        rows.append(row)
    out.append("Hidden-rung reconstruction, mean turning angle (deg):")
    out.append("")
    out.append(table(["coarse chart"] + variants + ["truth"], rows, ["---"] + ["---:"] * (len(variants) + 1)))
    out.append("")
    rows = []
    for chart, pair in charts.items():
        row = [chart]
        for variant in variants:
            c = cells.get((pair, variant))
            row.append(str(int(c["shape_comps"])) if c and math.isfinite(c["shape_comps"]) else "-")
        row.append(str(int(cells[(pair, "naive")]["shape_ref_comps"])) if (pair, "naive") in cells else "-")
        rows.append(row)
    out.append("Hidden-rung reconstruction, components:")
    out.append("")
    out.append(table(["coarse chart"] + variants + ["truth"], rows, ["---"] + ["---:"] * (len(variants) + 1)))
    out.append("")
    rows = []
    for pair in pairs:
        row = [pair]
        for variant in variants:
            c = cells.get((pair, variant))
            if not c or not c["iso_levels"]:
                row.append("n/a")
                continue
            row.append(f"{fmt(c['iso_turn'], 2)}/{fmt(c['iso_truth_turn'], 2)}")
        rows.append(row)
    out.append("Absent-level isobath: reconstruction/truth mean turning angle (deg); `n/a` = no truth level "
               "absent from the coarse ladder, nothing to reconstruct there.")
    out.append("")
    out.append(table(["pair"] + variants, rows, ["---"] + ["---:"] * len(variants)))
    out.append("")
    rows = []
    for pair in pairs:
        row = [pair]
        for variant in variants:
            c = cells.get((pair, variant))
            if not c or not c["iso_levels"]:
                row.append("n/a")
                continue
            row.append(f"{int(c['iso_comps'])}/{int(c['iso_truth_comps'])}")
        rows.append(row)
    out.append("Absent-level isobath: components reconstruction/truth (fragmentation; more = confetti):")
    out.append("")
    out.append(table(["pair"] + variants, rows, ["---"] + ["---:"] * len(variants)))
    out.append("")
    out.append("## Axis 1c — flat-face census (equal-depth triangles, the false-terrace eye)")
    out.append("")
    rows = []
    for chart, pair in charts.items():
        row = [chart]
        for variant in variants:
            c = cells.get((pair, variant))
            row.append(f"{int(c['flat'])}/{int(c['faces'])}" if c and math.isfinite(c["flat"]) else "-")
        rows.append(row)
    out.append(table(["coarse chart"] + variants, rows, ["---"] + ["---:"] * len(variants)))
    out.append("")
    out.append("## Axis 2 — depth guard: Band-5 SOUNDG RMSE (m), catastrophe tripwire only")
    out.append("")
    out.append("Not a scored axis at this stage (DECISIONS 2026-12-04 staging amendment): baseline error is "
               "structural missing morphology, so ±1% differences are noise. A cell above +2% blocks promotion, "
               "as does any +8%/+77%-style strip regression. A ratio of exactly 1.0000 is marked `blind`: the "
               "surface did not move at a measured sounding, so the pair says nothing either way. `n=0` means "
               "the truth chart contributes no soundings inside the coarse hull; that pair is unmeasured on "
               "the guard axis and is excluded from guard ratios rather than counted as evidence.")
    out.append("")
    rows = []
    for pair in pairs:
        row = [pair]
        for variant in variants:
            c = cells.get((pair, variant))
            if c and math.isfinite(c["snd_n"]) and c["snd_n"] == 0:
                row.append("n=0")
            elif c and math.isfinite(c["rmse"]):
                row.append(fmt(c["rmse"]))
            else:
                row.append("-")
        rows.append(row)
    out.append(table(["pair"] + variants, rows, ["---"] + ["---:"] * len(variants)))
    out.append("")
    rows = []
    for pair in pairs:
        base = cells.get((pair, "naive"))
        row = [pair]
        for variant in variants:
            if variant == "naive":
                row.append("1.0000")
                continue
            c = cells.get((pair, variant))
            r = ratio(c["rmse"], base["rmse"]) if c and base else math.nan
            if math.isfinite(r):
                row.append(fmt(r, 4) + (" blind" if abs(r - 1.0) < 5e-5 else ""))
            elif c and base and (c["snd_n"] == 0 or base["snd_n"] == 0):
                row.append("n=0")
            else:
                row.append("-")
        rows.append(row)
    out.append("Ratio to naive:")
    out.append("")
    out.append(table(["pair"] + variants, rows, ["---"] + ["---:"] * len(variants)))
    out.append("")
    out.append("## Axis 2b — matched guard strata (same soundings on both sides)")
    out.append("")
    out.append(f"Samples within {int(AFFECTED_M)} m of one of the variant's inserted vertices are `affected`; the "
               "rest are `untouched`. `naive→variant` is the RMSE change on that exact population.")
    out.append("")
    rows = []
    for variant in variants:
        if variant == "naive":
            continue
        for pair in pairs:
            rec = strata.get((pair, variant))
            if not rec:
                continue
            aff = rec.get("aff")
            un = rec.get("un")
            rows.append([
                variant, pair,
                f"{aff[0]}: {fmt(aff[1])}→{fmt(aff[2])}" if aff else "-",
                f"{un[0]}: {fmt(un[1])}→{fmt(un[2])}" if un else "-",
            ])
    out.append(table(["variant", "pair", "affected n: naive→variant", "untouched n: naive→variant"], rows,
                     ["---", "---", "---:", "---:"]))
    out.append("")
    out.append("## Verdicts (shape first, guard second)")
    out.append("")
    out.append("Promotion requires the objective axis to clear the noise floor on the frozen hold-out: "
               "the upper end of `shape_ci95` must be below 1.0 and no chart may be worse by more than 5%. "
               "The guard tripwire must also be clean (no measured cell above +2%). RMSE is not scored: it "
               "is the sanity check on the way in, and a discriminating instrument only in phase B. "
               "`shape_ci95` is a deterministic percentile bootstrap over coarse charts; `guard_ci95` "
               "resamples whole coarse-chart clusters because several truth cells share one coarse surface. "
               f"Both use {BOOTSTRAP_REPLICAS} replicas and fixed seed {BOOTSTRAP_SEED}. Small chart counts "
               "make these intervals wide; that width is the promotion signal, not a reporting defect.")
    out.append("")
    out.append("```")
    out.extend(verdicts(cells, pairs, variants))
    out.extend(versus_flip_control(cells, pairs, variants))
    missing = [f"{p}.{v}" for p in pairs for v in variants if (p, v) not in cells]
    failed = sorted(os.path.basename(p) for p in glob.glob(os.path.join(outdir, "*.status")))
    out.append(f"CELLS present={len(cells)} of {len(pairs) * len(variants)} failed={len(failed)}")
    if missing:
        out.append("MISSING " + " ".join(missing))
    if failed:
        out.append("FAILED " + " ".join(failed))
    out.append("```")
    return "\n".join(out)


def summarize_tsv(outdir, pairs, variants):
    cells = load(outdir, pairs, variants)
    strata = matched_strata(cells, outdir, pairs, variants)
    cols = ["pair", "variant", "shape_mean", "shape_p95", "shape_ref", "shape_turn", "shape_comps",
            "iso_turn", "iso_truth_turn", "iso_comps", "iso_truth_comps", "iso_dev", "flat", "faces",
            "rmse", "aff_n", "aff_naive_rmse", "aff_var_rmse", "un_n", "un_naive_rmse", "un_var_rmse",
            "growth", "wall", "done"]
    print("\t".join(cols))
    for pair in pairs:
        for variant in variants:
            c = cells.get((pair, variant))
            if not c:
                continue
            rec = strata.get((pair, variant), {})
            aff = rec.get("aff", (math.nan, math.nan, math.nan))
            un = rec.get("un", (math.nan, math.nan, math.nan))
            row = [pair, variant, c["shape_mean"], c["shape_p95"], c["shape_ref"], c["shape_turn"],
                   c["shape_comps"], c["iso_turn"], c["iso_truth_turn"], c["iso_comps"], c["iso_truth_comps"],
                   c["iso_dev"], c["flat"], c["faces"], c["rmse"], aff[0], aff[1], aff[2], un[0], un[1], un[2],
                   c["growth"], c["wall"], int(c["done"])]
            print("\t".join(
                f"{v:.4f}" if isinstance(v, float) and math.isfinite(v) else ("-" if isinstance(v, float) else str(v))
                for v in row))


def main(argv):
    parser = argparse.ArgumentParser(description="two-axis cross-band corpus summary")
    parser.add_argument("outdir", help="directory with <pair>.<variant>.txt bench logs")
    parser.add_argument("--tsv", action="store_true", help="print one TSV row per cell instead of markdown")
    parser.add_argument("--pairs", help="frozen corpus file; defaults to the historical #154 15-pair order")
    parser.add_argument("--variants", default=",".join(DEFAULT_VARIANTS),
                        help="comma-separated variant names in report order")
    args = parser.parse_args(argv[1:])
    pairs = read_pair_file(args.pairs) if args.pairs else list(DEFAULT_PAIR_ORDER)
    variants = [v for v in args.variants.split(",") if v]
    if "naive" not in variants:
        parser.error("--variants must include the baseline variant 'naive'")
    if args.tsv:
        summarize_tsv(args.outdir, pairs, variants)
    else:
        print(summarize(args.outdir, pairs, variants))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
