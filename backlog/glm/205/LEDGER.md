# LEDGER — #205 Corpus-wide §1.1 control sensitivity, spatial scale, and a blind (no-answer) selection rule

Goal (from the ticket): (1) corpus-wide one-factor sensitivity of `tensionScale`, `anisoGain`,
`contourKinkHinges`, `maxSpacingM`, `depthPower` on the #167 **tune** split with the #198+#199 measurer;
(2) the chart-derived spatial scale on which `tensionScale` / `maxSpacingM` must depend so one rule serves
both narrow bends (GR4APP12) and wide shelves (JP44MONC); (3) one blind (no-answer) rule pass on the #167
**hold-out** split. The product default is not flipped (#161).

Frozen sample: `data-local/crossband_typed_194/` (#196), the frozen #167 split files `corpus/tune.txt`
(5 coarse charts) and `corpus/holdout.txt` (12 pairs / 7 coarse charts). Every run prints
`ref_sample_n` / `ref_sample_hash`, identical for every variant of a pair.
Measurer: `crossband_bench` + `iso_quality --chart <cell> --holdout <L> <plot>` (#198 order-invariant
turns, #199 derived near-of-a-source-break excuse), `master` @ `d2f8651` + the `DIAG tension L_t` line
added here.
Budget: one agent-day, started 2026-12-14 ~17:00 MSK.

## Measurement frame (fixed before the first sweep run)

- **Variant under test:** the promoted product surface `--variant tension` with its #159 defaults
  (`tensionScale 2.5`, `anisoGain 1.0`, `contourKinkHinges off`, `maxSpacingM 350`, `maxFreeNodes 40000`,
  `densityFactor 2.0`, adaptive `depthPower`), `--tension-pcg 2500` (converged: `rN/b` 1e-11…1e-13; the
  250-iteration default is a transient, DECISIONS 2026-12-13 / #195), `--densify-max-depth 0`,
  `--sample-step 25`, **no** `--tension-ref-originals` (opt-in on `master`, not part of the default).
- **Position population (whole chart):** the frozen per-sample table `--holdout-records`; direction 1
  (hidden rung → reconstruction) has the **same row count for every variant** (18 410 GR4APP12 … 184 546
  NO3B1208) and is the frozen population. Direction 0 (reconstruction → hidden rung) is reported as a
  diagnostic only: its row count depends on the reconstruction, so it is *not* one population across
  variants (population rule).
- **Smoothness population (one frozen crop per chart):** a plan window whose size the bench derives from
  the **chart's** bracket-strip width at a centre fixed per chart. The centre is answer-free: among the
  hidden rung's own samples (chart geometry) the one at the **median** local strip width closest to their
  centroid (`centers.txt`, `scripts/features.py`). Chosen once from the base run, reused for every variant.
  Caveat recorded up front: it is **one** crop per chart, so a crop claim is crop-scoped; the #201 site
  crops are run separately for exactly that reason.
- **Solver diagnostic:** `DIAG tension L_t/medianEdgeM` (added here, guarded by `LL_DIAG`):
  `L_t = tensionScale · medianEdgeM` is a **single global scalar per solve** — `tensionScale` multiplies
  the whole mesh's median edge, not a local edge.
- **Промер:** `bash backlog/glm/205/scripts/sweep.sh <pairs-file> <TAG> [flags]`, then
  `python3 backlog/glm/205/scripts/summ.py data-local/205/<TAG>` → tables in `backlog/glm/205/tables/`,
  raw in `data-local/205/<TAG>/`. Figure `gates/205/205_sensitivity_and_local_scale.png`
  (`scripts/plot_205.py`), described in `backlog/glm/205/GALLERY.md`.
- **Split honesty (checked, not assumed):** the #167 hold-out split is a **pair** split. Only two coarse
  charts (NO3B1208, JP44MONC) are absent from `corpus/tune.txt`; five are the tune charts with a different
  truth cell, so their surface — and every shape metric — is byte-identical to the tune row (12 hold-out
  pairs are 7 distinct surfaces). Blind claims are made for the two new charts and for the *position*
  columns of the other five.

---

## Baseline, all 7 coarse charts at the product default (`data-local/205/hold_base/`)

`medianEdge`/`L_t` are the holdout solve's; strip width and sounding spacing are chart-derived
(`features.tsv`); hidden rung is `widestHoldoutLevel`.

| chart | hidden L | brackets | medianEdge m | L_t m (ts=2.5) | stripW p50 / p90 m | share width>350 | sounding NN p50 m | d1 mean / p95 / max m |
|---|---:|---|---:|---:|---|---:|---:|---|
| AU439145 | 5 | 2/10 | 85.1 | 212.8 | 608 / 1550 | 0.730 | 804 | 153.4 / 482.5 / 2867.9 |
| GR3CFQQK | 10 | 5/20 | 135.0 | 337.4 | 688 / 1748 | 0.667 | 1429 | 86.7 / 258.6 / 10977.8 |
| GR4APP12 | 100 | 50/200 | 83.0 | 207.5 | 1349 / 2500 | 0.995 | 548 | 120.6 / 302.4 / 690.1 |
| JP34NC8G | 20 | 10/30 | 121.5 | 303.7 | 3124 / 6483 | 0.955 | 863 | 410.6 / 1440.2 / 3746.5 |
| JP44MONC | 5 | 2/10 | 90.8 | 227.0 | 2452 / 3834 | 0.875 | 648 | 88.5 / 258.5 / 818.4 |
| NO3B1208 | 100 | 50/150 | 188.2 | 470.5 | 320 / 1310 | 0.466 | 3441 | 453.3 / 1913.4 / 16079.5 |
| US3EC08M | 9.1 | 5.4/10.9 | 316.6 | 791.6 | 1762 / 3967 | 0.873 | 2195 | 604.3 / 1787.9 / 19225.1 |

Two facts that already narrow the ticket's premise (measurements, not opinions):

1. **The #201 "narrow bend vs wide shelf" contrast is not a strip-width contrast corpus-wide.**
   GR4APP12's bracket strip (p50 1349 m) is *narrower* than JP44MONC's (2452 m) by under 2×, and its
   sounding spacing (548 m) is *denser* than JP44MONC's (648 m) by 1.2× — not the order of magnitude the
   frozen-site story implies. In this population the two charts land on nearly the same `L_t` at the same
   `tensionScale` (207.5 vs 227.0 m, ratio 1.09).
2. **`maxSpacingM = 350` binds on 47–99 % of the hidden-rung samples of every chart** (0.466 NO3B1208 …
   0.995 GR4APP12), so it is not a wide-shelf-only cap; on the tune charts it is the node-spacing
   controller almost everywhere. Free-node counts sit at 31 000–38 000 of the 40 000 cap, so at
   `ms = 150` the node cap saturates and the effective spacing never reaches 150 m (side finding 2).

---

## H1 — One-factor sensitivity of the five §1.1 controls on the tune split (11 runs × 5 charts)

- **Rivals:** H1a `tensionScale` non-transferable (each fixed value leaves ≥1 chart failing, the failing
  chart changes with ts); H1b one `ts` transfers (the #201 contrast is a *site* property); H1c contour-vertex
  controls are local (< 2 % of whole-chart position); H1d `maxSpacingM` sensitivity tracks how often the cap
  binds; H1e `depthPower` is active where the bracketing contours differ in slope; H1f measurer/sample
  artifact (crop unrepresentative).
- **Predictions (written 18:20 MSK, before the sweep):** H1a → ≥1 chart `gate = FAIL` at every fixed ts,
  failing chart changes; H1b → `ts 2.5`/`5` both pass ≥ 4/5 and differ < 10 % on ≥ 4; H1c → < 2 % on ≥ 3/5;
  H1d → > 3 % on GR4APP12 (bind 0.995) and JP34NC8G (0.955), < 1.5 % on GR3CFQQK (0.667); H1e → > 3 % on
  JP34NC8G / US3EC08M / AU439145, < 1 % on GR3CFQQK / JP44MONC; H1f → crop gate and whole-chart order agree
  on ≥ 4/5.

**Whole-chart direction-1 mean (m), frozen sample** — all eleven variants:

| chart | base | ts1 | ts5 | ts10 | an0 | an3 | hinge | ms150 | ms700 | pw08 | pw15 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| GR4APP12 | 121 | 150 | 114 | 114 | 124 | 116 | 122 | 117 | 122 | 118 | 121 |
| GR3CFQQK | 87 | 88 | 87 | 87 | 87 | 87 | 88 | 88 | 87 | 88 | 86 |
| US3EC08M | 604 | 625 | 599 | 598 | 613 | 594 | 606 | 591 | 605 | 604 | 604 |
| JP34NC8G | 411 | 503 | 370 | 328 | 423 | 392 | 417 | 358 | 414 | 411 | 409 |
| AU439145 | 153 | 166 | 152 | 151 | 155 | 151 | 154 | 153 | 154 | 155 | 154 |

**Direction-0 worst deviation (m), diagnostic population (row count varies per variant):**

| chart | base | ts1 | ts5 | ts10 | an0 | an3 | hinge | ms150 | ms700 | pw08 | pw15 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| GR4APP12 | 799 | 753 | 1150 | 1208 | 785 | 823 | 799 | 1047 | 1064 | 819 | 787 |
| GR3CFQQK | 4637 | 4637 | 4637 | 4637 | 4637 | 4637 | 4637 | 4640 | 4637 | 4637 | 4637 |
| US3EC08M | 7855 | 7583 | 8255 | 8648 | 7798 | 7911 | 7762 | 8780 | 7726 | 7862 | 7841 |
| JP34NC8G | 4121 | 4133 | 4138 | 4158 | 4120 | 4133 | 4142 | 4113 | 5145 | 4141 | 4104 |
| AU439145 | 2407 | 2407 | 2407 | 2407 | 2452 | 2407 | 2407 | 2458 | 2407 | 2461 | 2410 |

**Crop gate and worst unexcused break (deg)** — `stick` = `maxStickTurn`, `wiggle` = `wiggleRatio`:

| chart | base | ts1 | ts5 | ts10 | an0 | an3 | hinge | ms150 | ms700 | pw08 | pw15 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| GR4APP12 | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS | PASS |
| GR3CFQQK | PASS | PASS | PASS | PASS | PASS | PASS | PASS | FAIL(spikes50+maxTurn10+maxTurn3+stick) 73 | FAIL(maxTurn3) 52 | PASS | PASS |
| US3EC08M | FAIL(wiggle) | FAIL(wiggle+stick) | FAIL(wiggle) | FAIL(wiggle) | FAIL(wiggle+stick) | FAIL(wiggle) | FAIL(wiggle) | FAIL(wiggle) | FAIL(wiggle) | FAIL(wiggle) | FAIL(wiggle) |
| JP34NC8G | FAIL(5 reasons) 107 | FAIL(5) 127 | FAIL(5) 127 | FAIL(5) 105 | FAIL(5) 98 | FAIL(5) 106 | FAIL(5) 123 | FAIL(5) 98 | FAIL(5) 96 | FAIL(5) 103 | FAIL(5) 86 |
| AU439145 | FAIL(stick) 53 | FAIL(maxTurn10+stick) 71 | FAIL(maxTurn3+stick) 0 | FAIL(maxTurn10+maxTurn3+stick) 74 | FAIL(maxTurn10+stick) 77 | FAIL(maxTurn10+maxTurn3+stick) 62 | FAIL(stick) 0 | FAIL(stick) 59 | FAIL(stick) 52 | FAIL(maxTurn10+maxTurn3+stick) 69 | FAIL(maxTurn10+stick) 69 |

Full tables with p95/max and solver diagnostics: `backlog/glm/205/tables/tune.md`.

### Results against the written predictions

Sensitivity order by |Δ whole-chart mean|: `tensionScale` (up to 24 % GR4, 20 % JP34, 8 % AU) ≫
`maxSpacingM` (up to 13 % JP34) ≳ `anisoGain` (≤ 4.4 %) > `contourKinkHinges` (≤ 1.8 %) > `depthPower`
(≤ 2.3 %).

- **H1a — refuted at chart scale, survives only at the two frozen #201 sites.** Over the four tested `ts`
  values the PASS/FAIL verdict of all five representative crops is unchanged: GR4APP12 and GR3CFQQK pass at
  every `ts`, US3EC08M fails `wiggleRatio` at every `ts`, JP34NC8G fails the same five reasons at every
  `ts`, AU439145 fails `maxStickTurn` at every `ts` (its reason *list* grows at ts1/ts10 — `maxTurn10`,
  `maxTurn3` — but the verdict does not). No ts rotates the failing set. The narrow window is a property of
  the #201 site crops only (H2.4, panel C). Scope: one crop and four `ts` values per chart.
- **H1b — survives.** `ts 2.5 → 5` moves the whole-chart mean by 1.0 / 0.0 / 0.8 / 9.8 / 5.1 %
  (AU/GR3/US3E/JP34/GR4) — under 10 % on all five — and changes no PASS/FAIL verdict. The mean keeps
  improving to `ts = 10` on every chart (−1.3 / 0.0 / −1.0 / −20.2 / −5.9 %) and the price is the worst
  case: GR4APP12 `d0` max 799 → 1150 (ts5) → 1208 (ts10) m (+44/+51 %), JP34NC8G `ms700` 4121 → 5145 (+25 %).
- **H1c — survives for the hinge, partly for anisotropy.** `contourKinkHinges on` moves the mean by
  +0.7 / +1.8 + 1.2 / +1.5 / +0.2 % — under 2 % on all five, and systematically *worse*, not neutral — while
  it changes shape: AU439145's only unexcused break disappears (53.1° → 0, `maxTurn10` 53.1 → 47.8),
  GR3CFQQK `maxTurn10` 45.4 → 31.5, US3EC08M 34.8 → 27.4, but JP34NC8G's worst unexcused break worsens
  107 → 123°. `anisoGain 3` reaches −4.4 % (JP34) and −3.5 % (GR4); `anisoGain 0` +2.8 % (GR4), so < 2 %
  holds on 2–3 of 5 depending on which sign is tested.
- **H1d — survives.** Lowering the cap to 150 m: −3.2 % (GR4, bind 0.995), −12.8 % (JP34, 0.955), +1.2 %
  (GR3, 0.667). Raising it to 700 m: +0.7 % (GR4), +0.7 % (JP34). It is also the only single control that
  breaks a chart that otherwise passes — GR3's crop PASS → 73° (ms150) and → 52° (ms700) — and GR4's `d0`
  worst rises 799 → 1047 / 1064 m.
- **H1e — refuted on position; it is a smoothness lever.** `power 0.8` vs `1.5` moves the mean by
  0.7 / 1.9 / 2.3 / 0.6 / 0.0 % (AU/GR3/GR4/JP34/US3E), p95 by up to +4.3 % (GR3, 258.6 → 269.7 at 0.8).
  Smoothness moves instead: JP34NC8G's worst unexcused break 103.4° (0.8) → 85.8° (1.5), GR3's 40.2° →
  47.3°.
- **H1f — refuted as a general claim; it is the population rule again.** GR4APP12's representative crop
  passes at *every* `ts` while its #201 bend crop passes only at `ts = 2.5`; JP34NC8G's crop fails at every
  variant while its whole-chart mean improves 20 % at `ts = 10`. Crop smoothness and whole-chart position
  are two populations, reported separately here; neither is evidence for the other.

---

## H2 — Which chart-derived scale governs `tensionScale` and `maxSpacingM`

- **Rivals:** (a) bracket-strip width `w`; (b) chart sampling density (sounding NN / contour link);
  (c) our own mesh median edge (today's `ts · medianEdge`); (d) the **local** distance from the hidden
  rung to its bracketing source contours (a per-sample field, not a chart average).
- **Predictions (written 18:20 MSK):** H2c → per-chart `ts*` in [1.5, 5] on ≥ 4 of 5 charts and its spread
  follows `medianEdge`; H2a/H2b → `ts*` correlates with width / sampling instead.

### Readings

1. **Chart constants do not order the response.** `medianEdge` spans 83–317 m and `L_t(ts=2.5)` spans
   208–792 m, but the largest mean improvement with longer tension (JP34NC8G −20 %) and the largest
   worst-case damage (GR4APP12 +51 %) sit on adjacent `medianEdge` values (121.5 vs 83.0 m), while
   US3EC08M (`medianEdge` 317 m) is the least sensitive (−1.0 % mean, +14 % worst). Strip width and
   sounding spacing give no monotone order either (GR4 width 1349 < JP34 3124 with opposite worst-case
   signs). **H2c refuted; H2a/H2b unsupported at chart scale.**
2. **The local strip width orders it** (`scripts/worst_sites.py`, `tables/local_scale.txt`, panel B).
   Base vs `ts = 10`, sample by sample on the frozen direction-1 population, **bracketed rows only**
   (the rows that actually have both bracketing contours; 45–65 % of the frozen rows):

   | chart | bracketed rows | p50 width m | share of \|Δdev\| above p50 | mean \|Δdev\| per width bin 0–250 / 250–500 / 500–1k / 1–2k / 2–5k / >5k m | relative \|Δdev\|/dev, same bins |
   |---|---:|---:|---:|---|---|
   | GR4APP12 | 10873/18410 (0.59) | 1349 | 75 % | 1 / 3 / 6 / 18 / 32 / – m | 0.02 / 0.08 / 0.07 / 0.15 / 0.27 |
   | JP34NC8G | 15738/35166 (0.45) | 3124 | 80 % | 0 / 2 / 7 / 24 / 70 / 107 m | 0.01 / 0.02 / 0.05 / 0.08 / 0.15 / 0.26 |
   | US3EC08M | 44560/68188 (0.65) | 1762 | 92 % | 0 / 0 / 1 / 6 / 25 / – m | 0.00 / 0.00 / 0.01 / 0.02 / 0.05 |
   | AU439145 | 57090/109747 (0.52) | 608 | 89 % | 0 / 2 / 11 / 19 / – / – m | 0.00 / 0.04 / 0.08 / 0.10 |
   | GR3CFQQK | 20677/44837 (0.46) | 688 | 89 % | 0 / 1 / 3 / 5 / 3 / – m | 0.00 / 0.02 / 0.03 / 0.06 / 0.04 |

   The absolute and the *relative* effect both rise with local width (GR4 0.02 → 0.27, JP34 0.01 → 0.26),
   so this is not "wide strips merely carry bigger errors" — the same tension change moves a wide-strip
   sample a larger fraction of its own deviation. GR3's last bin flattens (3 m, 0.04) and GR4/JP34 dip
   between bins: the trend is monotone in the 0–5 km range, not everywhere.
3. **Every chart's worst place is in a wide strip.** GR4APP12's worst sample sits at width 5224 m (its
   bracketed p50 is 1349 m), JP34NC8G's at 15 413 m (p50 3124 m), US3EC08M's at 19 576 m (1762 m),
   GR3CFQQK's at 5549 m (688 m), AU439145's at 5004 m (608 m). The floor there is structural: `ts = 10`
   moves GR4's worst sample 690.1 → 682.9 m (1 %), US3E's 19 225.1 → 19 224.0 m (0 %).
4. **The two #201 sites are the same local variable, at values their charts do not separate.** Local
   bracket width at the site (direction-1 rows within 4 km of the crop centre) and the length that each
   site demands:

   | site | local width p50 | L_t at the best `ts` | L_t / width | verdict there |
   |---|---:|---:|---:|---|
   | GR4APP12 100 m bend, crop centre (30807, 36365) | 2135 m | 207.5 m (`ts 2.5`) | 0.097 | the only passing value: 0° vs 52.4° (ts1), 157.2° (ts5), 89.0° (ts10) |
   | JP44MONC 10 m shelf, crop centre (11136, 11839) | 10 531 m | 841 m (`ts 10`) | 0.080 | never passes: 115.9° (ts2.5), 133.1° (ts5), 102.4° (ts10); best seen 54.9° with `ms=100` (L_t 466 m, ratio 0.044) |

   The site-level ratios that work sit in one band (0.08–0.10) while the *chart-average* widths differ by
   only 1.8× — so a rule keyed to the chart average cannot place `L_t` correctly, while a rule keyed to
   `w(x)` can, in principle: a constant `c ≈ 0.07–0.09` would put GR4APP12's bend at its only passing
   length and JP44MONC's shelf at its best observed length. That constant is **not yet verified**: JP44's
   shelf site never passes at any tested setting, so `c` cannot be pinned from these runs (forbidden to
   conclude more than the data shows).

### Verdict (H2)

The scale that governs how much a tension-length change does — and therefore the operand
`tensionScale`/`maxSpacingM` must depend on — is the **local bracket-strip width `w(x)`**, a field, not a
chart constant: inside one chart it spans ~30 m to > 15 km (GR4APP12's worst sample at 5224 m against a
bracketed p50 of 1349 m; JP34NC8G at 15 413 m against 3124 m). A single global `L_t =
tensionScale × medianEdge` cannot follow it, which is why one `ts` serves neither #201 site; the
site-level evidence is consistent with one constant `L_t/w ≈ 0.08` but does not establish it.
**H2d survives; H2a/H2b/H2c refuted.**

Form for the follow-up ticket (not implemented here): `L_t(x) = clamp(c · w(x), k_min · medianEdge,
k_max · medianEdge)` with `w(x)` the local distance to the two bracketing source contours, `c` calibrated
on the tune split and then verified blind on #167; `maxSpacingM(x)` bounded by `w(x)/n`. The solver
already builds a per-vertex density field from local source spacing (`buildDensityField`), so the operand
exists; the tension length is the remaining global scalar.

---

## H3 — Blind (no-answer) rule on the #167 hold-out split

- **Rivals:** H3a some chart-derived rule passes every hold-out chart and stays within 2 % of the default's
  whole-chart mean; H3b it does not (a chart constant cannot express `w(x)`); H3c no rule beats the default
  by more than noise.
- **Candidate rules (operands: `w` = strip-width p50, `s` = sounding NN p50, `medianEdge` from a base
  solve; `scripts/rules.py`).** Caveat: `medianEdge` is a property of *our own mesh at the default
  parameters*, computed from chart content only — it is answer-free but not purely chart-only.**
  - **R1 "length-scale":** `ts = clamp(0.25·w / medianEdge, 2, 8)`, `maxSpacingM = clamp(w/6, 50, 350)`.
  - **R2 "cap-only":** `ts = 2.5`, `maxSpacingM = clamp(w/6, 50, 350)`.
  - **R3 "sampling":** `ts = clamp(0.4·s / medianEdge, 2, 8)`, `maxSpacingM` unchanged.
    *(Amended from `4·s` to `0.4·s` at 18:40 MSK before any sweep row was read: `4·s` would put `L_t` at
    2–3 km on the dense charts, i.e. it would not be a rival worth a run. The operand is unchanged.)*
- **Selection on the tune split (the tuning side, allowed).** R1 and R2 lower GR3CFQQK's cap to 115 m and
  break its crop (PASS → 73° / 71°); R1's `ts` (2.0–6.4) moves GR4/JP34 position while the crop verdicts
  stay as at base. **R3 changes no PASS/FAIL verdict on any of the five tune charts** and moves the mean by
  −0.8 / 0.0 / −0.7 / −1.6 / −0.2 % (AU/GR3/GR4/JP34/US3E) — but it is *not* a no-op on shape: JP34NC8G's
  worst unexcused break 107.0 → 175.0° and AU439145's 53.1 → 74.7° (spikes 1 → 3). R3 is still the only
  candidate that breaks nothing outright, so it is the rule taken to the blind pass, with R1 run on the
  two new charts for the record.
- **Blind pass (12 hold-out pairs; `data-local/205/{hold_base,hold_R3,hold_R1new}`,
  `backlog/glm/205/tables/holdout.tsv`).** 12 rows are 7 distinct surfaces.

| chart (pairs) | default: d1 mean / unexcused breaks, worst | R3: d1 mean / unexcused, worst | R3 `ts` |
|---|---|---|---|
| **NO3B1208** (3, new chart) | 453.3 / 4, 117.7° (`FAIL(spikes50+…)`) | **433.1 / 0**, still `FAIL(wiggleRatio)` | 7.31 |
| **JP44MONC** (2, new chart) | 88.5 / 19, 165.7° | **89.2 / 3, 98.2°** | 2.85 |
| GR3CFQQK (1) | 86.7 / 0, PASS | 86.7 / 0, PASS (`maxTurn10` 45.4 → 50.0) | 4.23 |
| GR4APP12 (1) | 120.6 / 0, PASS | 119.7 / 0, PASS | 2.64 |
| JP34NC8G (1) | 410.6 / 28, 107.0° | 404.0 / 33, **175.0°** | 2.84 |
| AU439145 (2) | 153.4 / 1, 53.1° (spikes 1) | 152.2 / 1, **74.7°** (spikes 3) | 3.78 |
| US3EC08M (2) | 604.3 / 0, `FAIL(wiggleRatio)` | 603.1 / 0, `FAIL(wiggleRatio)` | 2.77 |

  R1 on the two new charts: NO3B1208 457.6 / 2, 54.7° (cap 53 m saturates the node budget, 29 381 free);
  JP44MONC 86.8 / 1, 81.5° (`ts 6.75`) — better smoothness on JP44 than R3, but R1 already broke
  GR3CFQQK's crop on the tune side, so it is not a candidate either.

- **Verdict: H3b survives; H3a and H3c refuted.** R3 clears the two genuinely new charts' unexcused-break
  counts (4 → 0 on NO3B1208, 19 → 3 on JP44MONC) at −4.4 % / +0.8 % mean, but it worsens the worst
  unexcused break on two already-tuned charts (JP34NC8G 107.0 → 175.0°, AU439145 53.1 → 74.7°) without
  turning any PASS into FAIL. Under the author's "zero visibly inadequate places" canon that is a
  regression, so **no rule from this family is promotable** and the product default stays as it is (#161).
  The failure mode is the one H2 predicts: a chart-constant `ts` cannot express a per-place strip width.

---

## Critic pass (independent blind reviewer, two calls, fresh contexts)

- **Call 1 (blind):** the reviewer was given the question, the raw TSVs/records, the scripts and the
  measurer source, and was forbidden to open `LEDGER.md`, `GALLERY.md` or `tables/*.md`. Its independent
  answers: (1) all controls except `depthPower` are sensitive, none has one corpus-serving value; (2)
  chart constants (`medianEdge`, sounding spacing) do not separate GR4APP12 from JP44MONC while
  `stripW_p50` does, and the |Δdev| mass sits in wide local strips, so the operand must be local strip
  width; (3) no rule improves the hold-out without regression. It also flagged, unprompted: one crop per
  chart, pseudo-replication of the hold-out rows, the `maxSpacingM`/node-cap confound, a blank-flag
  `status.txt` for the first R3 wave, and a `tables/sites.md` column shift.
- **Call 2 (claim attack):** verdicts — **`narrowed`, accepted after the fixes below.** Its corrections,
  all applied in this revision:
  1. "Gate verdict is independent of `ts`" → verdict yes, *reason list* changes (AU ts1/ts10 add
     `maxTurn10`/`maxTurn3`; US3E ts1/an0 add `maxStickTurn`); scope is one crop and four ts values.
  2. The 65/77 % shares mixed non-bracketed rows into the p50; recomputed on bracketed rows only (75 / 80 /
     89 / 89 / 92 %), "rises monotonically" deleted, and the relative |Δdev|/dev column added to answer
     "is it only scale of error" (it is not).
  3. NO3B1208 is 4 → 0 unexcused breaks (5 was `spikes50`); AU439145 is 1 → 1 unexcused with the worst
     53.1 → 74.7° and spikes 1 → 3 (the first revision claimed 1 → 3 unexcused).
  4. AU439145 ragged cells in the crop-gate table (`P` where `iso_quality` prints `FAIL(maxStickTurn)`)
     corrected; the table is now generated from `tables/tune.tsv`, not typed.
  5. "Both representative crops pass at every ts" was false for JP44MONC (its own crop fails with 19
     unexcused breaks); H2.4 rewritten, and the site ratios `L_t/w` added — which the reviewer itself
     proposed as decidable now, and which upgrades the H2 answer from "no constant exists" to "one
     constant is consistent with the site data but unverified".
  6. `depthPower` claim scoped to the mean (GR3 p95 +4.3 % at 0.8).
  7. GALLERY: JP44MONC has no `ts = 1` run — the two site curves are not on one grid and are now labelled
     so.
  8. `tables/sites.md` regenerated after the header fix; the `hold_R3/status.txt` records two waves (the
     first, before `features.tsv` gained the two new charts, wrote blank flags); the quoted rows carry
     `L_t` 258.7 (JP44MONC, `ts 2.85`) and 1375.7 (NO3B1208, `ts 7.31`), which is the proof the flags were
     applied in the final wave.

---

## Side findings (reported, not fixed here)

1. **`iso_quality` prints a header that disagrees with its own row format** when the scored sample is empty
   or carries no breaks: the header comes from `headerLine(breakCtx.valid)` while each row is printed from
   that metric's `hasBreakField`, so a `FAIL(empty_recon)` row is emitted in the wide no-field layout under
   the field header and its columns shift by two. Verdicts are unaffected (the gate is computed from the
   metrics); only reading/scraping is. Fix proposal: choose the header from the rows actually printed, or
   always print the field header and pad absent fields. Found while parsing JP44MONC's empty #201-site crop.
2. **`maxSpacingM` cannot be swept as a single factor at the default node budget.** `maxFreeNodes = 40000`
   is 78–95 % consumed at the default on four of five tune charts, so `ms = 150` yields 36 073 (GR4,
   +0.4 %) and 36 869 (JP34, +0.1 %) free nodes instead of the ~4× a 150 m cap implies: the spacing is
   scaled back up by the node cap, and the measured "150 m" point is really "the cap after saturation".
   A future `maxSpacingM` rule must be measured with the node budget raised, or expressed as a cap on free
   nodes per strip rather than as a spacing.
3. **Direction 0 is not one population across variants** (GR4APP12: 15 992 rows at base, 16 549 at ts10).
   Its mean/p95/worst are diagnostics here, never compared across variants without the row counts.
4. **The default hidden rung of JP44MONC is 5 m, not the 10 m of #201.** At the #201 site `(11136.15,
   11839.27)` the 5 m reconstruction has zero segments inside the crop, so the measurer returns
   `FAIL(empty_recon)` — correctly (an empty sample is never a pass). The #201 contrast reproduces only
   with `--holdout 10`, which is not the level the promotion bench scores.

---

## Open questions, ranked by the decision they affect

1. **Per-vertex tension length `L_t(x) = clamp(c · w(x), …)`** (and `maxSpacingM(x)`), replacing the global
   `tensionScale × medianEdge`. The only form consistent with H2; it is a §1.1 control change and needs its
   own ticket plus a hold-out promotion report (#161). `w(x)` is already computed per vertex (density field
   from local source spacing); `c ≈ 0.08` is the site-consistent starting value, to be calibrated on the
   tune split and then verified blind. Filed as **#213** (renumbered from #206 when that number was taken).
2. **The structural gate failures are the next product blocker, not tension:** AU439145 `maxStickTurn`,
   JP34NC8G (five reasons incl. `wiggleRatio`), US3EC08M `wiggleRatio` fail under every variant of every
   control here — no control value turns them into a PASS. They are mesh/face artifacts, the territory of
   #203/#204.
3. **`maxSpacingM` needs the node budget decoupled** (side finding 2) before anyone tunes it.
4. **The corpus split has no JP-shelf chart and only two hold-out charts of its own.** JP44MONC's own
   crop fails the gate at the product default (19 unexcused breaks), yet `corpus/tune.txt` contains no
   JP-shelf coarse chart; a re-cut split should include one.
