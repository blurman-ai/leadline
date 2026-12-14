# 211 — the viewer's default-visible product surface is still hard-coded `canonical`

- Stage: 4
- Module: TOOLS
- Complexity: quick_win — `src/cli/viewer_export.cpp` (one call site, layer names), one viewer-export test
- Depends: #172 (default flip)
- Blocks: —
- Wave: 1 of the post-#172 wave
- Touches: `src/cli/viewer_export.cpp`, `tests/` (viewer/gallery export assertions), `docs/VIEWER.md`
- Executor: agent
- Filed: 2026-12-14 as a side finding of #172

## Goal
After #172 the CLI product default is `tension`, but `viewer-export` still emits `SurfaceMethod::Canonical`
as the first (default-visible) surface and names its layers `surface/canonical`,
`map/contours-canonical`. The viewer therefore shows a different product than `leadline densify`.

## Why
`src/cli/viewer_export.cpp:31-33` hard-codes the enum instead of using the registry default, and its
comment claims "the default-visible surface is the product `canonical`". #172 could not fix it (outside its
Touches) and recorded it in `STATUS.md`.

## Definition of Done
- [x] The first emitted surface and its layer names follow `surface::kDefaultSurfaceMethod`, so one flip
      moves CLI and viewer together; an explicit `--surface` still overrides.
- [x] A test asserts the emitted layer prefix equals `surfaceMethodInfo(kDefaultSurfaceMethod).summaryPrefix`.
- [x] `docs/VIEWER.md` states which surface is shown by default and how to switch.

## Rules
Do not silently drop the `canonical` layer: the viewer keeps it as an explicit alternative (its job is
comparison), only the default moves.

## How it works
`emitViewerProductSurfaces` (`src/cli/viewer_export.cpp`) builds the primary product surface through
`leadline::buildSurface` and emits it first, so the viewer's default-visible surface is the registry
default (`surface::kDefaultSurfaceMethod`, `tension` since #172). It then emits `canonical` second as the
comparison alternative; when the primary is already `canonical` no duplicate is emitted. Layer names come
from the registry `SurfaceMethodInfo`: the method token is `summaryPrefix` without its trailing `-`
(`tension-` -> `tension`; `naive` falls back to `name`), giving `surface/<token>` and
`map/contours-<token>`. `tension` keeps its `#b197fc` tint, other methods `#ff9f40`.

## What controls it
`viewer-export <outdir> [--surface naive|canonical|strip|tension]` — no flag uses
`surface::kDefaultSurfaceMethod`; `--surface <name>` looks the name up in `surfaceMethodRegistry` and
makes that method the first emitted surface. The change is display-only; the product default itself is
still `surface::kDefaultSurfaceMethod` (§161/#172).

## What it connects to
- #161 surface registry (`buildSurface`, `surfaceMethodInfo`, `findSurfaceMethod`) — the single source
  for method names, layer tokens and the default.
- `leadline densify` (`src/cli/densify.cpp`) — both CLI and viewer read the same
  `surface::kDefaultSurfaceMethod`.
- `docs/VIEWER.md` — scene command, default surface and the `--surface canonical` switch documented.
- `tests/viewer_json_test.cpp` — `viewer_product_surface_default_follows_registry` asserts first
  emitted surface/layer follow the registry default, canonical remains present, and an explicit primary
  override emits canonical first alone.

## Diagnostics
- Unit check: `./build/debug/leadline_tests | grep viewer_product_surface_default` (full `ctest` green,
  539 tests). The test is dynamic in `kDefaultSurfaceMethod`, so a future registry flip keeps it valid.
- Manual scene check on the default analytic export: `probe_scene.js` first surfaces are
  `surface/tension`, `surface/canonical`, `surface/naive`, with contour layers
  `map/contours-tension` and `map/contours-canonical`; with `--surface canonical` the first surface is
  `surface/canonical` and `surface/tension` is absent.
- No new gate image: this ticket moves which already-built product surface the viewer shows first; no
  geometry or pipeline change.
