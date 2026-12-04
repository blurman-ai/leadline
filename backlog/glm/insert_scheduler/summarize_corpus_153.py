#!/usr/bin/env python3
"""Summarize the #153 crossband corpus: naive against the canonical insertion scheduler.

usage: summarize_corpus_153.py <corpus153 dir>
  -> TSV rows plus '#' verdict lines on stdout, and rewrites ../REPORT.md (tables only; an
     interpretation section already written by a run is kept as is).

A cell is a (pair, variant) log "<pair>.<variant>.txt" written by corpus_153.sh; "TIME wall=" closes
a finished cell and "<pair>.<variant>.status" marks a failed one. Missing cells print as NA and are
left out of every geomean; the cell count is printed next to each geomean.

Variants (budget 1024 unless the name says otherwise):
  naive        no insertion — the baseline
  sched        scheduler defaults: ear guard on, link factor 1.0, both sources
  coarseonly   P1 coarse-face source alone — the control for the Lawson flips of 1024 insertions
  guardoff     scheduler with the ear guard disabled — the selection mechanism without the guard
  strip        strip_refine ears in census order, same budget (--strip-budget 1024)
  earsonly     flat-ear source alone
  link025      scheduler with link factor 0.25 (the strip path's constant)
  sched4096    scheduler defaults at budget 4096
  guardoff4096 scheduler, guard off, budget 4096
"""
import math
import re
import sys
from datetime import date
from pathlib import Path

PAIRS = [
    "JP34NC8G__JP54NC8H", "JP34NC8G__JP54NC8J",
    "GR3CFQQK__GR5QQK01", "GR3CFQQK__GR5QQK08",
    "GR4APP12__GR5V6K02", "GR4APP12__GR5V6K03",
    "NO3B1208__NO5D1211", "NO3B1208__NO5D1311", "NO3B1208__NO5E1209",
    "AU439145__AU5CPT01", "AU439145__AU5HAS01", "AU439145__AU5HIN01",
    "US3EC08M__US5BALAD", "US3EC08M__US5BALAE", "US3EC08M__US5BALAF",
]
VARIANTS = ["naive", "sched", "coarseonly", "guardoff", "strip", "earsonly", "link025", "sched4096", "guardoff4096"]
LABEL = {
    "sched": "scheduler defaults (guard on, link 1.0, both sources), budget 1024",
    "coarseonly": "coarse-face source alone (P1): the flip-effect control",
    "guardoff": "scheduler, ear guard off, budget 1024",
    "strip": "strip_refine ears in census order, budget 1024",
    "earsonly": "flat-ear source alone, budget 1024",
    "link025": "scheduler with link factor 0.25, budget 1024",
    "sched4096": "scheduler defaults, budget 4096",
    "guardoff4096": "scheduler, ear guard off, budget 4096",
}
HISTORICAL = (
    "Historical references on the same pairs (not re-run here): #152 greedy edge-split geomean 1.0010 "
    "(worst 1.0096) at budget 1024; strip ears-only 1.050 and its best knob combination 1.003 at the "
    "strip default budget (max(1024, node count) — far more points than 1024 on big charts)."
)
PLACEHOLDER = "_(written by the run after the corpus; the tables above come from the script)_"


def kept_interpretation(report):
    """The prose a run wrote under '## Interpretation', if any: the tables are rewritten, the prose is not."""
    if not report.exists():
        return None
    body = report.read_text(encoding="utf-8").split("## Interpretation", 1)[-1].strip()
    return body if body and body != PLACEHOLDER else None


def region(pair):
    return pair[:2]


def grab(pat, text, cast=float):
    m = re.search(pat, text)
    return cast(m.group(1)) if m else None


