# 092 — Contour correspondence + slope-lines (source of gradient field: morphological neighbor on adjacent contour)

- Stage: 4 (foundation layer for 088/090/091)
- Module: GEOMORPH / INGEST (contour graph)
- Complexity: hard
- Depends on: contour_extract (exists), 083 (contour skeleton = locus of ambiguity), 030/088 (gradient for slope-line tracing)
- Blocks: 090, 091 (and feeds 088)

## Goal

Fill the gap **between the contour graph and the gradient field**. Given a point on the 10 m isobath — **which
point on the 20 m isobath is its morphological neighbor?** From this correspondence arise: gradient direction,
Hormann distance, channel axis, ridge axis. Currently, the gradient field (088) exists, but its
**source** between sparse contours is not formalized — this layer provides it. This is the next
major unknown in the architecture.

## Why the layer (what it feeds)

- cross-sides of **Coons strip (090)** = slope-lines between corresponding points;
- **Hormann distance (091)** = distance along slope-line to each contour;
- **channel/ridge axis (089)** = where correspondence BRANCHES/is ambiguous (medial axis);
- **macro slope direction** where local TIN gradient is flat (between sparse contours) — 088.

## What to do (TIN / contour graph native, no raster — C2)

### 1. Contour graph
Nodes are contours (level polylines), edges are "adjacency" (contour N borders N+1 across a strip with no
intermediate level). Partially exists (contour_extract + DEPARE ladder) — formalize adjacency
as a graph (who is whose neighbor, via what strip).

### 2. Point correspondence — several methods, **compare visually** (author's canon)
- **nearest-point**: nearest point on adjacent contour. Cheap; wrong on bends/channel asymmetry.
- **normal-ray**: ray along contour normal until intersection with adjacent contour. More accurate directionally; ray may
  miss or hit wrong contour → handle miss.
- **mutual-nearest**: A↔B mutually nearest — stable subset (stable matching principle);
  these are anchors, correspondence interpolated between them.
- Choice/combination — parameter; compare on gate how method affects slope-lines.

### 3. Slope-line tracing
- Connecting curve between corresponding points = **integral curve of gradient field (088)** from
  contour N to N+1 (steepest descent), consistent with local gradient.
- **SSSC** (Steepest Slope Segment Chain) — as **lineage** of idea "chain of steepest segments",
  but **TIN-native** (along DCEL faces/edges), WITHOUT raster fill (C2). Cite
  Ardiansyah-Yokoyama 2002 as source of concept, implement via DCEL.

### 4. Ambiguity at saddles + branching at channels/ridges
- Where a contour point "looks at" TWO adjacent contours (or slope-line bifurcates) — correspondence
  is ambiguous. **Locus of ambiguity = medial axis / contour skeleton (083, Thibault-Gold) =
  ridge/valley line.** This is NOT a bug — it is a signal of feature axis.
- **Branch selection:** for channels slope-lines from both banks converge on axis (thalweg); for ridges —
  diverge from axis. Branch selection rule = sign of plan curvature (089/corridor) + proximity to which bank.
- At **saddles** correspondence is not uniquely defined → mark, low confidence, **do not fabricate**.

## Gate + test (visual method comparison — author's canon)

- **Gate (/view):** draw slope-lines/correspondences with THREE methods (nearest / normal-ray / mutual)
  on tile — see where they diverge, where they sit on axis; contour skeleton (083) on top — see that
  locus of ambiguity = feature axis.
- **Invariant tests:** (1) synthetic slope (parallel straight contours) — all three methods give
  perpendicular (known answer); (2) synthetic channel — slope-lines from banks converge on thalweg
  (medial axis); (3) mutual-nearest is symmetric (A→B and B→A coincide on anchors); (4) at saddle
  method **marks ambiguity**, does not output garbage; (5) determinism.

## Public sources

- **Hormann-Spinello-Schröder 2003** (slope-lines / gradient curves between contours — = 091).
- **Aumann, Ebner & Tang 1991** (structural lines from contours — already in GLOSSARY thalweg);
  **Thibault-Gold 2000 + Prasad 1997** (contour skeleton / medial axis = locus of correspondence
  ambiguity — task 083).
- **SSSC:** Ardiansyah & Yokoyama 2002, ISPRS J. 57(1):86-101, DOI 10.1016/S0924-2716(02)00117-X —
  steepest-slope-segment-chain concept (**lineage**; TIN-adaptation via DCEL, not raster fill C2).
- nearest / normal-ray / mutual-nearest correspondence — **RESOLVED 2026-06-27:** **Christiansen &
  Sederberg (1978), SIGGRAPH '78, DOI 10.1145/800248.807388** (nearest-point) and **Fuchs, Kedem &
  Uselton (1977), *CACM* 20(10):693-702, DOI 10.1145/359842.359846** (optimal min-cost; founding prior
  Keppel 1975, *IBM J. Res. Dev.* 19(1):2-11); slope-line skeleton **Dakowicz & Gold (2003), *IJCGA*
  13(4):339-357, DOI 10.1142/S0218195903001220**; mutual-nearest = stable matching **Gale & Shapley
  (1962), *Amer. Math. Monthly* 69(1):9-15, DOI 10.2307/2312726**. See DECISIONS 2026-06-27.
- Add GLOSSARY "contour correspondence / slope-line" at implementation.

## Clean-room notes

Methods are public (Hormann/Aumann/Thibault-Gold/SSSC); **no raster** (everything via contour graph/DCEL; SSSC —
concept, not raster fill); **does not insert new vertices** (this is a structure layer; insertion is done by 090);
confidence: ambiguous correspondences → low confidence (C5). Correspondence rules
(nearest/normal-ray/mutual) cited (DECISIONS 2026-06-27); mutual based on stable-matching (Gale-Shapley).

## Relationships with others (this layer — source)

- **092 → 088:** provides macro direction where local gradient is flat (sparse contours).
- **092 → 090:** slope-lines = cross-sides of Coons strip / spline profile axis; insertion point lies on them.
- **092 → 091:** Hormann distance = distance along slope-line.
- **092 ↔ 089:** locus of correspondence ambiguity = feature axis (channel/ridge).
- **092 ↔ 083:** contour skeleton (083) = locus of ambiguity; 092 **uses it, does not duplicate**.

## Do NOT

No raster (SSSC — concept only). Do not duplicate skeleton 083. Do not fabricate correspondence at saddles
(mark ambiguity). Do not insert vertices (that is 090).
