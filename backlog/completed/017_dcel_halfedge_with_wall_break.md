# 017 — DCEL: half-edge topology + adjacency break at walls

- Stage: 2
- Module: DCEL
- Complexity: hard
- Depends on: 015, 016
- Blocks: 018, 019

## Goal

Own half-edge (DCEL) structure over `Triangulation`: explicit adjacency of faces/edges for
downstream stages (gradient, flow, contouring over TIN). Per-edge flags `constrained`/`wall`.
**Through a `wall` edge adjacency is broken:** traversal and point location don't cross
wall (BRIEF §6, Stage 2 — "nothing flows through wall").

## What to do

- `Dcel` from vertices+triangles: for each directed edge — half-edge with `origin`,
  `twin`, `next`, `prev`, `face`. Outer face — single (super-face) or explicit marker.
- Twin pairing by undirected edge (hash/sort index pairs — deterministically, no hash-order
  affecting output).
- Transfer `constrained`/`wall` flags to half-edges (both sides of edge).
- Traversal primitive that **does not cross** `wall` (twin across wall is barrier).

## Acceptance (DoD)

- Topology valid: `twin(twin(h)) == h`, `next` traverses face (3 steps → original),
  each internal edge has exactly 2 half-edges.
- Euler: V − E + F consistent with triangle count.
- Traversal across wall forbidden (test: neighbor beyond `wall` inaccessible).

## Public sources

Muller & Preparata 1978 / de Berg et al. *Computational Geometry* (DCEL — standard). Public.

## Clean-room notes

Standard textbook DCEL; own implementation, no external graph libraries (CLAUDE.md §4).

---

## Result (completed 2026-06-20)
- **Implemented:** `dcel.{h,cpp}` — `buildDcel(ConstrainedTriangulation)` → `Dcel{vertices, halfEdges}`;
  `neighborFace`, `halfEdgeDest`.
- **How it works:** 3 half-edges per triangle (origin/next/face), twins paired by directed
  edge via `std::map` (deterministically), flags `constrained`/`wall` transferred to both
  half-edges of constraint. `neighborFace(he)` = face beyond twin, **but −1 if `wall`**
  (barrier) or hull boundary — traversal/point location don't cross wall.
- **Verified:** `tests/dcel_test.cpp` — topology (twin(twin)==he, next-cycle length 3),
  Euler V−E+F==2, and key: wall half-edge has twin but `neighborFace==−1`, normal internal
  ones — traversable. Geometric "no flow" — in `stage2_invariants_test.cpp`.
- **Controlled by:** built from output of [015](015_cdt_constrained_edges.md); no params.
- **Linked to:** topology for Stages 3–4 (gradient/flow/TIN contouring); own, no external
  graph libraries (CLAUDE.md §4); DCEL — standard (de Berg et al.).
- **Diagnostics:** `neighborFace` across wall must give −1; violation → leak through wall.