def cell(out, pair, variant):
    """One cell's numbers; a cell without a finished log carries only its status."""
    log = out / f"{pair}.{variant}.txt"
    status = out / f"{pair}.{variant}.status"
    if not log.exists() or "TIME wall=" not in log.read_text(errors="replace"):
        return {"status": f"failed: {status.read_text().strip()}" if status.exists() else "not run"}
    t = log.read_text(errors="replace")
    iso = [float(x) for x in re.findall(r"XB iso_dev .*truth_to_recon n=\d+ mean=([\d.]+)", t)]
    return {
        "rmse": grab(r"XB snd n=\d+ in_hull=\d+ mean_abs=[\d.]+ rmse=([\d.]+)", t),
        "truth_n": grab(r"XB snd n=(\d+)", t, int),
        "nodes": grab(r"XB surf nodes=(\d+)", t, int),
        "mean_abs": grab(r"XB snd n=\d+ in_hull=\d+ mean_abs=([\d.]+)", t),
        "p95_over": grab(r"p95_abs=[\d.]+ p95_over=([\d.]+)", t),
        "max_over": grab(r"p95_over=[\d.]+ max_over=([\d.]+)", t),
        "rmse_br": grab(r"XB snd_bracketed n=\d+ mean_abs=[\d.]+ rmse=([\d.]+)", t),
        "iso": sum(iso) / len(iso) if iso else None,
        "inserted": grab(r"XB sched inserted=(\d+)", t) or grab(r"XB striprefine inserted=(\d+)", t),
        "ears": grab(r"XB sched inserted=\d+ coarse=\d+ ears=(\d+)", t),
        "growth": grab(r"XB surf nodes=\d+ originals=\d+ growth=([\d.]+)", t),
        "wall": grab(r"TIME wall=([\d.]+)", t),
        "rss_mb": grab(r"TIME wall=[\d.]+ rss=(\d+)", t),
        "status": "ok",
    }


def geomean(vals):
    vals = [v for v in vals if v is not None and v > 0]
    return math.exp(sum(math.log(v) for v in vals) / len(vals)) if vals else None


def fmt(v, nd=3):
    return "NA" if v is None else f"{v:.{nd}f}"


