# CDT / exact predicates / point location / Steiner refinement / contouring degeneracy — digest

Compiled 2026-07-10 by agent-assisted sweep of `DECISIONS.md`, `docs/GEOMORPHOLOGY_METHODS.md`
(dossier) sections 9-10, `GLOSSARY.md`, `THIRD_PARTY.md` and `backlog/**/*.md` citations for
Stage-2/Stage-3 geometry-core methods (constrained Delaunay, exact predicates, point location,
sliver/Steiner refinement, snap-rounding, isobath contouring/degeneracy). **REFERENCE ONLY — not
ground truth.** Most entries below were already independently web-verified by a prior deep-research
pass recorded in `DECISIONS.md` / `docs/GEOMORPHOLOGY_METHODS.md` (their own "(verified)" tags) — I
did not re-fetch every primary source myself in this compilation pass, so entries are flagged
**[from project docs only — verify before external citation]** unless noted otherwise. A handful of
foundational ones were spot-checked live (flagged **[verified from document]** = confirmed via a
fresh web search in this session, not full-text read).

## A. Exact geometric predicates

- **Shewchuk, J.R. (1997).** "Adaptive Precision Floating-Point Arithmetic and Fast Robust Geometric
  Predicates." *Discrete & Computational Geometry* 18(3):305-363. DOI:10.1007/PL00009321.
  Adaptive-precision expansion arithmetic giving `orient2d`/`incircle` an exact sign at the cost of
  falling back to higher precision only when the low-precision estimate is ambiguous — the public
  basis for leadline's ban on `double`/epsilon predicates (CLAUDE.md §3). Free PDF at
  people.eecs.berkeley.edu/~jrs/papers/robustr.pdf. **[verified from document — DOI and venue
  confirmed live 2026-07-10]**
- **Shewchuk, J.R. (2002).** "Delaunay Refinement Algorithms for Triangular Mesh Generation."
  *Computational Geometry* 22(1-3):21-74. DOI:10.1016/S0925-7721(01)00047-5. Sizing/grading and
  Local Feature Size (LFS) theory behind Delaunay refinement termination guarantees; cited as the
  basis for off-center sizing (see D below). **[from project docs only]**
- **Kettner, L. et al.** "Classroom Examples of Robustness Problems in Geometric Computations."
  Cited alongside Shewchuk 1997 in `DECISIONS.md` (2026-06-19 entry) as motivation for banning
  `double`/`long double` epsilon-tuned predicates — worked examples of where floating-point
  orientation tests flip sign. **[from project docs only — exact venue/year not recorded in project
  docs, verify before external citation]**
- **de Berg, M., van Kreveld, M., Overmars, M. & Schwarzkopf, O.** *Computational Geometry:
  Algorithms and Applications*, 3rd ed. Springer. Textbook basis for DCEL/half-edge topology and
  general CDT/TIN theory throughout the project (GLOSSARY "DCEL/half-edge"; DECISIONS Stage-3 entry
  cites ch.9 for TIN/piecewise-linear height fields). ISBN 978-3-540-77973-5. **[from project docs
  only]**

## B. Delaunay/CDT construction

- **Bowyer, A. (1981).** "Computing Dirichlet Tessellations." *Comput. J.* 24(2):162-166. — and
  **Watson, D.F. (1981).** "Computing the n-dimensional Delaunay Tessellation with Application to
  Voronoi Polytopes." *Comput. J.* 24(2):167-172. Incremental insertion + cavity retriangulation
  (Bowyer-Watson) — leadline's own `cdt::delaunay` implementation (own code, not Shewchuk's
  `Triangle`, to keep the dependency permissive per CLAUDE.md §4). **[from project docs only]**
- **Anglada, M.V. (1997).** "An Improved Incremental Algorithm for Constructing Restricted Delaunay
  Triangulations." *Computers & Graphics* 21(2):215-223. Pseudopolygon re-triangulation for
  constraint-edge insertion (recursive: pick the cavity vertex whose circumcircle contains no other
  cavity vertex) — leadline's constraint-insertion method, chosen over Sloan's insert+Lawson-flip
  variant to avoid protecting constrained edges from flip cycles. **[from project docs only]**
- **Sloan, S.W. (1993).** "A Fast Algorithm for Generating Constrained Delaunay Triangulations."
  *Computers & Structures* 47(3):441-450. Alternative CDT-constraint-insertion algorithm (insertion +
  Lawson flips); recorded as the rejected alternative to Anglada. **[from project docs only]**

## C. Point location (walk-based, for performance)

- **Mucke, E.P., Saias, I. & Zhu, A. (1999).** "Fast Randomized Point Location Without
  Preprocessing." *Proc. SoCG 1999* (also *Comp. Geom.* 12(1-2):63-83). Jump-and-walk seeding
  followed by straight-walk to the query point; leadline uses **deterministic** (fixed n^(1/3)-step)
  seeding instead of the paper's randomized seeding, to keep the build byte-identical. **[from
  project docs only]**
- **Lawson, C.L. (1977).** "Software for C1 Surface Interpolation." In *Mathematical Software III*,
  Academic Press. Origin of straight-line walk / edge-flip terminology used for the walk-based point
  location and later Lawson-flip restoration. **[from project docs only]**

## D. Sliver / Steiner-point refinement

- **Ungor, A. (2009).** "Off-centers: A New Type of Steiner Points for Computing Size-optimal
  Quality-guaranteed Delaunay Triangulations." *Computational Geometry* 42(2):109-118.
  DOI:10.1016/j.comgeo.2008.06.002 (conference version: LATIN 2004, LNCS 2976). Off-center = Steiner
  point placed on the bisector of the shortest edge, at a distance bounded by local scale, instead of
  at the circumcenter — prevents the short-edge cascade that circumcenter insertion caused on dense
  charts (measured: +39,400 points / mesh x2.6 on US5NY1CM before switching). Leadline's "local scale"
  proxy (median edge length of the bounding fan x k) is an OWN engineering specialization, not from
  the paper. **[from project docs only]**
