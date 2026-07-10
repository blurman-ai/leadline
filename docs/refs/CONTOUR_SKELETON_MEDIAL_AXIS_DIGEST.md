# Contour skeleton / medial axis — digest

Compiled 2026-07-10. Covers the Chordal-Axis-Transform / Voronoi-medial-axis family used as the
thalweg/ridge PRIOR from bare contour shape (tasks 083/120, `src/geomorph/skeleton.cpp`). **Does
NOT duplicate `docs/refs/THALWEG_CHANNEL_ALGO_DIGEST.md`** (which covers the five flow/curvature
raster papers — Orlandini x2, Passalacqua, Thommeret, Moretti-Orlandini); cross-reference that file
for the flow-based family. **REFERENCE ONLY — not ground truth**, confidence flags per entry.

## A. Chordal Axis Transform (CAT) — the skeleton primitive

- **Prasad, L. (1997).** "Morphological Analysis of Shapes." *CNLS Newsletter* No. 139,
  LALP-97-010-139, Center for Nonlinear Studies, Los Alamos National Laboratory, July 1997.
  Introduces the Chordal Axis as a subset of the medial axis extracted directly from a **constrained
  Delaunay triangulation of the sampled boundary**: internal ("chordal") triangulation edges
  approximate the maximal chords/tangent circles of the shape. This is exactly leadline's
  `contourSkeleton` construction — CAT read off the project's own CDT, no raster. **Companion
  1997 venue:** Prasad, Rao & Zweig, "Skeletonization of Shapes Using Delaunay Triangulations," 5th
  SIAM Conf. on Geometric Design, Nashville TN, Nov 1997. **[verified from document — found via live
  web search 2026-07-10; NOT previously given a full citation anywhere in the project's own docs
  (GLOSSARY/DECISIONS/backlog all just say "Prasad 1997" without title/venue) — this closes that
  gap]**
- **Known limitation, project-documented (task 120):** raw CAT is sensitive to boundary-sample
  irregularity ("angularities") and, in leadline's usage, a CAT segment only exists where a face has
  two contour<->contour edges — an interior sounding vertex can puncture the chordal axis inside a
  pocket. Task 120 fixed this (2026-07-10) with a soundings-free SCAFFOLD CDT (thalwegFromChart:
  bounding contours + walls only; pocket-boundary-local re-triangulation kept as fallback); this is
  leadline's own adaptation, not from Prasad. Follow-on published fixes to CAT's angularity (not adopted by
  leadline, recorded for completeness): **Prasad group's own rectification papers** — "Rectification
  of the Chordal Axis Transform and a New Criterion for Shape Decomposition," *DGCI 2005* (Springer
  LNCS 3429), and the journal version in *Image and Vision Computing*, add edge valuations to smooth
  the raw CAT / detect strong edges. **[verified from document — found via live web search
  2026-07-10]**

## B. Voronoi medial axis from contours + constant-slope depth (the PRIMARY method, task 083)

