# Chart standards (IHO S-series) + cartographic generalization/simplification — digest

Compiled 2026-07-10. Covers the IHO chart-standard family (S-57/S-58/S-4/S-44/S-67/S-68/S-101/S-129)
that defines leadline's INPUT semantics (DEPARE/DEPCNT/SOUNDG, quantization, safety conventions), plus
the line-simplification/generalization literature (Douglas-Peucker, Chaikin, feature-driven isobath
generalization). **REFERENCE ONLY — not ground truth.** Standards documents are cited by edition/
section where the project recorded one; verify the exact clause before quoting in an article.

## A. IHO chart-format standards (chart INPUT, never raster — CLAUDE.md §2)

- **IHO S-57, Ed. 3.1** (Main + Appendix A/B.1 Object Catalogue). iho.int/uploads/user/pubs/standards/
  s-57/31Main.pdf ; .../31ApAch1.pdf. Defines DEPARE (depth area, DRVAL1=shallowest/DRVAL2=deepest),
  DEPCNT (depth contour), SOUNDG (soundings), COALNE (coastline), and the COMF/SOMF coordinate/depth
  quantization multipliers that put chart coordinates on leadline's fixed integer grid — the single
  most load-bearing standard in the project (GLOSSARY "S-57/ENC", "COMF/SOMF"; DECISIONS 2026-06-19
  "Coordinates on an integer grid"). **[from project docs only]**
