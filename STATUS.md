# STATUS

A snapshot of where we are. Auto-regenerated; source of truth for what is done — `git` + `TIMELOG.md`,
for scope — [docs/ROADMAP.md](docs/ROADMAP.md). Updated via `/status-review`.

_Updated: 2026-06-24._

## Phase

**Stage 4 (geomorphology/advisory surface) — IN PROGRESS; headline reformulated.**
Stages 1–3 closed (gates accepted). Old headline "geomorph must beat P1 on RMSE" deemed incorrect for
current data: P1 on Delaunay TIN proved a strong baseline, and MLS/steered-mean/some C1 operators often
degraded the surface. Not a failure but a product boundary: leadline builds a **chart-preserving
advisory-reconstruction** with explicit confidence/morphology, not promising authoritative-depth or
guaranteed RMSE improvement.

**Product path (v1 canon):** constrained TIN → P1 baseline → C1/display surface (currently
Clough-Tocher with gradient tension) → confidence → probe/viewer gate → honest per-region validation.
Value: original chart constraints preserved, surface suitable for simulation/appraisal and shows where
it cannot be trusted.

**Experiment path:** MLS/TangentBlend/DDT/sliver-refine/skeleton/Hormann/placement operators are
lab hypotheses with their own kill-criteria and gate images. They can become product path only after
separate testing, visual gate, and decision recording.

## Base (Stage 3) — closed

Densify isobaths between source-contours with naive (P1-linear) interpolation; terraces/kinks
intentionally visible (Stage 4 motivation). **Stage 3 gate:** before/after/truth + zoom, naive angular
vs smooth truth, no "bullseye" artifact at wall.

```
Foundation (Stage 0) — READY:
[x] 001 doc skeletons   [x] 002 cmake+harness   [x] 003 integer grid+geom
[x] 004 exact predicates (+exactness tests)     [x] 014 linters + checkers + CI

Stage 1 — CLOSED (M1 analytic ✓ + M2 real data ✓):
[x] 005 analytic seabed   [x] 006 coarse contours   [x] 007 sparse soundings
[x] 008 DEPARE 10–20 + wall   [x] 009 render hillshade+overlay
[x] 010 stage-1 gate + invariant  ← M1 ✓
[x] 011 EMODnet DTM ingest   [x] 012 NOAA ENC (S-57)   [x] 013 stage-1 gate real ← M2 ✓

Stage 2 — CLOSED (gate reviewed by author ✓):
[x] 015 constrained-edges (Anglada)  [x] 016 chart→CDT adapter  [x] 017 DCEL + wall-barrier
[x] 018 `cdt` command + .tin v2 + gate  [x] 019 invariants in CI  → gates/stage2_cdt_analytic.png ✓

Stage 3 — CLOSED (gate reviewed by author ✓):
[x] 020 P1-surface over CDT (`tin_field`) + honest wall-node depth (killed 0-spike)
[x] 021 face-marching isobaths (`contour_tin`): tie-rule, determinism, bracket-consistency
[x] 022 `densify` command + .iso + gate-triptych  → gates/stage3_naive_isobaths.png ✓

Stage 4 — IN PROGRESS (advisory surface + morphology; methods in docs/GEOMORPHOLOGY_METHODS.md):
[x] slope/aspect · confidence · C1 display surface · wall z-double · probe/export infrastructure
[~] curvature/flow/thalweg/carve/DDT/sliver/skeleton — partially implemented as experiments/gates
[ ] product closure: 094 wall-aware source contours · 085 visual probe gate · 083 skeleton+anchor thalweg
[ ] validation/story: honest per-region RMSE + confidence/advisory framing, no false "geomorph beats P1"
```

## What already exists

- **Gates:** Stages 1–3 closed; Stage 4 has honest negative gate
  `gates/stage4_honest_geomorph_vs_naive.png` and set of experimental gates
  (`headline_*`, `confidence_analytic.png`, `084_ddt_*`, `skeleton_083a.png`, wall/profile, etc.).
- **Product pipeline:** `predicates`/`quantizer`/`grid` + sparse chart ingest → CDT/DCEL/wall barrier →
  `tin_field` P1 baseline → `CloughTocher` display/advisory surface → confidence → VTK/viewer/probe export.
- **Experiment pipeline:** `MLS/TangentBlend`, DDT, sliver/off-center refinement, thalweg/skeleton/carve,
  local feature detectors, Hormann/placement backlog. These modules are not product default without
  separate decision and gate.
- **Tests:** direct `leadline_tests` currently gives 231/0; `scripts/check.sh` remains canonical heavy
  gate (lint + pre-push build/ctest).
- **Quality/CI:** `.clang-format`, `.clang-tidy`, `scripts/check.sh`, `.github/workflows/ci.yml`.
- **License:** `LICENSE` — MIT.
- Real data fixtures: `tests/fixtures/real/{trench_80.grid, enc_us5ny1cm_sub.chart, SOURCE.md}`.
- Backlog: Stage 4 currently conducted via WIP 083/085/094 and new block 087–091. GitHub:
  `blurman-ai/leadline` (private).

## Blockers / expectations

- **094 wall-aware contour extraction**: isobaths near wall currently offset outward due to
  marching-squares over discrete truth without break-line knowledge. Product blocker for correct wall.
- **085 probe viewer gate**: code infrastructure exists, but interactive visual gate must be
  accepted by author's eyes.
- **083 skeleton+soundings thalweg**: current primary path for channels; blocks honest closure of
  asymmetric channels/flat pockets.
- `scripts/check.sh` is considered canonical check; manual `ctest --test-dir build` on CMake 3.18 may
  show 0 tests, must run from build directory or via hook.

## Next step

1. Close 094: wall-aware contours at break-line so source geometry does not spawn shelf/sliver at wall.
2. Advance 085 to visual `/view`-gate and make probe mandatory channel for new feature tasks.
3. Continue 083 as primary channel/thalweg path. 087 can be taken independently; 088 requires visual
   audit of per-face vs vertex-gradient first; 089–091 depend on this block.