- **Thibault, D. & Gold, C.M. (2000).** "Terrain Reconstruction from Contours by Skeleton
  Construction." *GeoInformatica* 4(4):349-373. DOI:10.1023/A:1026509828354. Voronoi skeleton of a
  contour set splits flat (same-elevation) triangles; elevation along the skeleton is assigned by
  constant-slope interpolation between the two bounding contour levels (`level +/- r*s`, empty-circle
  radius x slope — the "MAT prior" cited throughout `ALGO_WIKI.md`/`DECISIONS.md`). This is
  leadline's ADOPTED-ADAPTED primary for case-2 thalweg/ridge lines; depth assignment is deferred to
  a later pass (task #118) rather than computed at trace time. **[from project docs only — this
  paper is also the anchor of the existing THALWEG digest's "gaps" section]**
- **Dakowicz, M. & Gold, C.M. (2002).** "Visualizing Terrain Models from Contours: Plausible Ridge,
  Valley and Slope Estimation." *Proc. ISPRS Workshop on Visualization and Animation of Landscape
  Heritage*. Ridge/valley classification from which side of the skeleton separates points on the SAME
  contour. **[from project docs only]**
- **Dakowicz, M. & Gold, C.M. (2003).** "Extracting Meaningful Slopes from Terrain Contours." *Int.
  J. Computational Geometry & Applications (IJCGA)* 13(4):339-357. DOI:10.1142/S0218195903001220.
  Voronoi/medial-axis angle criterion for slope-line direction between contours — feeds both the
  skeleton-typing work (083) and the correspondence/slope-line task (092, see
  CORRESPONDENCE_SLOPE_LINES_DIGEST.md). **[from project docs only]**
- **Aumann, G., Ebner, H. & Tang, L. (1991).** "Automatic Derivation of Skeleton Lines from Digitized
  Contours." *ISPRS J. Photogrammetry & Remote Sensing*. Medial axis between two parts of ONE
  contour (concave-inward skeleton) — cited in `GLOSSARY.md` ("Thalweg") alongside Thibault & Gold as
  foundational skeleton-lines-from-contours literature. **[from project docs only — full
  volume/pages not recorded in project docs, verify before external citation]**
- **Moretti, G. & Orlandini, S. (2008).** "Automatic Delineation of Drainage Basins from Contour
  Elevation Data Using Skeleton Construction Techniques." *Water Resources Research* 44, W05403.
  DOI:10.1029/2007WR006309. Applies skeleton construction (same family as Thibault-Gold) to drainage
  basin delineation directly from contour data — cited in the 083 DECISIONS entry as supporting
  literature for building thalwegs from contour shape rather than flow-accumulation. **[from project
  docs only]**

## C. Adjacent / not-adopted skeleton literature (recorded for completeness, task 059 survey)

- **Zhu, C. et al. (2014).** Dichotomizing-interpolation TIN-surface refinement from contours.
  *Computers & Geosciences*. Recorded during the 059 flat-triangle-methods survey as an efficient
  contour-to-TIN refinement technique; not adopted. **[from project docs only — exact author list
  and volume/pages not recorded, treat as search-snippet only]**
- **Christensen, ~.** "Fitting a Triangulation to Contour Lines." *Auto-Carto 8* (1988). Early
  contour-to-TIN fitting work, recorded as historical reference in task 059. **[from project docs
  only — first name/initials not recorded in project docs]**
- **Kweon, I.S. & Kanade, T. (1994).** "Extracting Topographic Terrain Features from Elevation Maps."
  *CVGIP: Image Understanding* 59(2):171-182. Peak/pit/ridge/ravine extraction via a "topographic
  change tree" — recorded during the 059 survey of rule-of-V's / partial-wrapping bank detection, not
  adopted as the primary method (Wood 1996 TPI is the adopted one, see
  TERRAIN_MORPHOMETRY_FLOW_DIGEST.md). **[from project docs only]**
- **Fisher, P., Wood, J. & Cheng, T. (2004).** "Where Is Helvellyn? Fuzziness of Multi-scale
  Landscape Morphometry." *Trans. Institute of British Geographers* 29(1):106-128. Fuzzy-membership
  extension of Wood 1996's peak/pit/pass classification across scales — recorded in `JOURNEY.md` §27
  as literature for a possible bank-PROBABILITY refinement (not implemented; region-lift/bank-shape
  work was deferred pending author steer). **[from project docs only — DOI not recorded in project
  docs]**

## Where this feeds the project

`src/geomorph/skeleton.cpp` (task 083, `contourSkeleton`); typed channel/ridge/transit segments
(DECISIONS 2026-06-26 "Contour skeleton TYPED"); pocket-boundary redesign (task 120, in `backlog/new/`).
Depth-deferred contract and the deep-bias sounding anchor are recorded in `docs/HANDOFF_GEOMORPH.md`
and `ALGO_WIKI.md` ("Contour medial-axis skeleton + MAT constant-slope depth" entry) — read those for
the project's own adaptation, this file only backs the citations.
