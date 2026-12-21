# 229 — C1 surface path: the existing Clough–Tocher surface with a crease at source isobaths and range-restricted gradients

> **Parked 2026-12-21 (product push): experimental C1 surface R&D paused while shipping v1 product.**

- Stage: 4 product surface (prototype)
- Module: INTERPOLATE / CONTOUR
- Depends on: DECISIONS 2026-12-18; normals from #227 when available (until then the present slope targets)
- Complexity: hard

## What already exists (read first)

- `src/interpolate/clough_tocher.{h,cpp}` — crease-aware C1 Clough–Tocher surface (#055, shipped 2026-07-02;
  creases by wall flag + dihedral, Botsch & Kobbelt 2004; `tests/clough_tocher_test.cpp`). Since the
  2026-12-03 insertion-zoo cleanup it is quarantined as display/validation machinery; display/export paths
  use it, production contouring reads the P1 TIN (DECISIONS 2026-12-08).
- #065 (merged here): free-edge folds of the CT surface on 14 of 100 EMODnet tiles, worst 8.88 m / 155.9°.
- Powell–Sabin C1 was measured and deleted (ALGO_WIKI, 2026-12-03). DECISIONS 2026-12-08 rejects stacking
  CT/Nielson/Hörmann/tension as parallel product methods: this ticket makes **one** C1 path, not another
  member of a zoo.

## Goal

Turn the existing CT surface into a candidate product path: C1 inside each strip between source isobaths,
a crease across each source isobath (DECISIONS 2026-12-18 explains why a C1 cubic cannot reproduce a bent
polyline contour without a zero gradient), every chart vertex and contour exact, and node gradients that
satisfy range-restricted conditions so the patch stays inside its strip (Schumaker & Speleers 2010,
CAGD 27(3):245–261; Kong, Ong & Saw). Contour the cubic patches for the hidden-isobath comparison.

## Check

First: explain or remove the #065 folds. Then on 2–3 frozen sites (≤ 50 m): exact reproduction of source
contours, no value outside its strip, the hidden isobath compared with the P1 surface on the same nodes,
sharp turns counted by the #199 measurer. Behind a flag; the product default and the `.iso` format unchanged.
