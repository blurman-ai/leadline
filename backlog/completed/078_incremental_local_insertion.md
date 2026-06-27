# 078 — Incremental local point insertion into CDT (refinement perf)

## Problem
After 076, a single CDT build is fast (~1.3s on 24k), but sliver refinement (072/077) performs **N full
rebuilds** (`delaunayConstrained` from scratch each pass) → insert-demo 12 passes ~38s. Each inserted
point changes only a LOCAL cavity — no need to rebuild everything.

## Goal
Expose primitive **`insertPointInto(...)`**: insert ONE point into an EXISTING triangulation locally —
Bowyer–Watson cavity around the point via adjacency (structure from 076), without full rebuild.
Refinement then inserts incrementally (O(locally) per point).

## Constraints
- Exact integer predicates (CLAUDE.md §3) — do not touch.
- **Output = as if rebuilt from scratch** (Delaunay is unique): set of triangles matches.
- Constrained edges are preserved (re-legalization respects constraints; point strictly inside face/on
  free edge — no constraint intersections introduced, v1).
- Determinism: same input → identical output.

## Checks/gates
- [x] Insert K points incrementally == build from scratch (set-identical) on fixture AND real chart.
- [x] All `ctest` green; determinism; lizard/format clean.
- [x] Perf: primitive is local (O(locally) per point), relies on adjacency from 076 without rebuild.

---

## DONE (commit 64ee58e). How it works

`IncrementalDelaunay` in `src/cdt.cpp` (lines ~691–759): long-lived mesh = same `Builder` from 076
(adjacency + walk + BFS-cavity), but **super-triangle and `vertTri_` survive insertions**.

- `Impl` holds shared vertex buffer `verts_` (seed + super-triangle); `Builder.v` is a reference to it
  (vector identity is stable on `push_back`).
- `insertVertex(p)` appends point to buffer and calls `b_.insert(ip)`: **local** cavity around point,
  without full `delaunayConstrained` from scratch.
- `snapshot()` — live triangles without super-vertices, vertex indices are remapped (`remap`: super-triangle
  is cut, real ones shift by −3) → output matches `delaunay()`.

### What it is controlled by / bounds (v1)
Point strictly inside face/on free edge — no constraint intersections introduced. Exact integer predicates
are not touched. Determinism: same input → identical output.

### How to diagnose / test-gates (`tests/cdt_test.cpp`, green)
- `incremental_set_identical_to_scratch_general` — incremental == from scratch (set of triangles matches).
- `incremental_snapshot_is_delaunay` — snapshot is valid by Delaunay.
- `incremental_is_deterministic` — byte-for-byte across runs.
- `incremental_set_identical_on_real_enc_subset` — set-identical on nodes of real ENC US5NY1CM subset.

### Dependencies
Relies on 076 (adjacency/walk). Unblocks incremental refinement path (072/077) — where it will call
`insertVertex` instead of full rebuild.

## Dependencies / connections
- **076** (adjacency + walk) — DONE, provides structure for local cavity.
- Unblocks perf in **077** (step 2) and incremental `refineSliverFansIter` (072).

## Source
Bowyer 1981 / Watson 1981 (incremental Delaunay); Shewchuk *Triangle* (incremental insertion).

## Files (isolated)
`src/cdt.{h,cpp}` (+ corresponding test). Do NOT touch geomorph/main/viewer.
