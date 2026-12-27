# 292 — Restored isobaths on depth-area borders

- Stage: 2 / 4
- Module: CHART MODEL / CDT INPUT / CLASSIFIER / CONFIDENCE / EXPORT
- Complexity: hard
- Started and closed: 2026-12-26, branch `t/292-restored-swe`
- Relates: #263, #270, #289, #293
- Rules: D1, D3, D4, I4, M1 of `docs/SURFACE_RULES.md`

## Result

Rule D4 is implemented. An exact shared edge of two depth areas restores level `L` when one range ends at `L` and
the other begins there. The matching is directional, not interval intersection: a broad 10–20 range does not meet a
13–13 area at 13. A zero-width range is not used as evidence because it has no opposite shallow/deep side and the
sparse chart block mixes DEPARE with DRGARE, which D4 excludes. Charted and already restored coverage is subtracted as
exact collinear integer lattice spans, including partial overlaps, so a line is never doubled. Edges on the chart frame
or outside it are not restored; real ingests anchor that frame to the DEPCNT box when contours exist.

A cartographic sounding on the wrong side vetoes the piece and is stored in `DepareRestoration::rejections` with the
piece and level. “Beside” is a chart-scale corridor: the median charted contour segment length, with DEPARE segment
length as fallback on contourless charts. No fixed metre constant is used. On the five corpus charts the veto count is
zero, so that path is covered by the synthetic test rather than by a real-chart example.

Restored segments carry `Segment::restored`. They are merged into the chart model before classification and surface
construction and are exact CDT constraints at their level. `withRestoredIsobaths` is idempotent, including when a
caller merges the model and then calls `cdtInputFromChart`. `filterRedundantDepare` does not treat a restored-only
contour as charted coverage, so DEPARE evidence cannot delete itself. Held-out levels are widened before restoration
and are not reintroduced.

The pieces are geometric evidence but not source evidence. `DepthEvidenceMap` uses them for water geometry while
excluding even split sub-edges from the charted-isobath distance index; `DistanceConfidence` does the same for the
router's distance field. Viewer/probe output separates `map/contours` from cyan `map/contours-restored`; VTK uses
`feature=3` for restored contours; GLB `_PROVENANCE` uses Original=0, Inserted=1, Restored=2.

## Tests

The restoration tests cover a partial charted gap, closure of an open classifier chain, non-meeting ranges, a level
inside a neighbour range, exact-boundary and doubly degenerate zero-width ranges, `L=0` beside drying ground, a piece
ending at the shore, frame exclusion, sounding veto, exact partial duplicate suppression, a DEPARE-free chart, single
entry into the CDT, an exact surface depth on the piece, and exclusion of split restored sub-edges from charted
evidence. Confidence tests compare a restored line with a charted one; VTK and GLB tests cover their output encodings.

## Measurements

Full numbers and map names: `scratch/restored292/measurements.md`. Baseline was a clean build of the ticket-rewrite
commit; its Lituya output was byte-identical to the recorded base run.

| chart | restored pieces, metres |
| --- | --- |
| US5AK1NB | 5.4: 314 / 7037.3 |
| US5VDZGF | 0: 4 / 24.0; 9.1: 1 / 9.8 |
| NO5D1211 | none |
| AU5HIN01 | 2: 1 / 35.4 |
| JP44MONC | 0: 8 / 558.6; 2: 136 / 7193.6; 5: 74 / 2031.7; 10: 179 / 6699.8 |

Lituya acceptance window x 3900–4800, y 2350–2850: the outside share of product 1–5 m isobaths relative to the
hole-aware DEPARE 0–5.4 union fell from 27.458% to 0.000%. The raw 5.4 m contour graph changed from 15 open / 3 closed
chains to 9 open / 4 closed. All five after runs report `dangling_interior_ends=0`, `isobath_on_land=0` and
`failed-solves=0`. Times in seconds before → after: Lituya 2.67 → 2.80, US5VDZGF 2.34 → 2.39, NO5D1211 3.09 → 3.02,
AU5HIN01 2.03 → 2.15, JP44MONC 9.30 → 9.07.

In the Lituya GLB there are 10206 original, 12263 inserted and 298 restored vertices. Restored confidence mean/max is
0.2226/0.5061; charted original confidence reaches 1.0. A viewer export contains both contour layers.

## Visual review

The required foul-ground window and the five largest-change windows were rendered and inspected in
`scratch/restored292/`. No misplaced restored line, duplicate charted line, drying-ground zero-line artifact or visible
surface break was found. NO5D1211 is unchanged apart from output build metadata. The largest JP44MONC displacement is
far from the restored pieces because insertion and relaxation are global; there the after line bends around the deeper
area containing the charted 23 m sounding just south of the crop, with nearby 21 m soundings, so the change follows
evidence rather than showing a defect. The AU5HIN01
change is small and smooth.

## Limits and side findings

- The corpus has no sounding veto, so the veto rule has only synthetic evidence.
- The quality audit still reads the source chart, so turns at restored lines are not excused as charted-source turns;
  total/unexcused breaks rise on Lituya, AU5HIN01 and JP44MONC while worst unexcused turn does not worsen. This audit
  mismatch is measurement interpretation, not proof of a shape defect.
- `closedct` on JP44MONC rises from 1/5 to 8/38. The largest-change map was inspected for this effect; no visible
  defect was found, but closed-contour derivative guidance remains a Stage-4 surface question outside #292.
- `.chart` serialization still has no restored marker. Product paths do not write an augmented chart; the
  diagnostic `depare_contours` tool is explicit reconstruction, and a provenance-preserving chart format is a
  follow-up if augmented charts become product input.
- `src/interpolate` is unchanged and #293's `coinciding_isobaths` module is not merged.
