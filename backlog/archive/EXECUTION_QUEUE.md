# Execution Queue — Which Tickets to Hand Out One by One

> **Archived 2026-12-18.** Historical queue; the current one is [../QUEUE.md](../QUEUE.md).

_Updated: 2026-12-08._

> **2026-12-14:** the current queue is [LAUNCH_2026-12-14.md](LAUNCH_2026-12-14.md) — Wave 1 runs #196, #199 and #200 in parallel, then #201 alone, then the author decides #170 and #172. Read that file, not the order below.

> **2026-12-08:** tickets #161–#187 run in parallel waves — see [LAUNCH_2026-12-08.md](LAUNCH_2026-12-08.md). The one-by-one order below is kept for the older tickets.

> **Historical insertion-core status (2026-12-03), superseded by `#153`/`#161`.** `#152` closed as a
> measured negative: greedy edge-split is technically correct and invariant-clean, but the 15-pair
> Band-5 corpus gives RMSE geomean **1.0010** instead of the required `< 1.0`. At that time production
> densify remained naive P1. Since 2026-12-04 the default is the `canonical` insertion surface; since
> `#161` (2026-12-08) it is frozen and may change only through a hold-out gate report plus a DECISIONS
> entry. Stage-5 navigation/passability tickets remain deferred until the Stage-4 surface core closes.

This is the single ordered queue for handing tasks to an executor agent (e.g. DeepSeek), **one ticket per
session, strictly in order**.

Master architectural context: [docs/STRIP_DENSIFY_PLAN.md](../docs/STRIP_DENSIFY_PLAN.md).

