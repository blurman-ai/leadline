# 032 — DEPARE-gap: discriminator "real obstacle vs coded break" at depth-range boundaries

> **Parked 2026-12-18: ingest/semantics question, not on the current surface path; revisit when a chart shows the case.**

- Stage: 4
- Module: GEOMORPH
- Complexity: hard
- Depends on: 028, 029
- Blocks: 033

## Goal
Decide per-context when two DEPARE-ranges meet edge-to-edge (e.g., 10–20 m borders 1–5 m with no intermediate 5–10 m): either **real obstacle** (quay/dam/breakwater nearby, narrow gap) — then boundary treated as wall-break-edge and flow through it is barrier; or **coded break** from chart generalization — then slope across gap should interpolate, not invent cliff. Discriminator must be **transparent heuristic** (gap width, proximity of shore/quay lines, neighboring soundings) with explicitly documented assumptions. This is known hard frontier ("human-years frontier") — task does NOT close it, but gives honest, testable, flagged heuristic.

## What to do
- New module `src/geomorph/depare_gap.{h,cpp}` (one responsibility). Input — DCEL TIN after Stage 3 + ingest-metadata DEPARE (DRVAL1/DRVAL2 per-face), shore/quay constrained-edges (COALNE/SLCONS), neighboring SOUNDG. Logic only via TIN: per-face, 1-ring/twin half-edge traversal; no raster.
- Define **adjacency-boundary**: constrained-edge between two faces whose DEPARE-ranges don't overlap and aren't neighbors in contour "ladder" (i.e., ≥1 expected range step skipped). Range comparisons — integer (z quantized by COMF/SOMF).
- Implement **transparent discriminator** as explicit project heuristic with named threshold-parameters (`gapWidthMax`, `nearStructureDist`, `soundingSupport`), all in one `struct DepareGapParams` (no magic numbers):
  - gap width in plan along boundary (via edge geometry, `orient2d`-area of adjacent faces);
  - proximity of constrained shore/quay line (SLCONS/COALNE) to boundary;
  - presence/absence of supporting soundings in gap.
  - Output — `enum class GapVerdict { Wall, InterpolatedSlope, Ambiguous }`. **`Ambiguous` mandatory** — this is honest frontier representation; such boundaries marked for confidence-field (low reliability) and visualization.
- Verdict application (minimal, don't duplicate neighboring modules):
  - `Wall` → boundary stays/marked as constrained break-edge, flow-barrier (aligns with docs section 6/9: "walls — constrained edges, flow through them is barrier"); no new vertices inserted across.
  - `InterpolatedSlope` → allow slope-vertex insertion **strictly inside faces** of gap in Stage 3/4 (actual insertion by interpolate-module; here just verdict+marker), with mandatory DEPARE-bracket preservation.
  - `Ambiguous` → don't touch geometry, set low-confidence flag.
- Export markers/verdicts for plotter (tools/, Python only draws: wall-boundaries, slope-boundaries, ambiguous — different styles). Python doesn't compute geometry.
- Fix in module header and `DECISIONS.md`: this is project heuristic, frontier, discriminator **without public source** (no method citable; background cited 2026-06-27, see below), assumptions listed.
- If heuristic exceeds one responsibility/commit limit — cut into sub-tasks: (a) adjacency-boundary detector, (b) discriminator+params, (c) verdict application/export.

## Acceptance (DoD)
- **Contribution to Stage 4 gate (visible):** on main region (narrow fairway, section 11.3) DEPARE-range boundaries rendered in three classes — `Wall` (sharp cliff along edge), `InterpolatedSlope` (smooth slope across gap), `Ambiguous` (hatching/transparency as low-reliability zone). On synthetic fixture-bottom (channel + bank + slope + **quay wall**, section 11.3) clear that boundary at quay → `Wall`, gentle generalized boundary → `InterpolatedSlope`.
- **Invariant-tests:**
  - *Determinism:* one input + one params → byte-identical set of verdicts.
  - *Bracket:* for all boundaries classified `InterpolatedSlope`, inserted slope-vertices stay in DEPARE-bracket of both adjacent faces (violation count = 0).
  - *Wall = barrier:* for `Wall`-boundaries no vertex inserted across; flow-traversal doesn't cross boundary.
  - *Precise adjacency classification:* on fixture with known touching ranges (step skipped) detector finds exactly expected boundaries (integer range comparison, no epsilon).
  - *Frontier honest:* fixture with known ambiguous boundary (narrow gap no soundings, no nearby structure) → verdict `Ambiguous`, not silent `Wall`/`Slope`.
- (project rule: stage doesn't exist without gate-picture AND invariant-test.)

## Public sources
- **IHO — S-57** Ed. 3.1 (Main + Appendix A Object Catalogue): semantics of `DEPARE` (`DRVAL1`/`DRVAL2`), `SLCONS` (shoreline construction / quay-breakwater), `COALNE`, `SOUNDG`. iho.int/uploads/user/pubs/standards/s-57/31Main.pdf; …/31ApAch1.pdf. (verified — docs section 11.4.) — justifies **only** which attributes/objects read for heuristic.
- Supporting context on "walls = constrained break-edge, flow through them is barrier" — `docs/GEOMORPHOLOGY_METHODS.md` section 6 (p. ~626–627) and section 9 (thalwegs/break-edges).
- **RESOLVED 2026-06-27 (was needs-citation stop-point):** the *discriminator* itself "real obstacle vs coded generalization break" has **no public source** (confirmed by search) → stays an **explicit, documented project frontier heuristic** with open thresholds, NOT claimed as solved. Background now cited for *why* the artefact exists (see DECISIONS 2026-06-27): IHO S-4 §B-411 (shoal-biased isobath generalization), S-57 Ed 3.1 / S-101 (DEPARE/DRVAL encoding), Guilbert 2016 (DOI 10.1111/tgis.12147), Skopeliti et al. 2021 (DOI 10.3390/ijgi10040197), CATZOC S-67/S-68.

## Clean-room notes
- **Method public?** Reading S-57 attributes — yes (verified). Discriminator itself — **no public source → stays a documented frontier heuristic** (background cited 2026-06-27, see DECISIONS); assumptions and thresholds documented, classified as "human-years frontier", forbidden to claim as solved; don't take method without public source.
- **New vertices only inside faces / on constrained edges?** Yes: `InterpolatedSlope` allows insertion **strictly inside faces** of gap (actual insertion — in interpolate-module, under bracket-invariant); `Wall` inserts nothing across; edge intersection points not constructed.
- **TIN-only held?** Yes — adjacency, gap width, structure proximity, sounding support all computed via DCEL (per-face, half-edge, `orient2d`), without raster as primary structure. Range comparisons — integer, no epsilon.
- **Determinism/layer separation:** verdicts reproducible byte-by-byte; all geometry in C++, Python in tools/ only draws three classes of boundaries.
