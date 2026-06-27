# 041 — Correction of "flat triangles" (flat edge flip): edge-swap per Ware 1998

- Stage: 3 (bridge to 4) — fixes naive false terraces
- Module: CDT / DCEL / CONTOUR
- Complexity: medium
- Depends on: 015 (CDT/inCircle), 017 (DCEL wall-break), 021 (contouring), degenerate face branch (§10.4 spec)
- Blocks: cleaner naive gate for Stage 3; removes false plateaus before Stage 4

## Context (read first)

A flat triangle = three vertices with **equal z** (one contour / same level). No cross-section can pass through it (degeneracy—same class as wall-face with zero planimetric area); it draws false terraces/plateaus on the surface and flow sinks. This is a **publicly named problem with a ready method** (Ware 1998). The machinery exists: exact `inCircle` (Delaunay-swap) + degenerate face branch.

Any outcome is a result. If our fixtures have few flat faces and the effect is unnoticed, that's an honest finding; we fix it and don't inflate it.

## What to do

- **Detection:** face is `flat` if integer z values of three vertices are equal (exact grid comparison—**no** epsilon).
- **Correction:** edge-swap of the common diagonal between face pairs (Ware 1998), if the result introduces a vertex at a different level **and** swap is legal: NOT on constrained edge, NOT through wall edge (DCEL adjacency barrier), originals immutable, bracket holds.
- Where swap doesn't help (closed flat "pocket")—in this task do **not insert** a vertex (that is §9 / task 040); only mark and count (honest remainder).
- **Determinism:** fixed traversal order of faces/edges (DCEL indices), fixed tie-break.
- Export "before/after" for gate plotter (Python in `tools/` plots only).

## Acceptance (DoD)

- **Gate contribution:** before/after on a fixture with a flat section—shows false terraces/plateaus gone, isobaths cleaner; original contours/soundings in place.
- **Invariant tests** (`tests/flat_triangle_test.cpp`, `LL_TEST`):
  - *Detection:* on a fixture with known flat faces, finds exactly them (2–3 manual cases input→output, not just summary).
  - *Legality:* no swap on constrained edge or through wall; originals immutable (zero deviation).
  - *Bracket:* after correction each synthetic isobath between levels stays in corridor (violation count == 0).
  - *Determinism:* two runs → byte-identical TIN.
