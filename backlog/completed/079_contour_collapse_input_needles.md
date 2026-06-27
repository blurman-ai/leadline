# 079 — Contour collapse: remove INPUT needles (≤1 cell, v2-relax)

## Problem
Some slivers are **input degenerate NEEDLES**: pairs of nearly-identical ORIGINAL contour vertices
(within FRACTIONS of a cell of each other, gcd-subpixel), connected by a constrained edge. **No insertion
removes them** (072/075/077 hit this floor — min-angle ~0° is set by INPUT). Fixed only at the source —
by merging close vertices (≤1 cell, allowed by v2-relax §2/§3, DECISIONS 2026-06-22).

## Goal
Pre-CDT pass: **merge adjacent contour vertices spaced < ~1 cell apart**, collapsing the degenerate edge.
Needle disappears BEFORE triangulation. This is not insertion (077) but merge — a separate operation.

## Constraints
- Merge only **adjacent vertices of ONE contour** (one level), distance ≤1 cell.
- Any displacement ≤1 quantization unit (v2-relax). Exact integer predicates — do not touch.
- **Contour topology is intact**: no self-intersections, no polyline breaks, shape ±≤1 cell.
- Bracket intact; determinism.

## Checks/gates
- On real chart: count of needles (subpixel constraint pairs, min-angle<1°) **drops to ~0**; measure before/after.
- Originals displaced by at most 1 cell (verify); no contour self-intersections; bracket=0 violations;
  `ctest` green; byte-for-byte determinism; lizard/format.

## Dependencies / connections
- **v2-relax §2/§3** (snap/displacement ≤1 cell) — DONE.
- Complements **077**: 077 removes interior depth-spanning slivers by insertion; 079 removes input needles
  by merging. Together = "finish off slivers". Flats (invalid-flat) — separate still (041/059).

## Source
Hobby 1999 *Practical Segment Intersection with Finite Precision Output*; Halperin & Packer 2002
*Iterated Snap Rounding* (bounded ≤pixel displacement without topological breaks).

## Files (isolated)
New module `src/preprocess/contour_collapse.{h,cpp}` (+ test) — standalone, takes contour vertices/constraints
as input, returns collapsed. Do NOT touch cdt/geomorph/main/viewer (I will integrate into pipeline after review).


## ✅ Completed (2026-06-23)
contour_collapse.{h,cpp}: collapse of input needles ≤1 cell. Tests contour_collapse_test.