def main():
    out = Path(sys.argv[1])
    cells = {(p, v): cell(out, p, v) for p in PAIRS for v in VARIANTS}
    ok = {v: [p for p in PAIRS if cells[(p, v)]["status"] == "ok"] for v in VARIANTS}

    def ratio(p, v, base="naive"):
        a, b = cells[(p, v)].get("rmse"), cells[(p, base)].get("rmse")
        return a / b if a is not None and b else None

    def vs(v, base="naive", pairs=None):
        """(geomean, worst pair, worst ratio, cells above +2%, cells below -2%) of v over base."""
        ps = [p for p in (pairs or PAIRS) if p in ok[v] and p in ok[base]]
        rs = {p: ratio(p, v, base) for p in ps}
        if not rs:
            return None, None, None, 0, 0
        worst = max(rs, key=rs.get)
        return geomean(rs.values()), worst, rs[worst], sum(x > 1.02 for x in rs.values()), sum(x < 0.98 for x in rs.values())

    def rule(g, worst_ratio):
        if g is None:
            return "no cells"
        return "MET" if g < 1.0 and worst_ratio <= 1.02 else "NOT MET"

    others = VARIANTS[1:]

    # ---- TSV + verdict lines ----
    print("pair\tregion\tvariant\trmse\tmean_abs\tp95_over\tmax_over\trmse_bracketed\tiso_mean\ttruth_n\tnodes\t"
          "ratio_vs_naive\tratio_vs_coarseonly\tratio_vs_sched\tratio_vs_strip\tinserted\tears\tgrowth\t"
          "wall_s\trss_mb\tstatus")
    for p in PAIRS:
        for v in VARIANTS:
            c = cells[(p, v)]
            print("\t".join(str(x) for x in [
                p, region(p), v, fmt(c.get("rmse")), fmt(c.get("mean_abs")), fmt(c.get("p95_over")),
                fmt(c.get("max_over")), fmt(c.get("rmse_br")), fmt(c.get("iso")), c.get("truth_n", "NA"),
                c.get("nodes", "NA"), fmt(ratio(p, v), 4),
                fmt(ratio(p, v, "coarseonly"), 4), fmt(ratio(p, v, "sched"), 4), fmt(ratio(p, v, "strip"), 4),
                c.get("inserted") if c.get("inserted") is not None else "NA",
                c.get("ears") if c.get("ears") is not None else "NA", fmt(c.get("growth")), fmt(c.get("wall"), 1),
                f"{c['rss_mb'] / 1024:.0f}" if c.get("rss_mb") else "NA", c["status"]]))
    for v in others:
        g, worst, wr, hot, cold = vs(v)
        gc, _, _, _, _ = vs(v, "coarseonly")
        ears = [cells[(p, v)]["ears"] for p in ok[v] if cells[(p, v)]["ears"] is not None]
        print(f"# variant={v} cells={len(ok[v])}/{len(PAIRS)} geomean_vs_naive={fmt(g, 4)} "
              f"worst={fmt(wr, 4)}({worst or 'NA'}) cells_above_+2pct={hot} cells_below_-2pct={cold} "
              f"geomean_vs_coarseonly={fmt(gc, 4)} mean_ears={fmt(sum(ears) / len(ears), 0) if ears else 'NA'} "
              f"rule(<1.0, worst<=1.02)={rule(g, wr)}")
    gs, ws, wrs, _, _ = vs("guardoff", "strip")
    print(f"# selection_at_equal_budget_1024: guardoff_over_strip geomean={fmt(gs, 4)} worst={fmt(wrs, 4)}({ws or 'NA'}) "
          f"(below 1.0 = ranked live selection beat census order; neither has a guard)")
    failed = [f"{p}.{v}: {cells[(p, v)]['status']}" for p in PAIRS for v in VARIANTS if cells[(p, v)]["status"] != "ok"]
    shown = " ; ".join(failed[:8]) + (" ; ..." if len(failed) > 8 else "")
    print(f"# cells_not_ok={len(failed)} of {len(PAIRS) * len(VARIANTS)}"
          + (f" (first: {shown}; full list in REPORT.md)" if failed else ""))
    done = [(p, v) for p in PAIRS for v in VARIANTS if cells[(p, v)]["status"] == "ok"]
    peak = max(done, key=lambda c: cells[c]["rss_mb"] or 0) if done else None
    slow = max(done, key=lambda c: cells[c]["wall"] or 0.0) if done else None
    print(f"# cost: cells={len(done)}/{len(PAIRS) * len(VARIANTS)} "
          f"wall_total_s={sum(cells[c]['wall'] or 0.0 for c in done):.0f} "
          f"peak_rss_mb={fmt(cells[peak]['rss_mb'] / 1024, 0) if peak else 'NA'}({peak and f'{peak[0]}.{peak[1]}'}) "
          f"slowest_s={fmt(cells[slow]['wall'], 1) if slow else 'NA'}({slow and f'{slow[0]}.{slow[1]}'})")

    # ---- REPORT.md ----
    regions = ["JP", "GR", "NO", "AU", "US"]
    lines = [
        "# #153 — canonical insertion scheduler on the 15-pair crossband corpus", "",
        f"Generated {date.today().isoformat()} by `summarize_corpus_153.py` from `corpus153/`. Same pairs as "
        "the #152 corpus. Metric: Band-5 SOUNDG RMSE (metres) of the coarse Band 3/4 surface at the Band-5 "
        "sounding positions. A ratio is variant / baseline: below 1.0000 is better. Promotion rule as in "
        "#152: geomean < 1.0 and no cell above +2%.", "", HISTORICAL, "",
        "How to read the variants:", "",
        "- `coarseonly` inserts P1 points only. They carry no height evidence, so whatever it moves is the",
        "  Lawson flips of its insertions — the control for every other variant.",
        "- `earsonly` carries every height change; `sched` is both sources; `guardoff` is `sched` without the",
        "  #150 sounding guard; `link025` changes only which coarse faces are picked.",
        "- `strip` is the existing strip path taking flat ears in census order at the SAME budget (1024).",
        "  `guardoff` against `strip` isolates the selection mechanism: ranked live candidates versus a",
        "  static census, both without a guard.",
        "- `sched4096`, `guardoff4096` ask whether 1024 is simply too few points.", "",
        "## Band-5 SOUNDG RMSE (m)", "",
        "| pair | " + " | ".join(VARIANTS) + " | truth soundings | naive nodes |",
        "|---|" + "---|" * (len(VARIANTS) + 2)]
    for p in PAIRS:
        lines.append(f"| {p} | " + " | ".join(fmt(cells[(p, v)].get("rmse")) for v in VARIANTS)
                     + f" | {cells[(p, 'naive')].get('truth_n') or 'NA'} | {cells[(p, 'naive')].get('nodes') or 'NA'} |")
    lines += ["", "## Ratio vs naive (1.0000 = no change)", "",
              "| pair | " + " | ".join(others) + " |", "|---|" + "---|" * len(others)]
    for p in PAIRS:
        lines.append(f"| {p} | " + " | ".join(fmt(ratio(p, v), 4) for v in others) + " |")
    lines += ["", "## Ratio vs coarseonly (the height evidence on top of the flip effect)", "",
              "| pair | sched | guardoff | earsonly | strip |", "|---|---|---|---|---|"]
    for p in PAIRS:
        lines.append(f"| {p} | " + " | ".join(fmt(ratio(p, v, "coarseonly"), 4) for v in ("sched", "guardoff", "earsonly", "strip")) + " |")
    lines += ["", "## Geomeans vs naive", "",
              "| variant | geomean | worst cell | cells > +2% | cells < −2% | cells run | vs coarseonly | rule (< 1.0, worst <= 1.02) |",
              "|---|---|---|---|---|---|---|---|"]
    for v in others:
        g, worst, wr, hot, cold = vs(v)
        gc = vs(v, "coarseonly")[0]
        lines.append(f"| `{v}` — {LABEL[v]} | {fmt(g, 4)} | {fmt(wr, 4)} `{worst or 'NA'}` | {hot} | {cold} | "
                     f"{len(ok[v])}/{len(PAIRS)} | {fmt(gc, 4)} | {rule(g, wr)} |")
    lines += ["", "## Geomean vs naive by region", "",
              "| region | " + " | ".join(others) + " |", "|---|" + "---|" * len(others)]
    for r in regions:
        ps = [p for p in PAIRS if region(p) == r]
        lines.append(f"| {r} ({len(ps)}) | " + " | ".join(
            fmt(vs(v, pairs=ps)[0], 4) for v in others) + " |")
    lines += ["", "## Inserted points and cost", "",
              "| pair | sched: coarse / ears | guardoff: ears | earsonly: ears | strip: inserted | sched4096: coarse / ears | sched wall s | max RSS MB |",
              "|---|---|---|---|---|---|---|---|"]

    def coarse_of(p, v):
        c = cells[(p, v)]
        ins = c.get("inserted")
        return None if ins is None else ins - (c.get("ears") or 0)

    for p in PAIRS:
        rss = max((cells[(p, v)].get("rss_mb") or 0) for v in VARIANTS) / 1024
        s4 = cells[(p, "sched4096")]
        lines.append(f"| {p} | {coarse_of(p, 'sched') if coarse_of(p, 'sched') is not None else 'NA'} / "
                     f"{fmt(cells[(p, 'sched')].get('ears'), 0)} | {fmt(cells[(p, 'guardoff')].get('ears'), 0)} | "
                     f"{fmt(cells[(p, 'earsonly')].get('ears'), 0)} | {cells[(p, 'strip')].get('inserted') or 'NA'} | "
                     f"{(str(s4.get('inserted') - (s4.get('ears') or 0)) + ' / ' + str(s4.get('ears'))) if s4.get('inserted') is not None else 'NA'} | "
                     f"{fmt(cells[(p, 'sched')].get('wall'), 1)} | {rss:.0f} |")
    lines += ["", f"Finished cells: {len(done)} of {len(PAIRS) * len(VARIANTS)}; summed wall time "
              f"{sum(cells[c]['wall'] or 0.0 for c in done):.0f} s; slowest cell "
              f"{fmt(cells[slow]['wall'], 1) if slow else 'NA'} s `{slow and f'{slow[0]}.{slow[1]}'}`; "
              f"peak RSS {fmt(cells[peak]['rss_mb'] / 1024, 0) if peak else 'NA'} MB "
              f"`{peak and f'{peak[0]}.{peak[1]}'}`.", "",
              "## Cells not finished", ""]
    lines += [f"- {f}" for f in failed] if failed else [f"- none: all {len(PAIRS) * len(VARIANTS)} cells finished"]
    lines += ["", "## Interpretation", "", kept_interpretation(out.parent / "REPORT.md") or PLACEHOLDER, ""]
    (out.parent / "REPORT.md").write_text("\n".join(lines) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