- (project rule: a stage doesn't exist without a gate image AND invariant tests)

## Public sources

- docs/GEOMORPHOLOGY_METHODS.md §14.1.
- **Ware, J.M. (1998).** A procedure for automatically correcting invalid flat triangles
  occurring in triangulated contour data. *Computers & Geosciences* 24(2):141–150.
  DOI:10.1016/S0098-3004(97)00088-5. (verified)
- **Shewchuk, J.R. (1997).** Exact `inCircle`/`orient2d` for legal swap. DOI:10.1007/PL00009321. (verified)
- **Edelsbrunner–Mücke (1990).** Degeneracy discipline (§10.4). (verified)

## Clean-room notes

- Method is public (Ware 1998, DOI). Criterion `flat` and traversal order are our own, deterministic. Z comparison—integers, no epsilon.
- TIN-only: swap via DCEL/half-edge, exact `inCircle`; no raster.
- Related work "contour artefacts via constrained edges" (C&G 2009)—**author/DOI verify** before relying (stop-flag spec §13.15).
- Per-commit limits; each commit green.

## What sources say about invalid flat (overview, verified-search 2026-06-21)

Two families + our third (author's idea). Flat face = 3 vertices at one level (PST, "pan slope triangle" / "invalid flat"); common at high contour curvature ("false terraces").

1. **Edge-flip/swap (Ware 1998, DOI:10.1016/S0098-3004(97)00088-5)** = connect flat face to **another isobath**: flip internal diagonal with neighbor → 2 non-flat triangles, NO new points; neighbor supplies vertex at different level. **Constraint:** convex pair only (no angle >180°); doesn't help in closed flat pocket.
2. **Point insertion (Steiner/skeleton)** where flip doesn't help: **Dakowicz & Gold (2003)**, "Extracting meaningful slopes from terrain contours", *IJCGA* 13(4):339–357—skeleton/medial axis points (ridges/valleys), heights from constant-slope assumption (INVENTED). Also Zhu (2014) dichotomizing (C&G); Christensen "fitting a triangulation to contour lines" (Auto-Carto 8). (verified-search)
3. **Link to SOUNDING (author's idea)—better than literary skeleton:** break flat face not with invented skeleton point but with REAL sounding nearby/inside (measurement, not invention—leadline principle). No named method in literature; our preferred path.

**Correction order for leadline:** (a) sounding nearby → link it (real depth); (b) otherwise and pair convex → flip to neighboring isobath (Ware, no invention); (c) closed pocket without sounding → skeleton point (Gold–Dakowicz) with LOW confidence, or mark flat (honest remainder).

> Correction (2026-06-21): author's idea—NOT "flat triangle = sign of bank" but "fix flat face by linking isobath-vertices to sounding or another isobath." Bank/pit detection (042) and flat face correction (041) are separate steps.

## Variant "thalweg to nearest sounding" (author's idea, 2026-06-22)

Strengthening variant 3 (sounding link): break flat face not with one edge but **with thalweg line (channel—for pit) or ridge line (for bank)** through the face, anchored at the nearest REAL sounding (real depth at the end, not invented slope).

- **= skeleton/medial axis Gold–Dakowicz (2003)**, but with real sounding instead of invented slope.
- **= drainage enforcement, ANUDEM (Hutchinson, M.F. 1989, *J. Hydrology* 106:211–232)**—burning thalweg through flat area removes false plateaus/pits. Already in spec §6 (thalwegs / ANUDEM).
- **Line direction** (ridge up / thalweg down) is set by SIGN from detection 042 (TPI: bank→ridge, pit→thalweg). Thus 041 (correction) + 042 (detection) + §6 (thalwegs) connect.
- TIN-native: thalweg is vertex/edge insertion via DCEL (§6 machinery), not raster; heights from sounding (measurement), bracket holds, originals immutable.

> Reuse §6 spec (thalweg/valley lines, LANDMARK-inspired extraction, ANUDEM-carving)—don't duplicate.

## Plan (2026-06-23, agent 041)
New module src/geomorph/flat_correct.{h,cpp} (stub ready, in CMake). First ASSESS: where flat faces (equal z of all 3 vertices) arise and how many on fixtures (analytic/real chart). Implement correction via edge-swap per Ware 1998 (spec §10.4): for a flat face sharing an edge with a non-flat neighbor, perform Delaunay-valid flip (via EXACT inCircle), if it removes the flat face and doesn't violate constrained edges (contours/walls NOT flipped). Work ABOVE CdtInput/Triangulation (new result), NOT editing cdt.cpp/dcel.cpp core. Any outcome is a result: if few flats and effect unnoticed—honestly fix it. Test (tests/flat_correct_test.cpp, stub): on fixture with flat face—after correction fewer flats; constrained edges not flipped; originals (vertices) don't move; determinism. Gate tools/flat_gate.cpp (stub, in CMake): surface before/after (false terraces vanish). Skeptic 2–3 faces by hand. ALLOWED: src/geomorph/flat_correct.{h,cpp}, tests/flat_correct_test.cpp, tools/flat_gate.cpp, tools/plot_flat.py, gates/. FORBIDDEN: CMake/JOURNEY/DECISIONS/core(cdt/dcel/predicates), commit. Source Ware 1998—formula, not code.


## ✅ Completed (2026-06-23)
flat_correct edge-swap Ware 1998 (data-dependent, not Delaunay). Flat ENC 22–55%, removed −9..21%. Remainder—pockets for Steiner (040). 8 tests, gate 041_flat_correct.
