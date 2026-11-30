# 124 — Second synthetic variant: decimate a real chart, reconstruct, score vs its own dense TIN

**Status:** new · **Author steer:** 2026-07-12 ("сделай задачу … взять очень подробную карту,
построить по ней ТИН считая его truth, потом карту проредить — убрать некоторые изобаты и сандинги,
построить по ней наив и потом пытаться сделать гео. это как второй вариант синтетики") · **Owner:** —

## 1. Context and goal

We validate the interpolator two ways. **Variant 1 (fabricated fixture)** — the analytic v2 seabed
(`src/seabed_verif.*`, scene `buildLabScene("v2")`): a *controlled* test with a known analytic answer
**everywhere**, where we dial exactly the feature we want (Dean nearshore, dredged channel, one bank,
one pit, an offshore shelf-break slope) and know what recovery must return. **Variant 2 (this task)**
— *uncontrolled but real morphology*: take a **very detailed real chart**, treat its full TIN as the
truth, **thin** it (drop some isobaths and soundings), rebuild naive from the thinned chart, run geo,
and measure how well each reconstruction reproduces the detailed chart's own surface. Variant 2 answers
the question Variant 1 cannot: *does the method recover real removed chart detail, not a synthetic one
we designed to be recoverable?*

This is legal clean-room: the real NOAA ENC charts in `data/enc/` are **public input data** (the whole
project runs on public data). We are not importing any proprietary *method* — only using published
chart data as input and truth. Keep it that way.

## 2. The idea, precisely

```
full = readChart(detailed real chart)          # dense: many soundings + several isobath levels
truthMesh = buildMeshFromChart(full)           # TIN over ALL of it  ->  the "truth" surface
thin = decimate(full)                          # DROP some isobaths (whole levels/lines) AND some soundings
naiveMesh = buildMeshFromChart(thin)           # naive surface from the thinned chart
# predict on naiveMesh: naive = baryDepth, geo = geomorphDepthAt, (hss, case1 = zByRule)
# TRUTH at any (x,y) = sample truthMesh (baryDepth in its containing face)
# score: over a dense sample set, |predict - truth| for naive vs geo, focused where detail was removed
```

The test **bites** where information was removed: between two dropped isobaths, and at held-out
soundings. There the thinned naive is a coarse linear guess and the truthMesh still carries the removed
detail — so the gap is exactly what geo must bridge. Report whether geo closes that gap better than
naive, per regime.

## 3. Relationship to what exists — extend, don't duplicate

`tools/case1_cv.cpp` already does **half** of this: it holds out every k-th **cartographic sounding**
(`splitSoundingsFold`), rebuilds the mesh without it, predicts naive/geo/hss/case1 at the held-out
location, classifies bank/pit/slope (`classify(truth,naive)`), and reports per-class mean|err|. Reuse
that spine verbatim. **What is NEW in this task, and must be added:**

1. **Contour hold-out** — case1_cv thins only soundings. Add dropping **whole isobaths** (a level, or
   a polyline), so real gaps open between contours. This is the heart of the author's idea.
2. **Dense-TIN truth** — case1_cv has no truth on a real chart (it scores only *at* held-out
   soundings, using the sounding's own charted depth). Here the truth is `buildMeshFromChart(full)`
   sampled **anywhere**, so we can score across the whole removed-detail region, not only at points.

Do NOT fork case1_cv's prediction/classification code — factor the shared part if needed (one shared
helper), per the repo's no-duplication rule (archcheck `--duplication`).

## 4. Glossary (for an executor new to this repo)

- **SparseChart** (`src/chart.h`) — parsed chart: `contours` (each a `level` + `segments`) and
  `soundings` (each `pos` grid-int, `depth`, `role`). `readChart(path)` parses the ASCII `.chart`
  format in `data/enc/*.chart` (`CONTOUR <level> <nsegs>` blocks, `SOUNDING <n>` blocks).
- **Stage4Mesh** (`src/stage4.h`) — the built TIN + DCEL + naive/geomorph surfaces.
  `buildMeshFromChart(chart)` is the one call that ingests a chart into a mesh.
- **naive** — `baryDepth(mesh.tin, face, p)`: linear (barycentric) depth on the TIN. The baseline.
- **geo** — `geomorphDepthAt(mesh, wf, face, p)`: the geomorphology estimator surface (the thing under
  test). `wf = buildWallField(...)`.
- **truth (this task)** — `baryDepth(truthMesh.tin, locateFace(truthMesh.dcel, p), p)`: the full
  chart's own TIN surface. A *proxy* for the seabed (piecewise-linear between real chart vertices), not
  ground truth — see §7 honesty caveat.
- **held-out / decimation** — the chart data we removed and now ask the method to reconstruct.
- **промер (check sounding)** — the named measurement that decides pass/fail. This task's промер is
  §6. A task without a named промер is under-specified (memory `task-needs-check-sounding`).
- **regime** — bank (truth shallower than naive), pit (deeper), slope (within ±0.5 m). Same
  `classify(truth, naive)` split as case1_cv.

## 5. Architecture — what to build

New tool `tools/decimate_cv.cpp` (thin CLI; logic reuses existing modules — no geometry in the tool):

```
decimate_cv <chart> [--drop-levels K] [--fold-soundings K] [--grid N] [--seed S]
```

- Parse `full = readChart(chart)`; `truthMesh = buildMeshFromChart(full)`.
- `thin = full`; then:
  - **contours:** drop every K-th contour level (deterministic, by sorted-level index — NOT by hash
    order; determinism is a repo invariant). Default `--drop-levels 2` = drop every other level.
  - **soundings:** `splitSoundingsFold(full.soundings, foldK)` → keep `split.input`. Default
    `--fold-soundings 5`.
- `naiveMesh = buildMeshFromChart(thin)`; `wf`, `ll`, `env` as in case1_cv (dummy TruthField — the
  predictors never read it; the truth here is truthMesh, sampled by the tool).
- **Score** on two sample sets:
  1. **held-out soundings** (as case1_cv) — per regime mean|err| naive vs geo vs case1.
  2. **removed-contour band** — sample a dense grid (`--grid N`, default 200×200) over the chart bbox;
     keep samples whose truth depth lies *between* a dropped level and its kept neighbours (i.e. in the
     gap the dropped isobath used to articulate); per regime mean|err| + max|err| naive vs geo.
- Print a deterministic report (no plotting; numbers are the eye — memory `gate-is-3d-viewer`:
  vector/numeric, not raster). Include worst-regression coords (like `case1_field`) so a bad node is
  addressable, not just an average.

Keep the tool ≤ ~120 NLOC (lizard fn ≤30 NLOC/CCN≤15). Split shared prediction with case1_cv into a
small helper if the duplication check flags it.

## 6. The промер (verification instrument) and DoD

**Промер:** `decimate_cv <chart>` on the chosen detailed chart, reporting, per regime (bank/pit/slope)
and for BOTH sample sets (held-out soundings, removed-contour band): `n`, mean|err| and max|err| for
naive / geo / case1 against the dense-TIN truth, plus the single worst geo-vs-naive regression with its
world coords.

**Definition of Done (do not soften — same quantifier as the intent):**
- [ ] `decimate_cv` runs on ≥1 real detailed chart from `data/enc/`, holding out **both** whole
      isobaths AND soundings, and reports the §6 промер. (Holding out only soundings = NOT done; the
      contour hold-out is the point.)
- [ ] Deterministic: same chart + same flags → byte-identical report (no wall-clock, no hash-order,
      no unseeded randomness).
- [ ] An invariant test `tests/decimate_cv_test.cpp`: the decimation actually removes the requested
      levels/soundings (counts drop as asked); the truth sampler reproduces a *kept* vertex's charted
      depth exactly (zero deviation at retained nodes); determinism.
- [ ] A one-line honest verdict written by the AGENT (not computed by the tool — canon #100): on this
      real chart, does geo reconstruct removed detail better/worse/equal to naive, and where. Record it
      in this task file's session log and in `docs/JOURNEY.md`.
- [ ] Numbers cross-checked against `case1_cv` on the same chart (the sounding-hold-out rows should be
      consistent with case1_cv's) — a sanity anchor.

## 7. Honesty caveats (state these in the report; do not over-claim)

- The truth is a **TIN over sparse real chart data**, piecewise-linear between real vertices — a proxy,
  not measured seabed. Between removed vertices it carries only the *kept* neighbours' linear blend, so
  the score is "reconstruct the detailed chart's own surface from the thinned chart," NOT ground-truth
  fidelity. A geo win here means geo recovers chart-consistent detail; it is not a bathymetric truth
  claim (BRIEF.md §5 advisory framing).
- Alternative truth worth noting (open decision, §8): a real **dense DTM** (`data/real_truth.grid`,
  `data/emodnet_trench.tif`) as truth instead of the chart's own TIN — closer to real seabed, but not
  co-registered with these ENC charts, so alignment is a separate problem. The author's framing is
  chart-TIN-as-truth; start there.
- If any coverage is capped (top-N samples, one chart only, a regime with n=0), `log()`/print it —
  silent truncation reads as "covered everything" when it didn't (memory `close-own-tails`,
  worst-case-not-average).

## 8. Open design decisions (recommended defaults — author may override)

- **Which chart:** the most detailed harbour-scale sheet (most soundings + several *metric* isobath
  levels + small area). Candidates from the `data/enc/` scan: `US409890` (5616 soundings, levels
  0/5/10/20/30/50/100/200/500/1000), `US409860` (3028; 0/5/10/20/30/50/100/200/1000). Executor
  measures extent/density and picks; record the choice and why. (Fathom-only sheets like US3AK* are
  overview/deep — fewer, wider contours; less suitable.)
- **Contour hold-out unit:** drop whole **levels** (default) vs individual polylines. Levels first —
  it opens clean, interpretable gaps.
- **Drop fraction:** every 2nd level, every 5th sounding (defaults above). Tune so the gap is wide
  enough to matter but the chart stays reconstructible.
- **Truth:** chart's full TIN (author's framing) first; DTM-as-truth is a later extension.

## 9. Guardrails (memory `preserve-intent-when-authoring-tasks`, #110/#111)

- The DoD keeps the intent's quantifier: **both** isobaths and soundings held out; a **named промер**;
  a **green invariant test**; determinism. Do not quietly narrow to "soundings only" or "one regime."
- Do not soften the honesty caveats away to make a win look like ground truth.
- Reuse case1_cv's spine; do not paste a second copy of the predict/classify code.
- This is a *measurement* task — the verdict is the agent's, written by looking at the numbers, not a
  threshold the tool prints.

## Session log

| # | chart | drop | sample set | regime | naive | geo | case1 | verdict (agent) |
|---|-------|------|-----------|--------|-------|-----|-------|-----------------|
|   |       |      |           |        |       |     |       |                 |


## Verdict (2026-11-30 — FOLDED into #145 / #147)

CLOSED (folded). Real-chart contour + sounding hold-out validation is absorbed into **#145**
(`backlog/completed/145_strip_view_and_hidden_isobath_bench.md`, upgraded to measure direct plan-view
polyline offset against the held-out S-57 contour rather than only `truthMesh` grid averages) and
used as the real-data acceptance benchmark in **#146–#148**. Moved to `backlog/completed/` to avoid
duplicate execution.
