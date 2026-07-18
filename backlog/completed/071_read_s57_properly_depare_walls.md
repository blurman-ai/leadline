# 071 — Proper S-57 reading: DEPARE ranges, isobath value, walls on discontinuities, range validation

- Type: ingest + validation (real chart)
- Stage: 1 (ingest) + 4 (validation against source chart)
- Open: author directive "learn to read charts properly" (2026-06-22, JOURNEY 34)
- Depends on: 070 (S-57 reading via GDAL), wall_zdouble (walls/z-double already exist)
- Related: 068/069 (real chart), deep-research on breaklines (z-double on wall)

## Why

Currently `enc_to_chart.py` reads only DEPCNT+SOUNDG. That's not enough: must read chart AS chart — coast,
depth zones, and use them to (a) correctly set isobath value, (b) catch depth discontinuities → vertical
walls, (c) VALIDATE that reconstructed surface falls within zone range.

## S-57 objects to read and interpretation

| object | what | how to interpret |
|---|---|---|
| **DEPARE** | depth zone (area) | depth inside ∈ [`DRVAL1`(shallow), `DRVAL2`(deep)]. SKELETON of reconstruction. |
| **DEPCNT** | isobath (line) | `VALDCO` = value. Sits on boundary of two DEPARE; **value = common range boundary** (DRVAL2 of shallow zone = DRVAL1 of deep). |
| **DRGARE** | dredged zone | also `DRVAL1/DRVAL2`; guaranteed depth (often flat channel bottom). |
| **SOUNDG** | soundings | depth in Z; measured amplitude. |
| **COALNE** | coastline | water/land boundary (≈0 / drying). |
| **LNDARE/UNSARE** | land / unsurveyed | DO NOT interpolate depth (mask). |

**Rule (literature):** "all DRVAL1/DRVAL2 at DEPARE, except shallowest and deepest, are also
VALDCO values". So DEPARE ranges and isobaths — coherent grid of levels; from neighboring
DEPARE can RECOVER isobath value even if VALDCO absent/suspect.

## What to do

1. **Read DEPARE (DRVAL1/DRVAL2), DRGARE, COALNE, LNDARE** in `enc_to_chart.py` → into `sparse.chart`
   (DEPARE already a structure; add ranges; coast/land — mask/constrained).
2. **Isobath value from neighboring DEPARE:** for DEPCNT on zone boundary take common level (cross-check
   VALDCO; fix if mismatch).
3. **RANGE DISCONTINUITY → vertical wall.** If two adjacent DEPARE have non-adjacent ranges (DRVAL2
   of shallow ≠ DRVAL1 of deep — level skipped, e.g. 5.4→18.2), boundary between them = DEPTH JUMP =
   hard breakline. Mark as WALL (constrained break-edge, z-double — mechanism already exists, wall_zdouble).
   Concept source: breakline/z-double (deep-research, Maune DEM Users Manual).
4. **VALIDATION against source chart (key):** for each DEPARE polygon sample reconstructed
   surface INSIDE and check depth ∈ [DRVAL1, DRVAL2]. Violation count, target 0 (or explain).
   Stricter than current bracket (between contours) — direct check against chart skeleton.

## Acceptance

- Real chart: 0 (or explained) violations of "depth outside DEPARE range".
- Range discontinuities → walls visible on gate; surface holds jump (z-double), doesn't smear.
- Test invariant + gate.

## Sources (verified search)

- **IHO S-57 Appendix B.1 (UOC, Ed 4.x)** — object catalog; DEPARE/DRVAL1/DRVAL2, DEPCNT/VALDCO, sounding
  datum. (iho.int)
- **Teledyne CARIS / SevenCs** — DEPARE: "depth range defined by DRVAL1 and DRVAL2"; DRVAL=VALDCO rule
  (bathymetric ENC compilation).
- **Maune, D. (ed.) DEM Users Manual** + breakline/z-double (deep-research) — depth jump = hard
  breakline, vertex carries two z values.

## Findings → JOURNEY mandatory.

## SUPERSEDED (2026-07-18, /status-review)

All of it landed in `tools/enc_to_chart.py`: DEPARE ranges (DRVAL1/DRVAL2, incl. DRGARE), isobath
value (VALDCO), walls from COALNE, DEPARE-in-range checked by `chart_audit`. The remaining "range
validation" is now covered by `#133`'s collapsed-probe (injectivity) + `crossing_audit` (0/602).
See completed `129`, `133`.
