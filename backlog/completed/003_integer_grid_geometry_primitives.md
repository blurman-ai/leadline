# 003 — Integer coordinate grid + geometric primitives

- Stage: 0 (foundation)
- Module: PREDICATES
- Complexity: medium
- Depends on: 002
- Blocks: 004, 005, 006, 007, 008, 010

## Goal

Fix representation of coordinates on **integer grid** (BRIEF §2) and base
types on which exact predicates and the entire TIN are built. Originals are immutable.

## What to do

- `Point` with integer coordinates (`std::int64_t`), z as depth (scale fixed,
  COMF/SOMF-like quantization).
- Quantization world→grid and back: multiply by fixed factor, lossless
  on originals.
- Edge/vertex skeleton types (id handles), `immutable` flag for originals.
- Unit tests: round-trip quantization exact on originals; no overflow on given
  range.

## Acceptance (DoD)

- Test: original point after world→grid→world reproduced **exactly** (zero deviation).
- Test: coordinate range documented, no overflow.

## Public sources

IHO S-57 ed.3.1 (COMF/SOMF coordinate quantization) — public specification.

## Clean-room notes

Integer grid — standard public technique (S-57). Precision comes from integer
sign, not double (BRIEF §2).

---

## Result (completed 2026-06-19)
- **Implemented:** src/point.h (`Point`), src/grid.h (`kGridMax = 2^29`), src/quantizer.{h,cpp}.
- **How it works:** `Quantizer` world↔grid with fixed scale/origin; `toGrid` rounds to nearest node and asserts working range.
- **Verified:** tests/geometry_test.cpp — grid→world→grid exact (incl. `kGridMax-1`), rounding to node, Point equality.
- **Connects to:** `kGridMax` sets predicate precision bound (004) — justification in grid.h/DECISIONS.md.
