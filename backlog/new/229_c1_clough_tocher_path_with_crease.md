# 229 — Opt-in C1 surface path: Clough–Tocher patches with a crease at source isobaths

- Stage: 4 product surface (prototype)
- Module: INTERPOLATE / CONTOUR
- Depends on: DECISIONS 2026-12-18; normals from #227 when available (until then the present slope targets)
- Complexity: hard

## Goal

A prototype C1 surface on the TIN — Clough–Tocher split of every face, cubic patches — that is C1 inside each
strip between source isobaths and creases across them, reproduces every chart vertex and contour exactly,
and stays inside the strip when the node gradients satisfy the range-restricted conditions (Schumaker &
Speleers 2010; Kong, Ong & Saw). Contour the cubic patches for the hidden-isobath comparison.

## Check

On 2–3 frozen sites (≤ 50 m): exact reproduction of source contours, no value outside its strip, the
hidden isobath compared with the P1 surface on the same nodes, sharp turns counted by the #199 measurer.
Behind a flag; the product default and the `.iso` format unchanged.
