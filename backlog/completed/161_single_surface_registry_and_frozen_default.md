# 161 — One surface-method registry, a frozen product default, and tension reachable from the CLI

- Stage: 4
- Module: INTERPOLATE / BUILD
- Complexity: medium — densify.{h,cpp} (217 lines, 3 build paths), main.cpp cmdDensify, tension_recompute.cpp, crossband_bench variant switch
- Depends on: —
- Blocks: #162, #163, #170, #175
- Wave: 1 (start when every "Depends on" ticket is merged)
- Touches: src/densify.{h,cpp}, src/main.cpp (cmdDensify only), tests/densify_*, DECISIONS.md (append)
- Executor: agent
- Filed: 2026-12-08 (audit of the week 2026-11-30 … 2026-12-07)

## Goal
`leadline densify` selects its surface through one registry (`naive | canonical | strip | tension`), every method is reachable from the CLI with the same flags the viewer and the bench use, and the default changes only through a recorded promotion.

## Why (evidence)
Between 2026-12-01 and 2026-12-07 the product default changed three times (strip default `853f77a` → back to naive `97d51ca` → canonical scheduler `b2f1d95`), #154 then showed the canonical default buys no measurable shape (`sched/coarseonly = 1.0006`), and the most promising surface (`tension_surface`, #158/#159) is reachable only from `tension_viewer_recompute` and lab tools — not from `densify`. Three entry points, three flag dialects.

## Scope
- `enum class SurfaceMethod` + one `buildSurface(chart, method, params)` in `src/densify.{h,cpp}`; naive/canonical/strip/tension become entries, not branches.
- `densify --surface <name>`; keep `--naive`/`--strip` as deprecated aliases for one release.
- Default stays `canonical` until #170 decides; append a DECISIONS entry with the rule *the default changes only with a hold-out gate report + DECISIONS entry* (#166 copies it into CLAUDE.md).
- Out of scope (to stay parallel-safe): `crossband_bench` moves to the registry in #170, the viewer worker in #175.

## Definition of Done
- [x] `densify --surface tension` output byte-identical to the viewer worker for the same chart/params (test).
- [x] `--naive` / `--strip` `.iso` byte-identical to the previous binary.
- [x] ctest green, lint green.

## Rules
Work in branch `t/161-*` (own worktree). Stay inside **Touches**; if you must edit another file, say so in the PR. Rebase on `master` before the PR; ctest + lint green. Close per backlog/README.md (move to completed/ with How it works / Diagnostics).
Clean-room, TIN-only, exact predicates, advisory framing — CLAUDE.md §1–§6 apply unchanged.

---

## How it works

`src/densify.{h,cpp}` owns the product-surface registry. Four entries —
`naive`, `canonical`, `strip`, `tension` — are stored in `surfaceMethodRegistry()` with their CLI name,
summary prefix, and build function. The single entry point is:

```cpp
SurfaceBuild buildSurface(const SparseChart &chart, surface::SurfaceMethod method, const SurfaceParams &params);
```

Every entry returns the same `SurfaceBuild`: the TIN that was actually sliced, the append-only `CdtInput`
provenance where the method has one, the extracted `IsoLevel` vector, the exact land mask used by slicing,
and the CLI summary detail. The shared slicing tail remains `sliceChartSurface`, so level selection,
adaptive/uniform stepping, and land masking do not diverge between methods.

The product enum is `leadline::surface::SurfaceMethod`, not a second unscoped `leadline::SurfaceMethod`:
that outer name was already owned by the Stage-4 per-face estimator in `interpolate/aniso_estimator.h`.
This kept the ticket inside its declared Touches instead of renaming the estimator across the repository.

The `tension` entry deliberately mirrors the viewer worker's computational pipeline: build the base
wall-resolved TIN, pass a fresh `cdtInputFromChart(chart)` into `buildTensionSurface`, then slice the
returned TIN. `buildTensionSurface` itself is `prepareTensionMesh` + `solveTensionSurface`, the exact
two-phase path the interactive worker uses. The `.iso` serializer is now `leadline::writeIso` in
`densify.cpp`, so tests compare the real byte contract rather than a copy of it.

## What controls it

- Product default: `leadline::surface::kDefaultSurfaceMethod`, currently `Canonical`. It is frozen by
  DECISIONS 2026-12-08: changing it requires a hold-out gate/promotion report plus a dated DECISIONS
  entry naming evidence, old/new default, and rollback condition.
- CLI selection: `leadline densify <chart> <out.iso> [interval] [maxDepth] --surface
  naive|canonical|strip|tension [--uniform]`.
- Deprecated aliases for one release: `--naive` and `--strip` select the same registry entries.
- Tension knobs use the viewer/bench spellings: `--tension-scale`, `--tension-density`,
  `--tension-max-free`, `--tension-odt`, `--tension-pcg`, `--tension-warm`, `--tension-power`,
  `--tension-fc-normal`, `--tension-aniso`, `--tension-curv-gain`, `--tension-bank`,
  `--tension-thalweg`, `--tension-no-depare`, `--tension-navier-contours` /
  `--no-tension-navier-contours`, `--tension-adaptive-power` / `--no-tension-adaptive-power`.

## What it connects to

- `src/main.cpp` `cmdDensify` parses CLI flags into `SurfaceParams` and calls only
  `buildSurface`; it no longer carries per-method build branches.
- Existing public pipelines `densifyChartStrip` and `densifyChartCanonical` remain compatibility
  wrappers and are reused by their registry entries, which is why the alias outputs stayed byte-identical.
- `src/export/tension_recompute.cpp` is still the viewer worker implementation; #175 will move the worker
  itself to this registry. `tools/crossband_bench.cpp` is intentionally unchanged here; #170 moves the bench.
- #162 is the intended next consumer for a generated parameter schema stamped into outputs.

## Diagnostics

- Registry shape and frozen default: `surface_registry_is_complete_and_frozen_default` in
  `tests/densify_test.cpp`.
- Viewer parity: `densify_surface_tension_matches_viewer_worker_pipeline` compares the registry result
  with the viewer worker path (`prepareTensionMesh` + `solveTensionSurface`) exactly — node vectors,
  depth vectors, land masks, isobath doubles, and real `.iso` bytes.
- CLI evidence on `tests/fixtures/real/enc_us5ny1cm_sub.chart` (`interval=1`, `maxDepth=50`):
  - `--naive` adaptive SHA256 before/after:
    `fa71362e9bd49d2bfa43795ff7c9ad2c7ae7ecfb0191ce01ee6436f4817b8dcd` (unchanged);
  - `--naive --uniform` SHA256 before/after:
    `68f2f5bca807f5ad665e3b53bc22efa96572ba893aff9733800e120e3490b5ba` (unchanged);
  - `--strip` adaptive SHA256 before/after:
    `e09130cbc60723787f5daff2896abbabb75973c7866b11de93baf61122ddc511` (unchanged);
  - `--strip --uniform` SHA256 before/after:
    `9acad160e9c630c22f42a48e7d6cea23f7587ea894c1d29321d36d96cc9ea2b2` (unchanged).
- Tension CLI smoke (`--surface tension --tension-max-free 300 --tension-odt 1 --tension-warm 20
  --tension-pcg 40`) produced 14 levels / 660 segments, nodes `127->430`, and invariants
  `dangling_interior_ends=0 isobath_on_land=0`.
- No new visual gate image is attached: this ticket changes selection/API plumbing and reaches an
  already gated surface; it introduces no new geometry or rendering method. The acceptance evidence is
  byte parity plus invariant tests.
