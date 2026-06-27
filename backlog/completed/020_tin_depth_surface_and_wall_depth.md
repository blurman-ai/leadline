# 020 — TIN depth surface + honest wall node depth

- Stage: 3
- Module: INTERPOLATE / CDT
- Complexity: medium
- Depends on: 015, 016, 017
- Blocks: 021, 022

## Goal

Provide **depth-bearing TIN** — depth surface over CDT (P1/linear on faces) and remove
0.0 stub at wall nodes (else false shallow "spike" in deep water breaks interpolation).

## What to do

- `resolveWallNodeDepth(dcel, wallNode, depth)`: each wall node (mask `wallNode` from
  `cdtInputFromChart`) gets depth of nearest non-wall neighbor by one-ring DCEL (squared
  edge length; ties → smaller index). Deterministic, from chart.
- `CdtInput` carries `std::vector<bool> wallNode` (true for nodes first created by wall).
- `tin_field.{h,cpp}`: `TinField{ct, depth}`, `buildTinField(ct, depth)` (assert
  size==vertices), `faceDepths(tin, face)` → three corner depths in vertex order.

## Acceptance (DoD)

- Wall nodes after fix ≠ 0 and equal depth of real neighbor (test with "teeth" against spike).
- Non-wall depths unchanged; originals-exact holds.
- Determinism: two runs identical.

## Public sources

de Berg et al. *Computational Geometry* §9 (TIN, piecewise-linear field); Shepard 1968
(k=1 nearest-neighbour gap-fill). See DECISIONS 2026-06-20 (Stage 3).

## Clean-room notes

Single z-value does NOT convey two-sided wall jump — z-duplicate deferred to Stage 4 (honestly).

---

## Result (completed 2026-06-20)
- **Implemented:** `resolveWallNodeDepth(dcel, in)` in `cdt_input` (+ mask `CdtInput.wallNode`);
  `tin_field.{h,cpp}` (`TinField{ct, depth}`, `buildTinField` with alignment assert, `faceDepths`).
- **How it works:** wall node first created by wall (not coincident with sounding) carries
  stub 0; resolve takes depth of nearest non-wall neighbor by one-ring DCEL (squared edge
  length; ties → smaller index). `faceDepths` gives three corner depths of face (order a,b,c).
- **Verified:** `wall_depth_test` ("teeth": wall nodes 0 → real depth 10..14, non-wall
  untouched, determinism); `tin_field_test` (alignment + faceDepths).
- **Controlled by:** chart structure only; no tuning params.
- **Linked to:** feeds [021](021_face_marching_contour_tin.md); depth — Shepard k=1 (DECISIONS).
- **Diagnostics:** if wall on gate has shallow "bullseye" — resolve didn't work / neighbor beyond wall.
