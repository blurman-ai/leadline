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
- [ ] The first emitted surface and its layer names follow `surface::kDefaultSurfaceMethod`, so one flip
      moves CLI and viewer together; an explicit `--surface` still overrides.
- [ ] A test asserts the emitted layer prefix equals `surfaceMethodInfo(kDefaultSurfaceMethod).summaryPrefix`.
- [ ] `docs/VIEWER.md` states which surface is shown by default and how to switch.

## Rules
Do not silently drop the `canonical` layer: the viewer keeps it as an explicit alternative (its job is
comparison), only the default moves.