- **IHO S-57, Appendix B.1 Annex A** (Use of the Object Catalogue for ENC, UOC), Ed. 4.1.0,
  §5.4.1-5.4.3 / §5.5. Normative rule for reconstructing an isobath from two adjacent DEPARE ranges:
  an edge shared by exactly two DEPARE with ranges [a,b] and [b,c] is an isobath at level
  `b = min(DRVAL2) = max(DRVAL1)`; coastline (LNDARE) = DRVAL1 = -H. Directly implemented in
  `src/depare_contour.{h,cpp}` (task #3, DECISIONS 2026-06-26 "Isobath recovery from depth-area
  boundaries"). **[from project docs only]**
- **IHO S-58** (ENC Validation Checks), Ed. 6.1.0. Check 1771 (VALDCO of a contour between two
  DEPARE = min(DRVAL2)); Check 44 (each DRVAL must equal some VALDCO); Check 74 (a "floating" contour
  inside a single area lies between its DRVAL1/DRVAL2). Used as the cross-check specification for the
  DEPARE-to-DEPCNT reconstruction above; a local copy is kept at `data/refs/iho_s58_ed6.1.0.pdf`
  (gitignored `data/`). **[from project docs only]**
- **IHO S-4** (Regulations for International (INT) Charts and Chart Specifications of the IHO).
  §B-411 — isobath generalization rule: a contour may be moved only toward SHALLOWER during
  generalization ("shoal-biased"), never toward deeper — the background cited for why a real
  navigational obstacle and a pure generalization artefact can look identical (task 032, the
  documented, still-open frontier heuristic). §B-414 — cross-referenced for dredged-area/maintained-
  depth semantics in `docs/refs/SYNTHETIC_FIXTURE_DESIGN_DIGEST.md`. **[from project docs only]**
- **IHO S-44** (IHO Standards for Hydrographic Surveys), 5th ed. (2008) / 6th ed. (2022). Line-spacing
  rule: survey line spacing 3-4x depth, "spacing limits the size of features likely to remain
  undetected" — leadline's cited basis for the depth-to-expected-feature-step relationship used in
  `featureSupported` (task 103). Also cited for safe-side/shoal-bias sounding-standard language
  throughout (GLOSSARY "Safe-side / shoal bias"). **[from project docs only]**
- **IHO S-67** (Mariners' Guide to Accuracy) / **S-68** (CATZOC allocation). Category of Zone of
  Confidence semantics — cited as background for confidence/uncertainty language around chart data
  quality (task 032). **[from project docs only]**
- **IHO S-101**, Ed. 2.0. Modern ENC product-spec successor to S-57; cited alongside S-57 for
  DRVAL/d1-d2 depth-range encoding wherever the project notes "same semantics, newer standard".
  **[from project docs only]**
- **IHO S-129** (Under Keel Clearance Management, UKCM). Explicitly noted as a DATA-PRODUCT spec, NOT
  a design norm — the project's own citation-verification pass records that S-129 should NOT be cited
  for UKC MARGIN VALUES (use PIANC 121-2014 instead, see ROUTING_UKC_CONFIDENCE_DIGEST.md). **[from
  project docs only]**
- **IHO S-32** (Hydrographic Dictionary). Cited in `GLOSSARY.md` alongside S-4 for the basic
  isobath/sounding definitions. **[from project docs only]**

## B. Line simplification / vertex-density generalization

- **Douglas, D.H. & Peucker, T.K. (1973).** "Algorithms for the Reduction of the Number of Points
  Required to Represent a Digitized Line or Its Caricature." *Canadian Cartographer* 10(2):112-122.
  The classic recursive line-simplification algorithm — leadline's method for thinning the synthetic
  test chart's marching-squares contours before any Chaikin smoothing is applied (DECISIONS
  2026-06-27), and cited generally for "generalization reduces vertex density, denser at bends" in
  `GLOSSARY.md` ("Contour generalization"). **[from project docs only]**
- **Peucker, T.K. & Douglas, D.H. (1975).** "Detection of Surface-Specific Points by Local Parallel
  Processing of Discrete Terrain Elevation Data." *CG&IP* 4(4):375-387. DOI:10.1016/0146-664X(75)
  90005-2. Distinct from the 1973 line-simplification paper (same two authors, different topic) —
  see TERRAIN_MORPHOMETRY_FLOW_DIGEST.md §B for the ridge/valley/critical-point use; listed here only
  to flag the two are commonly confused. **[from project docs only]**
- **Li, Z. & Openshaw, S. (1992).** Along-contour vertex-step / natural-principle generalization,
  cited in the dossier's §"Source (all public...)" summary alongside Douglas-Peucker for the
  along-contour axis of feature support. **[from project docs only — exact title/venue not recorded
  in project docs]**
- **Skopeliti, A., Tsoulos, L. & Pe'eri, S. (2021).** "Depth Contours and Coastline Generalization for
  Harbour and Approach Nautical Charts." *ISPRS International Journal of Geo-Information* 10(4):197.
  DOI:10.3390/ijgi10040197. The most on-point peer-reviewed source for isobath generalization at
  harbour scale (walls/quays beside generalized isobaths) — cited both for `GLOSSARY.md`'s
  "Contour generalization" entry (0.3 mm chart-scale vertex-density rule) and as background for task
  032's real-obstacle-vs-generalization-artefact frontier heuristic. **[from project docs only]**
- **Guilbert, E. (2016).** "Feature-Driven Generalization of Isobaths on Nautical Charts." *Transactions
  in GIS* 20(1):126-143. DOI:10.1111/tgis.12147. Safety-constraint-aware isobath generalization,
  peer-reviewed — cited as background for task 032. **[from project docs only]**
- **Guilbert, E. & Lin, H. (2007).** *Marine Geodesy* 30(1-2):169-195. Companion citation; volume/
  pages verified by the project's own citation-decision sheet, but a DOI was NOT found — cite without
  a DOI, or omit. **[from project docs only — DOI explicitly not found per `backlog/citation_
  decisions.md`]**

## C. Corner smoothing (used ONLY on the fabricated synthetic test chart, never on real ENC)

- **Chaikin, G. (1974).** "An Algorithm for High Speed Curve Generation." *Computer Graphics and
  Image Processing* 3(4):346-349. Corner-cutting: replace each corner with two new points at 1/4 and
  3/4 along its adjacent edges; the limit curve is a uniform quadratic B-spline. Leadline applies this
  POINTWISE, only at sharp corners of the FABRICATED synthetic test chart's marching-squares contours
  (never to real ENC contours, which are already cartographer-generalized) — see DECISIONS
  2026-06-27 and the clean-room "fabrication vs pipeline" phase boundary recorded in CLAUDE.md §2.
  **[verified from document — venue/pages confirmed live 2026-07-10]**
- **Riesenfeld, R.F. (1975).** Establishes that the limit of repeated Chaikin corner-cutting is a
  uniform quadratic B-spline — cited alongside Chaikin 1974 wherever the "limit curve" fact is
  invoked. **[from project docs only — exact title/venue not recorded in project docs]**
- **Latecki, L.J. & Lakaemper, R. (1999).** Discrete Curve Evolution (DCE) relevance measure
  `K = turn*l1*l2/(l1+l2)` — used (task 103, "crenulation" detector) to suppress digitization-noise
  bend-spikes between long straight contour segments before classifying a contour bend as
  channel/ridge. **[from project docs only — exact title/venue not recorded in project docs, verify
  before external citation]**
- **Simplification of contour lines, based on axial splines...** *International Journal of
  Geographical Information Science* (2023). DOI:10.1080/13658816.2023.2193969. Recorded as the
  citable method for the explicitly DEFERRED post-v1 "hydrographer's look" contour smoothing (task
  044, parked; BRIEF §8.3) — not implemented, kept for when v1 scope is exceeded. **[from project
  docs only]**

## D. Rule-of-V's / contour-bend typing (submarine channel/ridge inversion)

- Land "rule of V's" — standard introductory-geology teaching material (e.g. LibreTexts Intro to
  Geology 7.3; "GIS Geography — Contour Lines"): a contour crossing a valley points upstream (V
  points upslope), a contour crossing a ridge points downslope. **[from project docs only — textbook/
  web teaching material, treat as background convention rather than a primary citable paper]**
- **Munk, W.H. & Traylor, M.A. (1947).** Submarine-canyon isobath inversion of the rule of V's
  (isobaths V toward the canyon head) — the submarine-domain precedent leadline inverted (clean-room:
  depth-inversion of a public land rule, not a proprietary method) for its concave-deep=channel /
  concave-shallow=ridge crenulation rule (task 103). Working rule was corrected mid-task: the naive
  "deep always on the concave side" is WRONG for ridges. **[from project docs only — exact
  title/venue for the 1947 work not recorded in project docs, verify before external citation]**
- **Robinson, A.H. et al.** *Elements of Cartography* — recommended (task 059) as the textbook-level
  citation to use for "rule of V's" once it graduates from a general convention to a GLOSSARY entry.
  **[from project docs only — specific edition not recorded]**

## E. Sounding selection / density (cartographic sounding generalization) — added 2026-07-12 (#123)

The rules that govern HOW MANY soundings and WHERE on a chart — the basis for making the synthetic
v2 fixture's soundings look real (scattered shoal-biased, not only in the channel).

- **Three basic rules of cartographic sounding generalization** (widely stated, e.g. Skopeliti/
  Tsoulos/Pe'eri 2020): (1) select the SHOALEST soundings (safety); (2) produce a REGULAR spatial
  pattern (not clustered); (3) keep the pattern SHOAL-BIASED. Contours may be displaced only toward
  GREATER depth; soundings selected toward SHALLOWER — the two are consistent (safe-side).
  **[search-snippet only — verify before external citation]**
- **NOAA Nautical Chart Manual — sounding spacing at CHART SCALE** (the concrete density numbers):
  critical soundings no closer than **6 mm**; FILL soundings **15–30 mm** apart; SUPPORTIVE soundings
  ≥ **10 mm** apart and 40–100 % of the fill spacing. All distances are AT the compilation scale, so
  metres = mm × scaleDenominator × 1e-3. This is the citable basis for a fill-sounding spacing on the
  fixture. **[search-snippet only — verify the exact clause in the current NOAA NCM before external
  citation]**
- **Skopeliti, A., Tsoulos, L. & Pe'eri, S. (2020).** "Generalization of Soundings across Scales:
  From DTM to Harbour and Approach Nautical Charts." *ISPRS IJGI* 9(11):693. DOI:10.3390/ijgi9110693.
  Introduces the **rhomboidal ("fishnet") reference structure** for laying out a shoal-biased regular
  sounding pattern: cell size set by the depth range and the compilation scale, pick the shoalest
  sounding per cell. The method the fixture's scattered fill-soundings imitate. **[search-snippet
  only — venue/DOI from search, verify before external citation]**
- **Cartographic sounding selection from composite bathymetric data** (*Geo-spatial Information
  Science*, 2023, DOI:10.1080/10095020.2023.2266222; UNH-CCOM scholars.unh.edu/ccom/1449) and the
  **shoal-biased pattern validation** (ICA Abs. 1:163, 2019) — corroborate shoal-bias + feature-driven
  selection over pure radius/grid thinning (grid thinning alone "does not guarantee safety").
  **[search-snippet only]**
- **"Sounding Selection for Nautical Charts: An Expert System Approach"** (ResearchGate 283939752) —
  expert-system encoding of the shoal-biased selection rules; background. **[search-snippet only]**

**Fixture application (#123, v2):** nominal harbour scale ≈ 1:20 000 → contour vertex density
0.3 mm × 20 000 = 6 m (§B, IHO/Skopeliti 2021); scattered fill soundings on a rhomboidal fishnet at
~6 mm × 20 000 ≈ 120 m spacing, shoal-biased (shoalest truth per cell), plus one DEEPEST sounding per
pit (shoal-bias would otherwise skip a hole). Channel fairway soundings jittered off-axis + irregular
(real charts do not place them on a perfect centreline at a perfect step). Spacing chosen so the 1 km
fixture carries a realistic scatter; real-chart spacing scales with the compilation scale as above.

## Where this feeds the project

`tools/enc_to_chart.py` / `src/depare_contour.{h,cpp}` (S-57/S-58 DEPARE-to-DEPCNT reconstruction);
`GLOSSARY.md` "Contour generalization" and "Chaikin corner-cutting" entries; the synthetic-chart
fabrication step (DECISIONS 2026-06-27); task 032/103 real-obstacle-vs-artefact and rule-of-V's
crenulation work. `docs/DATA_SOURCES.md` separately covers dataset LICENSING (EMODnet/GEBCO/NOAA/AIS)
— not duplicated here; see its own file and the "not digested" row in `docs/refs/README.md`.
