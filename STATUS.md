# STATUS

A snapshot of where we are. Auto-regenerated; source of truth for what is done — `git` + `TIMELOG.md`,
for scope — [docs/ROADMAP.md](docs/ROADMAP.md). Updated via `/status-review`.

_Updated: 2026-07-02._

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

## Recent delta (2026-06-26/28, since the #106 TIMELOG marker)

- **#103 — working on sparse / sounding-only charts.** Reconstruct isobaths from DEPARE depth-area
  ranges when DEPCNT is absent; DEPCNT made optional in the converter; sounding-only feature support by
  sample density (Tobler/S-44); honest feature-support **census** (uncertain = fraction of ALL faces,
  slivers in a separate bucket — kills the misleading "100% uncertain"); support predicate = `levels < 2`
  (one level can't bracket); seabed **cross-section tool** along analysis transects. Gates `103_depare_*`,
  `103_section_*`, `103_sndonly_support.png`.
- **Channels from coherent components** (fix dd41b3b) — connected components + PCA elongation, not
  scattered per-face curvature. See DECISIONS 2026-06-27.
- **#106 — gallery viewer + 2-click cross-section** gate; classifier library-ized to
  `src/geomorph/feature_support`; node↔C++ profile parity in ctest. Landed in f6310bc; task closed
  (moved to `backlog/completed/`, 255ccc8).
- **#107 — coastline/quay wall to zero datum** (water breaks to 0, quay height). Landed in f6310bc; wip
  (visual gate pending).
- **#109 — repo now English-only** (comments/docs/logs/rules/memory).
- **#110 — dedup CLOSED.** archcheck `--duplication src` **19 → 0** pairs (shared `export/mesh_faces.h`,
  `interpolate/face_data.h`, `io_util.h`, `export/json_util.h`, `point.h`/`dcel`/`tin_field` helpers);
  CI now runs archcheck `--diff` on push to catch copy-paste without a PR (9516c14). Landed f6cd6e1/28b750b.
- **#086 — corner-smooth the synthetic test chart** (pointwise Chaikin on constructed, grid-snapped
  points; bracket verified ≤18 mm off isobath) fixes the marching-squares acute-angle artifact without
  smoothing real ENC input; spec now states the synthesis-vs-pipeline phase boundary (CLAUDE.md, BRIEF.md,
  #086, DECISIONS 2026-06-27). Landed d27f457 (feature) + ad8e709 (test) + 40ccdfc (docs).
- **Viewer raw-isobath layer + contour diagnostics** (fe0960b) — `map/contours-raw` layer shows
  un-generalized contours under the thinned/corner-smoothed ones; `contour_density` gained
  `reportAngles`/`reportJunctions`/`reportLevelFit` (the diagnostics that located the #086 root cause and
  proved bracket safety). Viewer launch/export/layers now documented in `docs/VIEWER.md`.
- **Clean-room: 7 stop-point citations approved** (dad618f) — public sources recorded for
  032/034/035/036/054/055/092 (PIANC 121, He et al. 2024, Mannarini et al. 2016 VISIR-I, Hugentobler 2004,
  Petrie & Kennie 1987, …); 5 stop-flags lifted, 032/036 stay documented frontier heuristics. Decision
  sheet: `backlog/citation_decisions.md`.
- **Backlog cleanup** (255ccc8) — 6 finished tasks moved to `completed/` (066, 072, 087, 099, 106,
  `_triage`), 044 parked to `future/`, `backlog/backlog_review.md` refreshed.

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
[x] sparse/sounding-only input: DEPARE→isobaths, sounding-density support, honest census (#103)
[x] gallery viewer + 2-click cross-section gate; feature-support library (#106)
[x] coastline/quay → zero datum (#107, wip — visual gate pending)
[x] channels from coherent connected components, not per-face curvature (dd41b3b)
[x] 094 wall-aware contour extraction — isobaths snap to break-line at wall (3621a78)
[~] curvature/flow/thalweg/carve/DDT/sliver/skeleton — partially implemented as experiments/gates
[ ] product closure: 085 visual probe gate · 083 skeleton+anchor thalweg
[ ] validation/story: honest per-region RMSE + confidence/advisory framing, no false "geomorph beats P1"
```

## What already exists

- **Gates:** Stages 1–3 closed; Stage 4 has honest negative gate
  `gates/stage4_honest_geomorph_vs_naive.png`, a set of experimental gates
  (`headline_*`, `confidence_analytic.png`, `084_ddt_*`, `skeleton_083a.png`, wall/profile, etc.), and
  the #103 set (`103_depare_*`, `103_section_*`, `103_sndonly_support.png`). The #106 gate is the
  interactive gallery viewer (by design, not a PNG).
- **Product pipeline:** `predicates`/`quantizer`/`grid` + sparse chart ingest (now incl. DEPARE-only and
  sounding-only) → CDT/DCEL/wall barrier → `tin_field` P1 baseline → `CloughTocher` display/advisory
  surface → confidence → VTK/viewer/probe/gallery export.
- **Experiment pipeline:** `MLS/TangentBlend`, DDT, sliver/off-center refinement, thalweg/skeleton/carve,
  local feature detectors, Hormann/placement backlog. These modules are not product default without
  separate decision and gate.
- **Tests:** `leadline_tests` + node↔C++ profile parity in ctest. `scripts/check.sh` remains canonical
  heavy gate (lint + pre-push build/ctest). 299 test(s), 0 failed (`leadline_tests`, LL_TEST cases);
  ctest suites 2/2 green (`leadline_tests`, `gallery_profile_parity`) — verified 2026-07-02.
- **Quality/CI:** `.clang-format`, `.clang-tidy`, `scripts/check.sh`, `.github/workflows/ci.yml`.
- **License:** `LICENSE` — MIT. Repo is now English-only (#109).
- Real data fixtures: `tests/fixtures/real/{trench_80.grid, enc_us5ny1cm_sub.chart, SOURCE.md}`.
- Backlog: Stage 4 currently conducted via WIP 083/085/095/096/103/107 (experiments 063/084/086 also
  open) and new 108 (+088–093/098 upscale block). GitHub: `blurman-ai/leadline` (private).

## Blockers / expectations

- **085 probe viewer gate**: code infrastructure exists, but interactive visual gate must be
  accepted by author's eyes.
- **083 skeleton+soundings thalweg**: current primary path for channels; blocks honest closure of
  asymmetric channels/flat pockets.
- **#107 coastline zero-datum**: shipped but still wip — author's visual gate pending.
- `scripts/check.sh` is considered canonical check; manual `ctest --test-dir build` on CMake 3.18 may
  show 0 tests, must run from build directory or via hook.

## Next step

1. Advance 085 to visual `/view`-gate and make probe mandatory channel for new feature tasks.
2. Continue 083 as primary channel/thalweg path (087 closed as a rejected spike, see
   `backlog/completed/`); 088 requires visual audit of per-face vs vertex-gradient first; 089–091 depend
   on this block.
3. Author's visual gate on #107 (coastline zero-datum).
