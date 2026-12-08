# 178 — Web client: plan-first workspace with 3D, sections, schema-driven parameters, runs and A/B compare

- Stage: web
- Module: VIEWER
- Complexity: hard — replaces tools/viewer/{viewer,gallery,insert,steps}.{html,js} (≈1.2k lines vanilla JS + vendored three.js)
- Depends on: #162, #176, #179
- Blocks: #185
- Wave: 4 (start when every "Depends on" ticket is merged)
- Touches: web/client/ (new)
- Executor: agent
- Filed: 2026-12-08 (audit of the week 2026-11-30 … 2026-12-07)

## Goal
One web app where the main view is the 2D chart (plan), with a synced 3D view, a cross-section drawer, a parameter inspector generated from the schema, a history of runs, and an A/B swipe between any two runs (e.g. naive vs product).

## Why (evidence)
Hydrographers verify mostly on flat 2D displays and use 3D to spot features (IHR 29(2) 2023 review); Leapfrog users praise dynamic updates and easy sections; ArcGIS Pro users complain about ribbons and tool hunting. The current viewer is 3D-only, four separate pages, dark, with hand-wired knobs.

## Scope
- Stack: TypeScript + Vite; deck.gl (OrbitView/MapView) + MapLibre basemap; no ribbon — left layer tree, right inspector, bottom section drawer, ⌘K command palette.
- Runs: every recompute is a run (params hash), pin/compare/share by URL.
- Section tool: click two points → profile of source contours, every visible surface, truth if present, confidence band.
- Exports: PNG figure with caveat, GeoJSON isobaths, GLB surface.

## Definition of Done
- [ ] Parity with today's viewer features (layers, section, knobs, landmarks) on the three presets.
- [ ] Usability check with the author: build a run, compare to naive, export a figure in < 2 min.

## Rules
Work in branch `t/178-*` (own worktree). Stay inside **Touches**; if you must edit another file, say so in the PR. Rebase on `master` before the PR; ctest + lint green. Close per backlog/README.md (move to completed/ with How it works / Diagnostics).
Clean-room, TIN-only, exact predicates, advisory framing — CLAUDE.md §1–§6 apply unchanged.
