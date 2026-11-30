# Execution Queue — Which Tickets to Hand Out One by One

_Updated: 2026-11-30._

This is the single ordered queue for handing tasks to an executor agent (e.g. DeepSeek), **one ticket per
session, strictly in order**. Ignore older research/channel tickets in `backlog/new/` and `backlog/wip/`
until the primary 4-ticket general-slope track below is complete.

Master architectural context: [docs/STRIP_DENSIFY_PLAN.md](../docs/STRIP_DENSIFY_PLAN.md).

---

## Primary Track: Strip-Based TIN Densification on General Curved Slopes

### Step 1 — `#145`: Strip inspector & hidden-isobath benchmark
- **File:** [backlog/new/145_strip_view_and_hidden_isobath_bench.md](new/145_strip_view_and_hidden_isobath_bench.md)
- **What it delivers:** curved-slope synthetic scene (`curvy`) + real-chart contour hold-out benchmark +
  3-panel vector triptych (`Plan + Cross-Strip Section + Along-Strip Section`) + multi-surface `Section L`
  fix in `viewer.js`.
- **Prompt to paste to executor:**
  ```text
  Read CLAUDE.md, docs/STRIP_DENSIFY_PLAN.md, and backlog/new/145_strip_view_and_hidden_isobath_bench.md.
  Move #145 to backlog/wip/ (set Start date and Status: wip) and implement it step by step.
  Respect all hard invariants in STRIP_DENSIFY_PLAN.md §3, run full ctest and scripts/lint.sh,
  generate the baseline triptych gate renders on `curvy` and `tests/fixtures/real/enc_us5ny1cm_sub.chart`
  (plus `data/enc/US409860.chart` if present), and fill the session log table in the ticket with real numbers.
  Do not git commit until asked.
  ```
- **Check before moving to Step 2:**
  1. `( cd build/debug && ctest --output-on-failure )` and `scripts/lint.sh` pass.
  2. Triptych PNG shows Naive P1 chord-sagging on curved bends and `Cross-Strip Section` cuts cleanly
     through `L1 -> p -> L2` with frozen y-scale.
  3. Bracketed-strip numbers are printed separately from chart-border segments.

---

### Step 2 — `#146`: Strip-aware TIN densification on curved slopes
- **File:** [backlog/new/146_strip_tin_densify_on_curved_slopes.md](new/146_strip_tin_densify_on_curved_slopes.md)
- **Prerequisite:** `#145` accepted and committed.
- **What it delivers:** `src/interpolate/strip_refine.{h,cpp}` — inserts free integer-grid TIN vertices into
  flat contour-bend "ears" (`L1-L1-L1`) and wide spanning triangles (`L1-L2`), assigning height `z` from the
  strip distance profile (`hormann_profile`).
- **Prompt to paste to executor:**
  ```text
  Read CLAUDE.md, docs/STRIP_DENSIFY_PLAN.md, backlog/wip/145_strip_view_and_hidden_isobath_bench.md (or completed/),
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

### Step 3 — `#147`: Sounding-aware elastic strip relaxation
- **File:** [backlog/new/147_sounding_aware_elastic_strip_relaxation.md](new/147_sounding_aware_elastic_strip_relaxation.md)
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

### Step 4 — `#148`: Wire strip densification into `leadline densify` & `/view`
- **File:** [backlog/new/148_wire_strip_densify_into_pipeline_and_viewer.md](new/148_wire_strip_densify_into_pipeline_and_viewer.md)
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

1. **`#144`** ([new/144_profile_chain_lizard_debt.md](new/144_profile_chain_lizard_debt.md)) — mechanical
   lizard refactor of `src/validate/profile_chain.cpp` (split functions >30 NLOC, stdout byte-identical).
   Ideal standalone mechanic task for DeepSeek.
2. **Channel specialization (`#143` L2 → `#139` L2):** once general slopes work in production (`#148`),
   return to dredged/navigation channels (`wip/139_bridge_triangles_channel_entrance_densify.md` using the
   accepted `#142`/`#143` cross-profile recognizer).
3. **`#134`** ([new/134_ingest_metric_is_a_fake_projection.md](new/134_ingest_metric_is_a_fake_projection.md))
   — measure WGS84 vs equirectangular metric distortion (~0.65%) and decide projection policy.

---

## Tickets Superseded or Absorbed by `#145`–`#148` (do NOT hand out separately right now)

- `#124`, `#128` — core benchmark & curvy-slope fixtures are built cleanly inside **`#145`** without
  breaking existing `v2` test baselines.
- `#115`, `#130`, `#136` — provenance, coastline barrier, and elastic relaxation for slopes are delivered
  concretely inside **`#147`** + **`#148`**.
- `#092`, `#138` — parked; only revisit if a specific measured gap remains after `#148`.
