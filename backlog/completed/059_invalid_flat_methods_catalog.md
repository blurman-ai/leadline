# 059 — invalid flat triangles: CATALOG of solutions (known + author's)

> **Closed 2026-12-18 as merged into #228 (placement laws between source data): flat triangles and fans at a contour are a placement question; this catalog is its reference.**

- Stage: 3→4 (bridge; triangulation cleanup/reconstruction)
- Module: CDT / DCEL / GEOMORPH / CONTOUR
- Complexity: — (this is task-REFERENCE, not implementation)
- Related: 041 (edge-swap — one method), 042 (bank/pit detection, sets sign), §6 file (thalwegs/ANUDEM)
- Blocks: — 

## Why (read first)

Gather in ONE place ALL solutions to "invalid flat triangle" problem (PST, pan slope triangle:
3 vertices at one contour level → false plateau, isobath doesn't cross face; common with high-curvature contour).
Known (with sources) and author's ideas. **Don't implement yet** — this is catalog for selection
when we get there. Specific method implementation — separate task (041 = edge-swap already filed).

Leadline principle for selection: **measure, don't invent** (real sounding > invented slope); TIN-only
(no grid); originals immutable; bracket holds; determinism.

---

## A. Known methods (literature)

### A1. Edge-flip / swap (Ware 1998) — "connect to other isobath"
Flip interior diagonal of flat face with neighbor → 2 non-flat triangles, WITHOUT new points; neighbor
gives vertex at different contour level.
- **Plus:** cheap, no invention, exact predicates.
- **Minus:** only CONVEX pair (no angle > 180°); doesn't help in closed flat pocket.
- Source: **Ware, J.M. (1998).** *Computers & Geosciences* 24(2):141–150, DOI:10.1016/S0098-3004(97)00088-5. (verified)
- Status: filed as implementation in [041](041_flat_triangle_correction.md).

### A2. Steiner / skeleton-points (medial axis) — invent ridge/valley points
Insert skeleton/medial axis points between contours; heights — by MONOTONE slope assumption (invented).
- **Plus:** breaks any flat pocket (where flip can't); skeleton globally stable to local
  contour-convexity chatter (see A7) — **answers "sign-change oscillates, but one bank exists"**.
- **Key mechanism (Aumann-Ebner-Tang):** take medial axis **between two PARTS OF SAME
  contour** (contour partially wrapping area and bending back) — this is ridge/thalweg line;
  heights along it grown by estimated aspect. Their minus: in flat/horizontal triangles
  aspect ill-defined (chicken-egg) — skeleton breaks this.
- **Minus:** heights INVENTED (slope assumption) → lower confidence; point insertion (§9/040).
- Sources (verified-search, full texts not read):
  - **Aumann, G., Ebner, H. & Tang, L. (1991).** "Automatic derivation of skeleton lines from digitized
    contours", *ISPRS J. Photogrammetry & RS* — medial axis between parts of one contour.
  - **Thibault, D. & Gold, C.M. (2000).** "Terrain Reconstruction from Contours by Skeleton Construction",
    *GeoInformatica* 4(4):349–373, DOI:10.1023/A:1026509828354 — Voronoi skeleton removes flat triangles;
    height changes MONOTONE along gradient/geodesic paths.
  - **Dakowicz, M. & Gold, C.M. (2003).** "Extracting meaningful slopes from terrain contours", *IJCGA*
    13(4):339–357. Also Gold "plausible ridge/valley/slope estimation" (ISPRS).

### A3. Dichotomizing-interpolation (Zhu 2014)
Efficient TIN-surface refinement algorithm from contours. Source: Zhu et al. (2014),
*Computers & Geosciences* (verified-search, exact data verify).

### A4. Constrained edges against contour artifacts (C&G 2009)
Remove false flats via constrained-edges. **STOP-FLAG:** author/DOI verify before relying (file §13.15).

### A5. Christensen — fitting a triangulation to contour lines (Auto-Carto 8). Early contour-TIN. (reference)

### A6. Drainage enforcement / ANUDEM (Hutchinson 1989) — burn thalweg through flat
Remove false plateaus/pits by BURNING thalweg (channel) through flat area (hydrologically correct DEM).
- Source: **Hutchinson, M.F. (1989).** *J. Hydrology* 106:211–232. (already in file §6.) (verified)
- TIN-analog: thalweg/valley-line extraction (§6, LANDMARK-inspired).

### A7. Contour convexity / "rule of V's" — PARTIAL wrapping sets sign (bank vs pit)
Closed loop NOT needed: enough that one contour BENDS around area. Established topography reading rule:
**contour convexity toward GREATER depth ⇒ ridge/bank (peak inside bend);
convexity toward LESSER depth ⇒ valley/pit** (rule of V's: "V" points upslope at valley,
downslope at ridge/spur). Sounding on concave/inner side of bend confirms flat-topped hill.
- **Directly answers author's direction:** "isobath wraps around sounding EVEN PARTIALLY → flat-topped hill".
This, not full closure (my wrong assumption, JOURNEY §23), — correct detector.
- Medial axis/skeleton (A2) = locus of ridge/thalweg inside bend; sign (up/down) —
  from convexity. Subregion classification between contours into peak/pit/ridge/valley/hillside —
  **Dakowicz & Gold (2003)** (see A2).
- Sources (verified-search, full texts not read):
  - **Kweon, I.S. & Kanade, T. (1994).** "Extracting Topographic Terrain Features from Elevation Maps",
    *CVGIP: Image Understanding* 59(2):171–182 (CMU) — peaks/pits/ridges/ravines via topographic change tree.
  - Rule of V's / contour convexity → ridge/valley — general cartographic rule (textbook-level;
    when entering GLOSSARY give specific textbook, e.g. Robinson et al., *Elements of Cartography*).
  - Contour-context of relief-point detection: *Geocarto International* (2024), DOI:10.1080/10106049.2024.2351904.
- **Connection to 042:** replaces "point-in-closed-loop" with "sounding on convex side of contour bend".
  Sign implementation already exists via TPI (042); here — geometric detector of partial wrapping.

---

## B. Author's ideas

### B1. Connect flat face with REAL SOUNDING (not invented-skeleton)
Break flat face with real sounding nearby/inside (measured height), not invented skeleton-point.
- **Difference from A2:** real point instead of invented slope → higher confidence, leadline principle. In literature
  as named-method NOT found — author's angle.

### B2. Connect to other isobath = A1 (edge-flip). Author rediscovered Ware-family.

### B4. VISIBILITY of sounding from isobath point (line-of-sight without contour crossing) — IMPLEMENTED
**Status:** implemented in `detectBankLifts` (bank_pit.cpp): visibility from FLAT-FACE VERTICES (vertex on
contour → incident edges give orient2d=0, don't block), goal = NEAREST visible sounding on right
side (bank shallower than level / pit deeper). Test `bank_lift_blocked_by_contour_visibility`. Caveats from seabed run:
(1) "shallowest visible" (global shoal-bias) gave NONSENSE (bank 20m→5m) — replaced with NEAREST; (2) `bankDomeAt` lifts
each face alone → visually scattered domes, CONNECTED bank form — separate (042 C/D, region-lift); (3) detectFlatFeatures
includes non-contour flats from 3 soundings (level not contour-interval multiple) — over-detection, fix separately.

Connect flat face/isobath to slope toward sounding, IF line to nearest sounding does NOT cross
**ANY contour — neither foreign level nor its own** ("sounding visible" = segment entirely inside
one monotone subregion between adjacent contours).
- **Why "own too":** cross own contour = line exited local pocket/wrapped area
  (climbed over ridge or left strip) → slope along it no longer MONOTONE, binding wrong.
  Condition "crosses no contour" ⇔ segment stays in its inter-contour strip.
- **Why more stable than A7:** contour convexity sign oscillates locally (bend back-forth), while visibility to
  real sounding — global, measurable "slope goes to it".
- **= Thibault-Gold monotonicity assumption (A2)** (segment in one monotone subregion), BUT anchor —
  REAL sounding (leadline principle: measure, don't invent), and test "crosses no contour" — by exact
  predicates (orient2d: segment × each constrained-edge of contour, including own-level edges).
- **Connection:** strengthens B1/B3 (gives CRITERION which sounding to bind) and A2 (replaces invented-aspect
  with direction to visible sounding). Sign (bank/pit) — from TPI (042).
- In literature as named-method "visibility-to-spot-height" NOT found — author's angle over monotonicity.

### B3. THALWEG/RIDGE to nearest sounding (strengthening B1)
Break flat face not by one edge, but by LINE of thalweg (channel — pit) or ridge (bank) through face,
anchored to nearest real sounding.
- **= skeleton A2, but with real sounding** instead of invented slope; **= ANUDEM A6**, but TIN-native and
  anchored to measurement.
- **Line direction** (ridge up / thalweg down) set by SIGN from detection [042](042_closed_contour_extremum_banks_pits.md) (TPI).
- Reuses §6 (thalwegs). Closes 041 + 042 + §6.

---

## Proposed order (when selecting, NOT now)

1. sounding nearby → **thalweg/ridge to it** (B3, real height, direction from 042);
2. else and pair convex → **flip to neighbor isobath** (A1/Ware);
3. closed pocket no sounding → **skeleton-point** (A2/Gold-Dakowicz) with LOW confidence, or
   mark flat (honest remainder).

## Notes

- This is REFERENCE. Implementation — separate tasks (041 = A1). Pick new method here, then file.
- Correction (2026-06-22): author's idea — about FIXING flat face, not "flat = bank indicator".
- All sources — verified-search (full texts not read; mark when entering GLOSSARY).
