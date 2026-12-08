# 176 — Binary scene transport (GLB + FlatGeobuf/GeoJSON) instead of nested-array JSON

- Stage: web
- Module: EXPORT
- Complexity: medium — export/probe_json.cpp, viewer_json.cpp, json_util.h
- Depends on: #162
- Blocks: #178, #180
- Wave: 3 (start when every "Depends on" ticket is merged)
- Touches: src/export/glb_writer.* (new), src/export/fgb_writer.* (new), tests/glb_*
- Executor: agent
- Filed: 2026-12-08 (audit of the week 2026-11-30 … 2026-12-07)

## Goal
Surfaces travel as glTF/GLB meshes with custom attributes (depth, confidence, provenance original/inserted) and isobaths as FlatGeobuf (GeoJSON for export), so a 500k-face chart loads in the browser in seconds.

## Why (evidence)
Scenes are emitted as JSON with `vertices: [[x,y],…]`, `z: […]`, `triangles: [[a,b,c],…]` and parsed with `triangles.flat()` in the browser. AU439145 has 559k faces — this format will not scale and doubles memory on both ends.

## Scope
- GLB writer in C++ (no new heavy deps; a minimal writer is ~200 lines) with `_DEPTH`, `_CONFIDENCE`, `_PROVENANCE` attributes.
- Isobaths: FlatGeobuf with level, synthetic flag, confidence.
- Coordinates: local metres + georef header (the chart's GEOREF) so the client can place it on a basemap.

## Definition of Done
- [ ] AU439145 scene: size and load time measured vs JSON (target ≥5× smaller).
- [ ] Golden test: GLB round-trip equals the TIN.

## Rules
Work in branch `t/176-*` (own worktree). Stay inside **Touches**; if you must edit another file, say so in the PR. Rebase on `master` before the PR; ctest + lint green. Close per backlog/README.md (move to completed/ with How it works / Diagnostics).
Clean-room, TIN-only, exact predicates, advisory framing — CLAUDE.md §1–§6 apply unchanged.
