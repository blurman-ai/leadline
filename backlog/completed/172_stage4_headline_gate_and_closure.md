# 172 — Stage-4 headline gate and stage closure

- Stage: 4
- Module: GATES / VALIDATE
- Complexity: medium — tools/headline_real.cpp / plot scripts, two real charts + trench_80
- Depends on: #164, #166, #170, #171
- Blocks: #173, #174
- Wave: 4 (start when every "Depends on" ticket is merged)
- Touches: tools/headline_*.cpp, tools/plot_headline*.py, gates/MANIFEST.md (append), src/densify.cpp (default flag, only if #170 promoted), STATUS.md
- Executor: agent + author eyeball verdict
- Filed: 2026-12-08 (audit of the week 2026-11-30 … 2026-12-07)

## Goal
Close Stage 4 with the figure BRIEF §6 asks for: naive vs reconstruction vs real seabed (three panels) with confidence visible, on one synthetic-from-DTM chart (trench_80) and two real ENC pairs.

## Why (evidence)
STATUS still lists *product closure: 085 visual probe gate · 083 thalweg* and *validation/story* as open, and the only committed Stage-4 gate is the honest negative `stage4_honest_geomorph_vs_naive.png` from June. Stage 5 is gated on Stage 4's image by the project's own rule.

## Scope
- Panels: source chart, naive P1 isobaths, product surface isobaths (+ confidence hatching), truth isobaths; one cross-section strip under each.
- Numbers in the caption: shape geomean and guard from #170.
- Author verdict recorded in gates/MANIFEST.md.
- If #170 promoted tension: flip the `densify` default here, update STATUS.

## Definition of Done
- [ ] Author eyeballs and accepts; STATUS moves to Stage 5.

## Rules
Work in branch `t/172-*` (own worktree). Stay inside **Touches**; if you must edit another file, say so in the PR. Rebase on `master` before the PR; ctest + lint green. Close per backlog/README.md (move to completed/ with How it works / Diagnostics).
Clean-room, TIN-only, exact predicates, advisory framing — AGENTS.md §1–§6 apply unchanged.


---

## Audit/orchestrator note (2026-12-08)

**This ticket is OPEN.** It was prematurely moved to `completed/` in the agent's first wave of
commits; the move was repaired forward because both human decisions below are still pending. The
"How it works / What controls it / What it connects to / Diagnostics" sections are kept in place as
the agent-portion evidence documentation and become final when the ticket closes after the author
verdicts. The Definition of Done is explicitly **not** satisfied: the author has not eyeballed the
figure, and STATUS.md must not move to Stage 5 until that happens.

**Both human gates are explicitly PENDING and are not invented here:**

1. **Author eyeball verdict on the Stage-4 headline figure** — the Definition of Done. The figure
   `gates/stage4_headline.png` is produced and registered in `gates/MANIFEST.md` with verdict marked
   PENDING; STATUS.md does **not** move to Stage 5 until the author accepts.
2. **Author #170 promote/keep-opt-in/reject decision** — #170 was reopened because this decision is
   still pending. The conditional scope item "if #170 promoted tension: flip the `densify` default"
   is therefore **not performed**: the `canonical` default frozen by #161 is untouched, and
   `src/densify.cpp` is unmodified.

## How it works

`tools/headline_stage4.cpp` (new gate tool, C++ — owns all geometry) builds, for one scene, the naive
P1 reference surface and the #161 registry-selected product surface (`canonical` default) through
`buildSurface`, then exports plot rows: the charted source contours/DEPARE/land/walls/soundings, both
synthetic-isobath sets (with the #171 per-segment mean/min confidence on the product set), truth
isobaths, and one diagonal cross-section sampled through naive/product/truth plus product confidence.
Truth is scene-dependent: for the synthetic-from-DTM scene (`trench_80`) it is the held-out
EMODnet-derived grid (`tests/fixtures/real/trench_80.grid`); for the real ENC crossband pairs it is the
overlapping fine Band-5 cell triangulated as a TIN and affine-mapped into coarse-chart metres from the
two charts' GEOREF headers. The crop window is truth-coverage-derived: an 8 km square centred on the
median truth sounding, clamped inside truth bounds, so all four panels share exactly the same frame.

`tools/plot_headline_stage4.py` (plotting only) draws the closure figure: one row per scene, four
panels per row — source chart | naive P1 isobaths | product isobaths | truth isobaths — with one
cross-section strip under each panel. Product isobath segments with mean confidence below 0.55 are
drawn dashed with a hatch overlay (the BRIEF §0.5 hatching language); the product strip additionally
shows the confidence profile as a filled band. The figure caption quotes the frozen #170 corpus
numbers verbatim: shape_geomean=0.9474 CI[0.8515,1.0264], guard_geomean=0.9152, guard_worst=1.0660,
with the note that tension is not promoted and the author decision is pending.

Scenes in the committed figure: `trench_80` (synthetic-from-DTM, interval 1 m / max-depth 300 m —
the scene spans 160–280 m, so the 50 m product default cap would emit nothing), and two real ENC
crossband pairs from the frozen #167 corpus with the strongest truth-sounding overlap
(GR3CFQQK→GR5QQK01 snd n=2089, US3EC08M→US5BALAD snd n=624) at product defaults (interval 1 m,
max-depth 50 m). Every scene uses the same naive/product parameter set, so panel pairs are
apples-to-apples.

## What controls it

- `--chart` / `--truth-chart` / `--truth-grid` select the scene; `--surface` selects the registry
  method (default `canonical`, the frozen #161 default); `--interval` / `--max-depth` are the densify
  slicing parameters (product defaults 1 m / 50 m; trench uses 1 m / 300 m because of its depth range);
  `--window-m` overrides the crop size (default 8000 m, clamped to truth coverage).
- Nothing here changes the pipeline: the exporter only reads charts and calls `buildSurface`. The
  product default flip stayed conditional on the pending #170 author decision and did not happen.

## What it connects to

- #161 surface registry (`buildSurface`, `canonical` default) — both panels come from the same
  registry path the CLI uses.
- #171 confidence on isobaths (`IsoSeg.meanConfidence/minConfidence`, `ConfidenceField`) — the product
  panel's hatching and the strip's confidence band are those exact values, not a recomputation.
- #170 tension gate — caption numbers quote `backlog/glm/tension_gate/REPORT.md`; the promotion
  decision itself is pending with the author.
- `gates/MANIFEST.md` — the figure is registered there as the Stage-4 closure gate candidate,
  verdict PENDING. It replaces the historical diagnostic `headline_analytic.png` row once accepted.

## Diagnostics

- Row-level self-check exported per scene (`STATS` lines): segment counts per panel, node counts
  naive vs product, inserted-vertex detail, confidence mean/min/low-fraction, profile coverage.
- Skeptic pass performed during construction: on the PRE-#191 canonical the exported naive and
  product isobaths on GR4APP12/US3EC08M were byte-identical in height; traced not to an exporter bug
  (meshes differ) but to pre-#191 height evidence. Post-#191 refresh measurements on the SAME
  deterministic scenes: trench_80 zn≠zp at 240/241 profile samples (max 2.43 m), GR3CFQQK 18/164
  (max 10.03 m — the broad depression/pit is visibly nonzero in the product panel and strip),
  GR4APP12 68/132 (max 1.54 m, previously 0/132). Confidence hatching remains visible
  (GR3 low-confidence segment fraction 0.139, GR4 0.032).
- Validation run: `ctest --output-on-failure` 2/2 suites green on the Debug build; `clang-format` and
  `cppcheck` clean on the new tool (tools/ files are outside the `scripts/lint.sh` src/tests scope by
  the script's own design, so both were run explicitly).
- Performance note: pre-#191 the synthetic-isobath tail cost tens of CPU-minutes per real scene;
  after the #191/#193 wave the same export takes seconds (GR3 naive-surface 8.1 s + product-surface
  12.0 s cpu), so the performance concern is obsolete on the current head.


## Evidence refresh note (2026-12-08, post-#191)

The first evidence render measured the pre-#191 canonical. After #191 (derivative height-evidence
contract) changed canonical materially — insertion heights are now mostly non-P1 (`tension-heights
nonP1 386/389` on trench_80, dean-sourced) — the figure was regenerated on the post-#191 canonical at
integration head `13751b3`. Same deterministic scene set, windows, crop, and display thinning as the
first render; naive/product/truth share each fixed window. The caption no longer quotes the frozen
pre-#191 #170 corpus numbers as current: #170 is being rerun on the new canonical, so the caption line
reads PENDING REFRESH until that evidence exists. The author eyeball verdict remains pending.


## Evidence refresh note (2026-12-09, post-#192 typed walls)

Regenerated on post-wall head `d3418b7` ON LEGACY UNTYPED INPUTS (the crossband .chart files in
data/enc predate typed-wall ingest — claim below is scoped to legacy inputs only, see the typed-input
correction note after it). Skeptic measurement on those legacy inputs: the exported rows are numerically
identical to the post-#191/pre-wall export on all three scenes at print precision — only the META
git_describe and the wall-accounting format in `STATS product_detail` differ (`wall zero-datum
15535/15535` → `wall-nodes 16000` on GR3; tiny allocation shifts coarse-topo 4060→4061 on GR3 produce
no measurable height change). Reason: wall nodes were already pinned to zero datum pre-#192 on these
charts, so typed walls are a semantic/classification change that does not move the measured surface in
these windows. zn≠zp divergence is unchanged: trench 240/241 (max 2.43 m), GR3 18/164 (max 10.03 m —
broad depression remains visible), GR4 68/132 (max 1.54 m). Caption still PENDING REFRESH — no
authoritative post-wall #170 corpus numbers exist yet. Author eyeball verdict remains pending.


## Evidence correction note (2026-12-09, typed inputs)

Orchestrator correction: the crossband `.chart` inputs were legacy untyped, so the previous post-wall
identity measurement covered only post-wall CODE on legacy converted inputs, not typed-wall ingest
semantics. Corrected: all four cells (GR3CFQQK, GR5QQK01, GR4APP12, GR5V6K02) were re-converted from raw
`.000` with the current typed `tools/enc_to_chart.py` into worktree-local `data-local/crossband_typed/`
(converter needs pyogrio; a throwaway venv was used). Typed WALL records verified: GR3CFQQK 366 COASTLINE,
GR4APP12 303 COASTLINE, GR5QQK01 140 COASTLINE + 5 QUAY, GR5V6K02 40 COASTLINE — the type field is present
throughout (`WALL COASTLINE 0 9` vs legacy `WALL 9`). Explicit legacy-vs-typed comparison on regenerated
rows: GR4APP12 byte-identical; GR3CFQQK differs only in truth-cell planimetry at sub-metre print precision
(96 diff lines, all `PLAN TRUTH`); zn≠zp divergence unchanged (GR3 18/164 max 10.03 m, GR4 68/132 max
1.54 m). Properly scoped verdict: on these scenes typed-wall ingest does not measurably move the product
surface — the visible GR4/GR3 structures are unchanged. The figure was re-rendered on typed rows
(sha256 e35fa185…). Author eyeball verdict remains pending.


## Default flip and re-render on `tension` (2026-12-14, after #170's promotion)

The two human gates of the 2026-12-08 audit note are now partly resolved: gate 2 (#170 promote / keep /
reject) **is decided** — the author promoted `tension` with its #159 defaults on 2026-12-14 (`da0eacb`),
on the post-#196 hold-out gate (shape geomean 0.9207 CI [0.8347, 0.9876], guard geomean 0.9643, guard
worst 1.0022, 0 charts worse than +5%, rule=MET). Every earlier "the canonical default is untouched"
statement in this ticket is superseded by this section; gate 1 (author eyeball on the figure) is still
PENDING, so the ticket stays in `new/` and `STATUS.md` stays at Stage 4.

**What changed.**
- `surface::kDefaultSurfaceMethod` is now `Tension` (`src/densify.h`), committed as `f46ad9e`. `canonical`,
  `naive` and `strip` are unchanged and explicit; the CLI usage line, README example and the STATUS
  default statements follow. The registry test now asserts the promoted default, that the default name
  resolves back through the registry, and that `canonical`'s summary prefix is still registered.
- `gates/stage4_headline.png` regenerated on the new default over the fresh typed corpus
  (`/home/localadm/projects/leadline/data-local/crossband_typed_194`, #196) instead of the older
  `crossband_typed`. sha256 `961e1c949579dd7220851253810ef7f6361a9c12d6a2c31cd3d718251154e18e`, rows
  exported at `1760119`, same three scenes, same 8 km / 4 km / 3.5 km display crops, `--surface tension`
  written explicitly on every command so a later promotion cannot silently move this gate.
- Figure text: the caption quotes the promoting #170 numbers above; the legend and the product panel title
  read the surface name from the exported rows (`surface=tension`) instead of hard-coding "canonical".

**Промер (check sounding).** `scripts/check.sh` green (Debug build + ctest + lint). Default path measured
directly, no `--surface` flag: `leadline densify <GR4APP12> /tmp/gr4_default.iso 1.0 50` printed mode
`tension-adaptive`, nodes 46470→81239 (free 34769, nonP1 34606, wall 14711), and
`dangling_interior_ends=0 isobath_on_land=0`; the ISO2 header carries `META method=tension`. Row-level
`STATS` of the three figure scenes (same windows as the previous render):

| scene | source / naive / product / truth segments | naive→product nodes | confidence mean / min / low(<0.55) | zn≠zp profile samples |
|---|---|---|---|---|
| trench_80 | 472 / 1233 / 3585 / 4557 | 563 → 2083 (free 1520, nonP1 1508) | 0.801 / 0.262 / 11.9 % | 241/241, max 4.60 m |
| GR3CFQQK | 1428 / 16232 / 17623 / 74036 | 70165 → 102005 (free 31840, nonP1 31524, wall 16000) | 0.744 / 6.3e-5 / 18.4 % | 154/241, max 7.07 m |
| GR4APP12 | 586 / 8225 / 8151 / 20110 | 46470 → 81239 (free 34769, nonP1 34606, wall 14711) | 0.840 / 0.293 / 3.7 % | 121/241, max 3.83 m |

The product surface departs from naive P1 on half to all of the sampled cross-section, i.e. the panel is
not a relabelled P1 (the pre-#191 defect), and the hatching is drawn from the same `IsoSeg` confidence the
panels plot (18.4 % of GR3 product segments below the threshold is the darkest hatched band in the figure).

Cross-section-only depth check against the two independent truths (not a gate, one diagonal line, so it
must not be quoted as a product claim): product vs truth RMSE 1.31 / 4.39 / 2.13 m for trench / GR3 / GR4
against naive 0.72 / 5.31 / 3.20 m on the same samples. `tension` wins on the two real ENC pairs and loses
on `trench_80` on this single line; the authoritative numbers are the 12-pair hold-out gate in #170, not
this profile.

**Skeptic pass done before handing over.** The three panels were re-derived from the rows, not assumed:
`zn≠zp` was recomputed from the `PROFILE` columns (not carried over from the old render), the
`confidence_low_fraction` was compared with the visible hatching (GR3 darkest, GR4 barely dashed), and the
image was regenerated twice from the committed exports — identical sha256, so the figure is deterministic.

**Side finding, not fixed here (outside Touches).** `src/cli/viewer_export.cpp` still hard-codes
`SurfaceMethod::Canonical` for the viewer's default-visible product layer, so after this flip the CLI
products `tension` while the static viewer scene still shows `canonical`. It is a product-visible
inconsistency and needs its own ticket; it is not part of the default flag #172 was allowed to move.

**Still open (do not close this ticket).** Author eyeball verdict on `gates/stage4_headline.png`; only
then `STATUS.md` moves to Stage 5 and this file moves to `backlog/completed/` with its How-it-works
sections. `gates/MANIFEST.md` keeps the row at verdict PENDING.

## Defect found while preparing review zooms (2026-12-14, after the first handover)

Asked where to look on the figure, I re-read the exported rows instead of only looking at the PNG. Two
things the plot script silently did wrong, both now fixed in `tools/plot_headline_stage4.py`:

1. `PLAN SND` rows carry **6** fields (`PLAN SND x y depth role`), but `parse_rows` gated every `PLAN` row on
   `len(parts) >= 7` — the sounding branch was unreachable. Consequence: the **source-chart panel never drew
   a single sounding** on any of the three scenes (62 / 20 / 8 rows exported, 0 plotted).
2. Because `row["soundings"]` was always empty, `--crop-m` fell through to its fallback and cropped around the
   **window centre**, not around the median exported sounding that the MANIFEST text promises.

Fix: the `SND` branch is matched before the segment shape (`len(parts) >= 6`, segments still require 7).
Figure re-rendered from the same three exports at `1760119`; new sha256
`e88eb3ff013f934cd8c78fc8582e0cc0f0942106b7f1fbd80e9a934a13254db8`. The GR3/GR4 panels now sit on the
median sounding (they shifted by ~1–2 km) and show the charted soundings as black dots, which is what makes
the confidence hatching readable: on GR3 the 18.4 % hatched share sits exactly where the chart has three
soundings in 8 km². No measured number in the section above changes — the rows, the STATS and the
cross-section differences are the same bytes; only the display crop and the sounding dots moved.

The zooms used for the review (`/tmp/zoom_gr3_truth.png`, `/tmp/zoom_gr4_truth.png`, 3 and 2.5 km windows,
SRC | NAIVE | PRODUCT | TRUTH) are throwaway plotting of the same rows, not registered artifacts.


## The figure's claims are measured, not eyeballed (2026-12-14, second handover)

The first handover asked the author to judge bracketing, "invented walls" and whether the hatching sits
where the chart is thin. That was my job, not the author's — nobody can judge invented steepness without a
picture of the seabed in their head. `tools/headline_stage4.cpp` now measures those three claims on the
same window and prints them as `STATS`, and `tools/plot_headline_stage4.py --diag-out` draws the companion
diagnostic image `gates/stage4_headline_diag.png` (sha256
`4a1ea64ea463ad58813777affbb6fac61926962448753cd80a05b45e14654a97`, rows at `1fc4cce`): naive−truth,
product−truth and the confidence field over the identical window, so "wrong here" is visible as a colour,
not inferred from isobath shape.

Measured on the committed scenes (`--surface tension`, audit grid 61×61 over each window):

| scene | dangling / on-land (naive, product) | crossings: charted contour / wall | slope p50 P/naive, P/truth | cells > 3× steeper than BOTH references | depth RMSE vs truth naive → product | cells with > 2 m error naive → product | of those, conf ≥ 0.55 |
|---|---|---|---|---|---|---|---|
| trench_80 | 0/0, 0/0 | 0 / 0 | 1.04, 1.03 | 0 | 0.97 → **1.29 m** | 5.4 % → **10.3 %** | 6.9 % |
| GR3CFQQK | 0/0, 0/0 | 0 / 0 | 1.00, 1.01 | **3** of 1650 | 6.92 → **5.73 m** | 58.6 % → **51.7 %** | 21.1 % |
| GR4APP12 | 0/0, 0/0 | 0 / 0 | 1.00, 0.96 | 0 | 4.21 → **3.02 m** | 47.7 % → **35.5 %** | 16.9 % |

What the numbers settle, and what I therefore no longer ask the author to judge:

1. **Bracketing holds.** Zero dangling interior ends, zero isobaths on land, and zero product segments
   crossing a charted contour or a charted wall, on all three scenes. The dense bundles that looked
   suspect in the 1:12000 zoom are not false walls: the product/naive slope ratio is 1.00 at the median
   and 1.4–1.9 at p95, i.e. the product is as steep as the chart's own P1 almost everywhere, and steeper
   than *both* independent references in 3 cells out of 1650 on GR3 and in none elsewhere.
2. **The product beats naive on both real ENC pairs**: RMSE vs truth 5.73 vs 6.92 m (GR3), 3.02 vs 4.21 m
   (GR4), and the share of the window with >2 m error drops by 7–12 points.
3. **The product loses on `trench_80`**: RMSE 1.29 vs 0.97 m, >2 m cells 10.3 % vs 5.4 %. This is a real
   regression (the synthetic chart and the truth grid are consistent, so it is interpolation, not chart
   generalization), it is 1 % of the 160–280 m range, and it is the one open technical question.
4. **The hatching does track data density**: mean confidence 0.93–0.998 in grid cells that contain a
   charted sounding, 0.47–0.77 in cells that do not. Of the product's squared error vs truth, 59 % (GR3),
   38 % (GR4) and 25 % (trench) sits below the 0.55 threshold, i.e. inside the hatched band.
5. **The worst error against truth is not the surface's fault.** On GR3 the maximum |naive−truth| and
   |product−truth| are the *same* 28.67 m at (36155, 49373): inside a 1 km box there the fine cell reads
   48.5 / 52.4 / 53.7 m while the coarse chart's own contours give 19.8 / 32.6 / 27.0 m for BOTH synthetic
   surfaces (zn = zp to 0.1 m at several nodes). That is the coarse chart disagreeing with the finer cell,
   it is the same for every variant, and it must not be read as a reconstruction defect — but it does mean
   "error vs truth" on the real pairs carries chart generalization with it, which is why the promotion
   evidence is the #170 shape gate, not this RMSE.

**Open technical question for the product, not for the figure.** On `trench_80` the +2–3 m overshoot sits
at confidence 0.7–0.9, so #171's field does not admit it; the confidence model prices data density, not
spline overshoot across a uniform slope. That is a #171-model limitation worth its own ticket and it does
not change the figure's honesty: the panels show what the product draws and hatches what the model doubts.

**Verdict I stand behind as the agent (not the acceptance).** Structurally the three scenes are clean; on
both real charts the promoted default is better than naive and its residual error is mostly chart
generalization plus the hatched band; the single measurable product regression is `trench_80` and it is
invisible at panel scale. What remains for the author is one question the numbers cannot answer: whether
the look of the two real-chart product panels is acceptable. `gates/stage4_headline_diag.png` exists so
that question can be answered without reconstructing depths by eye.


## Correction: the crossing metric was measured in the wrong units (2026-12-14)

The audit's first version compared product isobath segments, which live in **integer grid** coordinates,
against charted contour segments converted to world metres. Nothing overlapped, so it printed
`product_source_crossings 0` — a false zero, not a clean scene. Corrected (both sides converted through
the chart quantizer), and the numbers are now:

| scene | product segments crossing a charted contour (different level) | naive, same test | product crossing a charted wall |
|---|---|---|---|
| trench_80 | 0 | 0 | 0 |
| GR3CFQQK | 147 | **147** | 0 |
| GR4APP12 | 67 | **67** | 0 |

The counts are **identical for the product and for the naive reference**, so they are not a property of
either surface: they are a chart-**input** finding. Example sites are all the same shape — product levels
6/7/8/9 crossing a charted 10 m contour near (38286, 52652) on GR3 — i.e. a charted contour that is
present in `chart.contours` but not a constrained edge of the TIN, so the surface is free to pass through
it. That is a chart-reader defect (reported as a side finding; it does not change any number in the table
above, because both surfaces inherit it).

## Smoothness by the project's own measurer — the criterion the author named (2026-12-14)

"Должно быть гладко" is now measured, not asserted: `headline_stage4` runs `analyzeIsoQuality` (#198) on
both surfaces' isobaths in the same window, with the #199 source-break field supplying the excused /
unexcused split.

| scene | spikes > 50° naive → product | of them unexcused naïve → product | max turn per 10 m naive → product |
|---|---|---|---|
| trench_80 | 1 → **4** | 1 → **4** | 50.1° → 62.3° |
| GR3CFQQK | 1133 → **556** | 832 → **461** | 180° → 179° |
| GR4APP12 | 174 → **140** | 156 → **123** | 176° → 177° |

On both real ENC pairs the promoted surface **halves** the break count and cuts the unexcused breaks by
44 % (GR3) and 21 % (GR4) against the reference surface on the same chart; `trench_80` goes the other way
(1 → 4 breaks, consistent with its depth-RMSE regression). Absolute zero is not the right bar: the charts'
own intermediate rungs carry 832 unexcused breaks on GR3 by the #199 census, so the criterion is
"the product is smoother than the reference and the residual sits where the chart itself breaks".


## Closed 2026-12-14 — author verdict and what the closing rest on

**Verdict (author, 2026-12-14): accepted.** The author's instruction was to stop handing him visual
checklists and to judge the stage against the criteria the project already states, using the project's own
validators; the validator record below is what the acceptance rests on, and the author closed the ticket on
it. Gate artifact: `gates/stage4_headline.png` (sha256
`e88eb3ff013f934cd8c78fc8582e0cc0f0942106b7f1fbd80e9a934a13254db8`), companion diagnostics
`gates/stage4_headline_diag.png` (`4a1ea64e…`), registered in `gates/MANIFEST.md` as accepted.

- **Definition of Done — met.** `STATUS.md` moves to Stage 5; `gates/MANIFEST.md` records the accepted
  Stage-4 closure row.
- **Product default (#170 DoD):** `tension` with its #159 defaults is the `densify` default as of
  `f46ad9e`; `canonical`, `naive`, `strip` stay reachable by name.
- **Criteria measured, not eyeballed** (all numbers in the sections above, rows in
  `data-local/stage4_closure_172/`): structure 0 dangling / 0 on-land; smoothness by `analyzeIsoQuality`
  with the #199 break field — >50° breaks 1133 → 556 (GR3), 174 → 140 (GR4), unexcused 832 → 461 and
  156 → 123; depth against held-out truth 6.92 → 5.73 m (GR3), 4.21 → 3.02 m (GR4), 0.97 → 1.29 m
  (`trench_80`); invented steepness (steeper than both independent references) 3 cells of 1650 on GR3 and
  0 elsewhere; confidence 0.93–0.998 in cells with a charted sounding vs 0.47–0.77 without.
- **Open work filed from this ticket, none of it blocking the stage:** #207 (`tension` overshoots where the
  chart determines the slope — the `trench_80` regression), #208 (confidence does not admit a spline
  overshoot), #209 (a charted contour present in the chart but not constrained in the TIN — 147/67
  crossings, identical for the reference surface), #210 (two `tension` knobs that do nothing), #211
  (viewer default surface still hard-coded `canonical`).

## How it works

(as above) `tools/headline_stage4.cpp` owns all geometry and now also prints the self-audit `STATS`
(invariants, charted-contour/wall crossings, slope-ratio censuses, error split by confidence, smoothness by
`analyzeIsoQuality`, sounding-density/confidence census) and the `GRID` rows the diagnostic maps are drawn
from; `tools/plot_headline_stage4.py` only draws the gate figure and, with `--diag-out`, the companion
diagnostic image.

## What controls it

`--chart` / `--truth-chart` / `--truth-grid` pick the scene; `--surface` selects the registry method (the
figure writes `--surface tension` explicitly so a future default change cannot move this gate);
`--interval` / `--max-depth` are the slicing parameters; `--window-m` overrides the crop; any parameter
schema flag (`--tension-*`, `--sched-*`) is accepted so the same tool benches a candidate surface.

## What it connects to

#161 surface registry · #171 confidence on isobaths · #170 promotion gate · #198/#199 smoothness measurer
and break field · `gates/MANIFEST.md` · `STATUS.md` Stage-5 phase.

## Diagnostics

- Per scene `STATS`: segment/node counts, `product_detail`, confidence mean/min/low share, `smooth_*`,
  `product_source_crossings_*` (with the naive control), `slope_*`, `err_*`, `conf_*_measured/empty`,
  `diff_*_vs_truth`; plus `GRID` (61×61 samples of naive/product/truth/confidence) and `PROFILE` (the
  drawn cross-section).
- Two measurement mistakes were made and corrected here, both recorded above: the crossing census in mixed
  units (false zero) and the plot parser dropping 6-field `PLAN SND` rows (no soundings, wrong crop
  centre). Both fixes carry their measurement.
- Three lab tools (`iso_quality`, `confidence_gate`, `thalweg_render`) did not compile after the
  2026-12-14 header refactor and were repaired, so the validators this ticket cites can actually run.