- **Ruppert, J. (1995).** "A Delaunay Refinement Algorithm for Quality 2-Dimensional Mesh
  Generation." *J. Algorithms* 18(3):548-585. DOI:10.1006/jagm.1995.1021. Foundational
  Delaunay-refinement / Local-Feature-Size sizing theory underlying off-center bounds and grading.
  **[from project docs only]**
- **Tournois, J. et al. (2009).** "Interleaving Delaunay Refinement and Optimization." *ACM TOG*
  28(3) (SIGGRAPH). Warning example of over-refinement cascade on dense input — cited as the
  motivating literature for choosing off-center over circumcenter. **[from project docs only]**
- **Chew, L.P. (1993).** Related warning literature on when/why Ruppert-style refinement can
  over-refine; cited alongside Miller-Pav-Walkington 2003 "When and Why Ruppert's Algorithm Works" in
  the same DECISIONS entry as Tournois 2009. **[from project docs only — exact title/venue for Chew
  1993 not recorded, verify before external citation]**

## E. Snap-rounding (v2-relax, DECISIONS 2026-06-22)

- **Hobby, J.D. (1999).** "Practical Segment Intersection with Finite Precision Output." *Comp.
  Geom.* 13(4):199-214. Practical snap-rounding technique with bounded finite-precision output —
  cited basis for allowing new/original vertices to move by <=1 quantization cell while keeping exact
  integer predicates (v2-relax constraint, `DECISIONS.md` 2026-06-22). **[from project docs only]**
- **Halperin, D. & Packer, E. (2002).** "Iterated Snap Rounding." *Comput. Geom.* 23(2):209-225.
  Bounded-displacement snap rounding with no topological discontinuities — the second cited basis for
  v2-relax. **[from project docs only]**

## F. Isobath contouring / degeneracy handling (Stage 3)

- **Lorensen, W.E. & Cline, H.E. (1987).** "Marching Cubes: A High Resolution 3D Surface
  Construction Algorithm." *ACM SIGGRAPH Computer Graphics* 21(4):163-169. DOI:10.1145/37402.37422.
  Conceptual ancestor of leadline's per-face TIN "marching" contouring (marching squares analogue);
  on a triangle (2-simplex) no lookup table / saddle ambiguity is needed, unlike a raster cell.
  **[from project docs only]**
- **Peucker, T.K., Fowler, R.J., Little, J.J. & Mark, D.M. (1978).** "The Triangulated Irregular
  Network." *Proc. DTM Symposium*, American Society of Photogrammetry, St. Louis, 9-11 May 1978,
  ~pp.516-540. Contouring as intersection of the surface with a sequence of horizontal planes,
  tracked per-face — the direct TIN precedent for leadline's Stage-3 face-marching contourer. Venue
  corrected in the dossier: this is the ASP DTM Symposium, not "Auto-Carto IV" as sometimes
  mis-cited. **[from project docs only]**
- **Edelsbrunner, H. & Mucke, E.P. (1990).** "Simulation of Simplicity: A Technique to Cope with
  Degenerate Cases in Geometric Algorithms." *ACM TOG* 9(1):66-104. DOI:10.1145/77635.77639. Symbolic
  perturbation for level-through-a-vertex and other degenerate contouring cases — used as a
  determinism-preserving alternative to epsilon-tuning (explicitly not an "epsilon fix").
  **[from project docs only]**
- **van Kreveld, M. (1997).** "Algorithms for Triangulated Terrains." *SOFSEM'97*, LNCS 1338,
  Springer, 19-36. DOI:10.1007/3-540-63774-5_95. General TIN-terrain-algorithms survey; sole author
  is van Kreveld (dossier corrects a common mis-attribution "de Berg & van Kreveld"). **[from project
  docs only]**
- **van Kreveld, M., van Oostrum, R., Bajaj, C., Pascucci, V. & Schikore, D. (1997).** "Contour Trees
  and Small Seed Sets for Isosurface Traversal." *Proc. 13th ACM SoCG*, 212-220.
  DOI:10.1145/262839.269238. Contour-tree/seed-set theory for isosurface traversal — background for
  contour topology, not directly implemented in v1. **[from project docs only]**

### Rejected / stop-flagged during the dossier's own verification pass (do not re-cite as-is)

- **"Heller, M. (1990)"** — content (per-face contour extraction) NOT confirmed from the primary
  source during the dossier's verification; rely on van Kreveld 1997 / Peucker 1978 instead.
- **"Crane et al. 2016"** for the per-face-gradient DDG formula — conflates two different works;
  correct attribution is de Goes, Crane, Desbrun, Schroder (2013) SIGGRAPH course notes; de Goes,
  Desbrun, Tong (2016) *ACM TOG*, DOI:10.1145/2897826.2927303; Crane (2019) n-dimensional cot formula
  (see TERRAIN_MORPHOMETRY_FLOW_DIGEST.md).

## Where this feeds the project

CDT construction/point-location/off-center refinement -> `src/cdt/*`; snap-rounding -> the v2-relax
DECISIONS entries (2026-06-22); contouring/degeneracy -> `src/contour/*` (Stage 3). See
`DECISIONS.md` entries dated 2026-06-19/20/22 and `docs/GEOMORPHOLOGY_METHODS.md` §9-10 for the
full algorithmic detail these citations back.
