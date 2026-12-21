# 180 — Interoperability exports (experimental): GeoJSON/GeoPackage isobaths, S-102-style grid as a derived product

> **Note 2026-12-21: zero-dependency WGS84 GeoJSON, FlatGeobuf, and GLB CLI exports (`leadline export` + `GEOREF`) are split into active product ticket #243. This future ticket retains only the GDAL-dependent GeoPackage / S-102 gridded export.**

- Stage: web
- Module: EXPORT
- Complexity: medium — export/, georef.h; must not feed back into the pipeline
- Depends on: #171, #176, #177
- Blocks: —
- Wave: 6 (start when every "Depends on" ticket is merged)
- Touches: src/export/gis_* (new), DECISIONS.md (append)
- Executor: agent
- Filed: 2026-12-08 (audit of the week 2026-11-30 … 2026-12-07)

> **Frozen 2026-12-09 (author, #192):** the external-user web product waits until Stage 4 closes and Stage 5 delivers its figure. Merged code stays as is; do not start or extend this ticket.

## Goal
Users can take results into QGIS/ArcGIS/Global Mapper: isobaths with level/synthetic/confidence attributes, and — explicitly as a derived, advisory, export-only product — an S-102-style gridded surface sampled from the TIN with an uncertainty layer.

## Why (evidence)
Users' tools are grid- and GIS-based; S-100/S-102 readiness is use case 4 in BRIEF §0.5. AGENTS.md bans grids as a *pipeline* structure, not as an export, so the export must be one-way and labelled advisory.

## Scope
- GeoPackage/GeoJSON via GDAL (from #177).
- Gridded export: sampling the TIN at a user cell size + confidence band; metadata states *advisory, not for navigation*.
- DECISIONS entry clarifying export-vs-pipeline boundary.

## Definition of Done
- [ ] Opens in QGIS with correct georeferencing; caveat present in metadata.

## Rules
Work in branch `t/180-*` (own worktree). Stay inside **Touches**; if you must edit another file, say so in the PR. Rebase on `master` before the PR; ctest + lint green. Close per backlog/README.md (move to completed/ with How it works / Diagnostics).
Clean-room, TIN-only, exact predicates, advisory framing — AGENTS.md §1–§6 apply unchanged.