> **Promotion rule since `#154` (2026-12-04), tightened by `#167` (2026-12-08).** Every insertion ablation is scored on two axes, and the
> gate reads them in this order:
>
> 1. **Objective — surface shape quality.** Hidden-isobath reconstruction deviation in world metres
>    (`#145` hold-out bench: one charted rung removed, reconstructed through the variant surface, plan-view
>    deviation; rung = the chart's longest drawn interior isobath), the isobath eye's mean turning angle /
>    components / tiny islands, and the flat-face census. Since `#167` a variant promotes only when the
>    frozen `corpus/holdout.txt` re-score has **the upper end of the 95% bootstrap CI of `shape_geomean`
>    below 1.0** (charts resampled, not pairs) **and no chart worse by more than 5%**. A point geomean
>    below 1.0 whose interval crosses 1.0 is noise, not a win; every promotion report prints the interval
>    and the per-chart better/worse/unchanged sign count.
> 2. **Guard — depth fidelity, as a tripwire only.** Band-5 SOUNDG RMSE: any measured cell above +2% blocks
>    promotion, and any strip-style +8%/+77% cell blocks it outright. RMSE is **not** scored while the
>    baseline error is 4–34 m of structural missing morphology — ±1% differences there are noise
>    (DECISIONS 2026-12-04, staging amendment). It returns as a discriminating instrument in phase B.
>    Report it stratified to insertion-affected vs untouched samples; a pair whose ratio is exactly
>    1.0000 is **probe-blind** there, not "no effect", and a pair with zero overlapping truth soundings is
>    **unmeasured**, not evidence either way.
>
> Numbers, tables and the re-score of `#152`/`#153` under this rule:
> [glm/shape_gate/REPORT.md](glm/shape_gate/REPORT.md). One command: `backlog/glm/shape_gate/corpus_154.sh`.

> **Track status (2026-12-01):** All 4 tickets of the primary strip-densification track (`#145 → #146 → #147 → #148`)
> are **DONE** and merged into `master` (`8d78542`).
>
> **Completed (2026-12-01):** `#145–#148` (strip track) AND `#149–#150` (JP/GR Band 3/4 → Band 5 ingest
> & cross-band bench, ~80× CDT speedup, sounding-safe strip regimes, text-only `--viewpoints` optics) are
> **DONE** and merged into `master`. Full overnight study in `backlog/glm/night_enc_study/REPORT.md`.
>
> **P0 `#153` — DONE 2026-12-04, promoted to the `densify` default** — [completed/153_canonical_adaptive_insertion_scheduler.md](completed/153_canonical_adaptive_insertion_scheduler.md):
> the canonical adaptive insertion scheduler (living candidates on the current TIN) is implemented.
> Its original promotion was scored on SOUNDG RMSE alone (geomean 0.9945 of naive, 135 cells); `#154`
> re-scored it on the shape axis: **0.9973 over six coarse charts** (7 of 10 direction, US −3.1%, JP −1.1%,
> GR4 −1.6%, GR3 +0.03%, AU +3.7%, NO unchanged) — smaller than the RMSE win suggested and not uniform, see
> [glm/shape_gate/REPORT.md](glm/shape_gate/REPORT.md). `leadline densify` builds the canonical surface by
> default; `--naive` is the raw P1 comparison mode. Next insertion work is the inserted-height source
> (chart morphology / channel evidence), not more queue machinery. Follow-ups in the task file: the
> `delaunayConstrained` hang on a constraint along the scalloped hull (own ticket), the initial census
> cost on the largest charts, the ear-guard default question.
>
> **DONE `#155` — oracle calibration of the shape axis** — [completed/155_oracle_calibration_shape_axis.md](completed/155_oracle_calibration_shape_axis.md):
> world = **density-limited** (oracle/naive geomean 0.60/0.39/0.28 at budgets 1024/4096/16384 — the
> instrument is live but needs dense corridor sampling). Per-chart ceilings are the #156 yardstick.
> Found the exact-level extraction dropout — a required design decision for #156. Report:
> [glm/oracle_155/REPORT.md](glm/oracle_155/REPORT.md).
>
> **Completed P0 `#156` — lines-first hidden-isobath construction, honest negative** —
> [completed/156_lines_first_hidden_isobath_construction.md](completed/156_lines_first_hidden_isobath_construction.md):
> phases 0–2 merged in `f7a228c`. Sounding fusion improves the pure morph backbone's coverage
> (43.6%→58.3% at 250 m) and reverse placement, but remains much worse than the naive surface control
> and fragments into 124 components against 19 truth / 13 naive on GR4APP12. Do not hand this out as
> active work; the follow-up research unit is support-gated fallback plus component-aware construction,
> not scheduler wiring.
>
> **Completed earlier P0:**
> - **`#151`** — [backlog/new/151_isobath_continuity_and_land_mask_invariant.md](completed/151_isobath_continuity_and_land_mask_invariant.md):
>   hard invariant **`dangling_interior_ends == 0`** (isobaths cannot break in open water — fixes
>   per-face `densifyAdaptive` gaps) + **`isobath_on_land == 0`** (mask `LNDARE` faces during contour extraction).

---

## Primary Track: Strip-Based TIN Densification on General Curved Slopes

### Step 1 — `#145`: Strip inspector & hidden-isobath benchmark — **DONE 2026-11-30**
- **File:** [backlog/completed/145_strip_view_and_hidden_isobath_bench.md](completed/145_strip_view_and_hidden_isobath_bench.md)
- **Result:** world-metre curved-gradient benchmark with honest bracketed/unbounded populations;
  `strip_lab` + triptych renders (`gates/145_strip_*.png`); multi-surface `Section L` and Side/Top views
  in the viewer (`gates/145_viewer_section.png`). ctest 2/2, 377 unit tests, scoped lint clean.
  The two-level real fixture reports an honest unbracketed result (no lower neighbour).
- **What it delivers:** curved-slope synthetic scene (`curvy`) + real-chart contour hold-out benchmark +
  3-panel vector triptych (`Plan + Cross-Strip Section + Along-Strip Section`) + multi-surface `Section L`
  fix in `viewer.js`.
- **Prompt to paste to executor:**
  ```text
  Read CLAUDE.md, docs/STRIP_DENSIFY_PLAN.md, and backlog/completed/145_strip_view_and_hidden_isobath_bench.md
  (historical; #145 is already done). Continue with Step 2.
  ```
- **Check before moving to Step 2 — PASSED:**
  1. `( cd build && ctest --output-on-failure )` 2/2 and scoped `scripts/lint.sh` clean.
  2. `gates/145_strip_curvy.png` / `gates/145_strip_curvy_after.png` show the red P1 reconstruction
     chord-sagging away from the green held-out bend; `Cross-Strip Section` cuts `L1 -> p -> L2` with
     frozen y-scale (10 → 11.582 m at `t=0` after the oracle insertion).
  3. Bracketed and unbounded populations are printed separately (`POP recon_bracketed` etc.).

---

### Step 2 — `#146`: Strip-aware TIN densification on curved slopes — **DONE 2026-12-01**
- **File:** [backlog/completed/146_strip_tin_densify_on_curved_slopes.md](completed/146_strip_tin_densify_on_curved_slopes.md)
- **Prerequisite:** `#145` accepted and committed (2026-11-30).
- **What it delivers:** `src/interpolate/strip_refine.{h,cpp}` — inserts free integer-grid TIN vertices into
  flat contour-bend "ears" (`L1-L1-L1`) and wide spanning triangles (`L1-L2`), assigning height `z` from the
  strip distance profile (`hormann_profile`).
- **Prompt to paste to executor:**
  ```text
  Read CLAUDE.md, docs/STRIP_DENSIFY_PLAN.md, backlog/completed/145_strip_view_and_hidden_isobath_bench.md,
  and backlog/new/146_strip_tin_densify_on_curved_slopes.md.
  Move #146 to backlog/wip/ and implement strip_refine + tests/strip_refine_test.cpp.
  Use #145's strip_lab and triptych renders on every iteration to compare Naive P1 vs linear vs C1 strip profile.
  Verify originals-exact == 0, bracketViolations == 0, determinism, full ctest, and scripts/lint.sh.
  Fill the session log table with measured numbers. Do not git commit until asked.
  ```
- **Check before moving to Step 3:**
  1. `originals-exact == 0` and `bracketViolations == 0` proven by tests.
  2. Triptych on `curvy` (headland + embayment) and real chart shows chord sag reduced and `TIN after`
     bending smoothly without "confetti" fragmentation (`isoStats`).

---

### Step 3 — `#147`: Sounding-aware elastic strip relaxation — **DONE 2026-12-01**
- **File:** [backlog/completed/147_sounding_aware_elastic_strip_relaxation.md](completed/147_sounding_aware_elastic_strip_relaxation.md)
- **Prerequisite:** `#146` accepted and committed.
- **What it delivers:** `Original` vs `Inserted` vertex provenance, coastline (`COALNE` / `z <= 0`) + wall
  barrier, and synchronous deterministic relaxation (`src/interpolate/strip_relax.{h,cpp}`) within `[L1, L2]`
  so inserted strip vertices smoothly respect interior point soundings (`SOUNDG`).
- **Prompt to paste to executor:**
  ```text
  Read CLAUDE.md, docs/STRIP_DENSIFY_PLAN.md, and backlog/new/147_sounding_aware_elastic_strip_relaxation.md.
  Move #147 to backlog/wip/ and implement vertex provenance, coastline/wall barrier, and strip_relax + tests.
  Compare Naive P1 vs #146 vs #147 via strip_lab and triptych renders on `curvy` (with soundings) and on a real S-57 chart.
  Verify Original vertices stay bit-identical (0.0 shift), bracket == 0, zero land-across-coastline leakage,
  order-independent determinism, full ctest, and scripts/lint.sh. Fill the session log. Do not git commit until asked.
  ```
- **Check before moving to Step 4:**
  1. All 5 invariant tests in `strip_relax_test` green (`0.0` shift on originals, `0.0` land leakage).
  2. Real-chart run improves held-out contour recovery without blowing up near interior `SOUNDG` soundings.

---

### Step 4 — `#148`: Wire strip densification into `leadline densify` & `/view` — **DONE 2026-12-01**
- **File:** [backlog/completed/148_wire_strip_densify_into_pipeline_and_viewer.md](completed/148_wire_strip_densify_into_pipeline_and_viewer.md)
- **Prerequisite:** `#147` accepted and committed.
- **What it delivers:** connects `#146` + `#147` into `leadline densify` (keeping `--naive` for Stage-3
  comparison) and adds the true `N_orig + N_ins` TIN surface + mid-isobaths to `/view` (`viewer-export` /
  `viewer-export-chart`), guarding `emitExtremaSoundings` by provenance.
- **Prompt to paste to executor:**
  ```text
  Read CLAUDE.md, docs/STRIP_DENSIFY_PLAN.md, docs/VIEWER.md, and backlog/new/148_wire_strip_densify_into_pipeline_and_viewer.md.
  Move #148 to backlog/wip/ and wire strip densification + relaxation into `densify` and `/view` while keeping `--naive` intact.
  Add tests/strip_pipeline_test.cpp, verify runtime and visual output on synthetic and real ENC charts,
  run full ctest and scripts/lint.sh, and fill the session log. Do not git commit until asked.
  ```
- **Check to close the track:**
  1. Full `ctest` green (existing Stage-3 tests untouched and passing).
  2. Open `/view` (`scripts/view.sh` and `viewer-export-chart`), toggle `naive` vs `strip-tin` and slide
     `Section L` — smooth curved contours, soundings respected, zero fake extrema dots.

---

## Secondary / Follow-up Queue (ONLY after `#145`–`#148` are done)

Do **not** mix these into Steps 1–4. Pick from here only after Step 4 lands:

1. **`#154` — DONE 2026-12-04** — [completed/154_shape_quality_promotion_gate.md](completed/154_shape_quality_promotion_gate.md):
   the promotion gate is rewired (rule block at the top of this file; measurement in
   [glm/shape_gate/REPORT.md](glm/shape_gate/REPORT.md)). `crossband_bench --holdout` now scores every
   variant's own surface on the hidden-isobath axis (`StripDensify::Scheduler` in `strip_bench`), prints
   the isobath eye and the flat census, and `--records` writes the per-sounding table the summarizer joins
   into matched guard strata. This is the prerequisite for honest height-source work: every insertion
   experiment is now scored on the axis the product is for.
2. **`#144`** ([new/144_profile_chain_lizard_debt.md](new/144_profile_chain_lizard_debt.md)) — mechanical
   lizard refactor of `src/validate/profile_chain.cpp` (split functions >30 NLOC, stdout byte-identical).
   Ideal standalone mechanic task for DeepSeek.
3. **Channel specialization (`#143` L2 → `#139` L2):** once general slopes work in production (`#148`),
   return to dredged/navigation channels (`new/139_bridge_triangles_channel_entrance_densify.md` using the
   accepted `#142`/`#143` cross-profile recognizer).
4. **`#134`** ([new/134_ingest_metric_is_a_fake_projection.md](new/134_ingest_metric_is_a_fake_projection.md))
   — measure WGS84 vs equirectangular metric distortion (~0.65%) and decide projection policy.

---

## Already Folded / Closed (moved to `backlog/completed/` — do NOT hand out)

- `#124`, `#128` (`completed/`) — folded into **`#145`** (curved-slope scene + hidden-isobath benchmark).
- `#115`, `#130`, `#136` (`completed/`) — folded into **`#147`** + **`#148`** (provenance, coastline barrier, and elastic relaxation).
- `#092`, `#138` — parked; only revisit if a specific measured gap remains after `#148`.
