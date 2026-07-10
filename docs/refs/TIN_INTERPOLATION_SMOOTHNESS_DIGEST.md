# TIN interpolation, smoothness (C1/G1), breaklines, data-dependent triangulation — digest

Compiled 2026-07-10. Covers per-face interpolation (P1, natural neighbor, Coons, Clough-Tocher,
Powell-Sabin), the C0-vs-C1 smoothness survey, crease/breakline detection, and data-dependent
triangulation (diagonal choice by data, not empty-circle geometry). Sources trace to
`docs/GEOMORPHOLOGY_METHODS.md` §9 and §14, `DECISIONS.md` (2026-06-21 "C1 surface upscale" through
"Tension refinement" entries), and `backlog/citation_decisions.md`. **REFERENCE ONLY — not ground
truth.**

## A. Baseline: P1 / barycentric linear interpolation

- **Nentchev, A.** PhD thesis, TU Wien, *Numerical Analysis and Simulation in Microelectronics by
  Vector Finite Elements*, §4.1.3, eq.4.41. Constant-per-face P1 gradient formula — leadline's Stage-3
  naive baseline (`interpolate/sample`). **[from project docs only]**
- **Farin, G. (2002).** *Curves and Surfaces for CAGD*, 5th ed. Morgan Kaufmann.
  ISBN 978-1-55860-737-8. Barycentric coordinates, triangular Bezier/BB form, Coons patches, Farin
  BB-cubic natural-neighbor — the single most-cited CAGD textbook across the interpolation cluster.
  **[from project docs only]**

## B. Natural neighbor (Sibson)

- **Sibson, R. (1980).** "A Vector Identity for the Dirichlet Tessellation." *Math. Proc. Camb. Phil.
  Soc.* 87(1):151-155. DOI:10.1017/S0305004100056589. — and **Sibson, R. (1981).** "A Brief
  Description of Natural Neighbour Interpolation." In Barnett (ed.), *Interpreting Multivariate
  Data*, Wiley, 21-36. Public-domain natural-neighbor (NN) interpolation and its C1 extension
  ("Sibson's C1 interpolant" `I1(x) = sum lambda_i (z_i + 1/2 g_i^T(x-p_i))`). **Rejected mis-citation
  (dossier stop-flag):** an entry "Bobach, Farin, Hansford, Umlauf..." for the C1-NN interpolant was
  found to conflate two different works during verification — use Sibson 1981 directly instead.
  **[from project docs only]**
- **Farin, G. (1990).** "Surfaces over Dirichlet Tessellations." *CAGD* 7, DOI:10.1016/0167-8396(90)
  90036-Q. True C1 BB-cubic natural-neighbor variant. Down-ranked for leadline's use: NN support
  "leaks" through constrained edges (walls/contours), a structural conflict with leadline's
  constrained-edge-as-barrier architecture. **[from project docs only]**
- **Hiyoshi, H. & Sugihara, K. (2004).** C2 natural-neighbor variant, *ICCSA 2004*. Cited only as the
  correct attribution for "C2 NN", replacing the same rejected "Bobach..." mis-citation. **[from
  project docs only]**
- **Park, S.W., Linsen, L., Kreylos, O., Owens, J.D. & Hamann, B. (2006).** "Discrete Sibson
  Interpolation." *IEEE TVCG* 12(2):243-253. DOI:10.1109/TVCG.2006.27. Cited as a cautionary example:
  "discrete Sibson" rasterizes the stolen-area computation, which conflicts with leadline's TIN-only
  constraint — recorded so nobody re-proposes it as a shortcut. **[from project docs only]**
- **Tinfour** (Apache-2.0) — natural-neighbor interpolation implementation, cited as a PERMISSIVE
  reference implementation existing (unlike CGAL's GPLv3 NN), not as a code source. **[from project
  docs only]**

## C. True C1 macro-elements over a triangle (Clough-Tocher, Powell-Sabin, Nielson)

- **Clough, R.W. & Tocher, J.L. (1965).** "Finite Element Stiffness Matrices for Analysis of Plates
  in Bending." *Proc. Conf. Matrix Methods in Structural Mechanics*, Wright-Patterson AFB, 515-545.
  Original Hsieh-Clough-Tocher (HCT) macro-element (proceedings sometimes dated 1966). Reduced-HCT is
  leadline's CHOSEN/PRODUCT C1 method (`anisoEstimateAt`, branch CloughTocher) after a full method
  survey (see below) — true C1 across edges, z=f(x,y), immutable xy, compatible with breakline
  exclusion. **[from project docs only]**
- **Powell, M.J.D. & Sabin, M.A. (1977).** "Piecewise Quadratic Approximations on Triangles." *ACM
  TOMS* 3(4):316-325. DOI:10.1145/355759.355761. C1 QUADRATIC macro-element (6-split), lower degree
  than HCT. Leadline attempted this (task 058) and got C1-WIP/broken: the simplified inner-ordinate
  recipe pulled the centroid into the cross-boundary derivative, breaking C1 (measured: edge kink
  8.9 degrees, worse than naive 0.6 degrees) — the exact recipe needs the reduced-PS EXACT C1
  conditions (Lai & Schumaker, *Spline Functions on Triangulations*, ch. on PS macro-elements), not an
  averaging shortcut. **[from project docs only]**
- **Nielson, G.M. (1979).** "The Side-Vertex Method for Interpolation in Triangles." *J. Approximation
  Theory* 25(4):318-336. DOI:10.1016/0021-9045(79)90020-0. C1 side-vertex method (cubic Hermite along
  edges + barycentric blend) — matches an idea the author proposed independently ("method 2: spline
  on edge from normals"); down-ranked below Clough-Tocher for leadline's v1 but recorded as a Tier-1
  candidate with a good crease story (explicit boundary derivative data). **[from project docs only]**
- **Akima, H. (1978).** *ACM TOMS* 4(2), DOI:10.1145/355780.355786 (and a 1984 triangle-based
  follow-up). Local gradient-estimation recipe usable as INPUT to the Tier-1 C1 methods above; own C1
  patch is crease-unaware, not adopted directly. **[from project docs only — exact 1978 title not
  recorded in project docs]**
- Down-ranked/out-of-scope tier from the same survey: **Gregory / Chiyokura & Kimura (1983)** G1
  stitching (parametric, redundant with PN triangles); **Zorin (1996)** Modified Butterfly,
  DOI:10.1145/237170.237254 (moves xy, incompatible with a fixed grid); **Loop/Catmull-Clark
  semi-sharp (DeRose 1998)** (approximating, does not pass through originals). Recorded so these are
  not re-proposed without re-reading why they were down-ranked. **[from project docs only]**

## D. Not usable as-is: normal-based tessellation (moves xy, only C0)

- **Vlachos, A., Peters, J., Boyd, C. & Mitchell, J.L. (2001).** "Curved PN Triangles." *Proc. I3D
  '01*, 159-166. DOI:10.1145/364338.364387. Cubic Bezier triangle from 3 vertices + 3 normals. Quoted
  directly by the dossier's own verification pass: "not necessarily everywhere tangent continuous",
  normal continuity "restricted to the shared vertices" — i.e. **C0 across edges, not G1**. Also
  quoted: "smooth interpolating schemes often generate extraneous creases" (their Fig.12) — an honest
  warning that true-C1 methods (like Clough-Tocher) can ring/overshoot, motivating leadline's
  bracket-clamp-then-gradient-tension fix (see F below). Rejected for the pipeline (moves xy against
  the fixed-grid/immutable-originals invariant); kept in the article as an examined counter-example.
  **[from project docs only — quoted text verified from PDF by the prior deep-research pass per the
  dossier, not re-verified by me this session]**
- **Boubekeur, T. & Alexa, M. (2008).** "Phong Tessellation." *ACM TOG* 27(5), SIGGRAPH Asia 2008.
  Project onto vertex tangent planes + barycentric blend. Quoted: "the collection of quadratic patches
  forms a C0 continuous surface... across edges or vertices the tangents are not continuous" — again
  only C0. Same moves-xy rejection as PN triangles. **[from project docs only — exact DOI/article
  number flagged as unverified by the dossier itself]**
- **Chiyokura, H. & Kimura, F. (1983).** "Design of Solids with Free-Form Surfaces." *ACM SIGGRAPH
  Computer Graphics* 17(3):289-298. G1 Gregory cross-boundary patch mechanism — abstract confirmed
  via secondary sources only, primary text not read; down-ranked (parametric, redundant with PN).
  **[from project docs only — explicitly flagged uncertain by the dossier itself]**
- **Hoppe, H. et al. (1994).** "Piecewise Smooth Surface Reconstruction." *SIGGRAPH '94*. Sharp-edge
  tagging mechanism, cited by analogy for breakline/crease exclusion from cross-boundary derivative
  matching; primary source not verified by the dossier, reference only. **[from project docs only —
  explicitly flagged uncertain by the dossier itself]**

## E. Crease / breakline detection (which edges are NOT smoothed across)

- **Botsch, M. & Kobbelt, L. (2004).** "A Remeshing Approach to Multiresolution Modeling." *Proc.
  SGP 2004*, 185-192. DOI:10.1145/1057432.1057457. Canonical dihedral-angle feature-edge detection
  (the same paper the CGAL PMP library itself cites for `detect_sharp_edges`) — the method basis for
  leadline's crease detector (task 055); the SPECIFIC threshold value is leadline's own calibration,
  not a value recommended by any source (no principled recommended value exists in the literature;
  X3D's own example is 0.5 rad, CGAL's example is 90 degrees — illustrative, not normative). **[from
  project docs only]**
- **Botsch, M., Kobbelt, L., Pauly, M., Alliez, P. & Levy, B. (2010).** *Polygon Mesh Processing*. A K
  Peters/CRC Press. ISBN 978-1568814261. Standard textbook secondary reference for the same
  dihedral-crease convention. **[from project docs only]**
- **ISO/IEC 19775-1 (X3D)**, field `creaseAngle`. Normative standard: "if the angle between the
  geometric normals of two adjacent faces is less than the crease angle, normals shall be calculated
  so that the faces are shaded smoothly across the edge; otherwise... a lighting discontinuity" —
  exactly the "< threshold -> smooth, >= threshold -> break" rule leadline adopted, cited because it
  is a normative standard (clean-room-safe) rather than a proprietary convention. **[from project docs
  only]**
- **CGAL** `detect_sharp_edges()` / `sharp_edges_segmentation()` — cited as METHOD/CONVENTION only
  (CGAL itself is GPLv3 and is never used as a dependency, per CLAUDE.md §4); documents the identical
  dihedral-angle-bound rule. **[from project docs only]**
- **Hugentobler, M. (2004).** *Terrain Modelling with Triangle Based Free-Form Surfaces*. PhD thesis,
  Univ. Zurich. Verbatim: "Breaklines ('hard breaklines')... across these lines the slope changes
  suddenly (only G0-continuity is reached)" — the exact C0/G1 semantics leadline uses for wall
  breaklines (task 054). **[from project docs only]**
- **Petrie, G. & Kennie, T.J.M. (1987).** "Terrain Modelling in Surveying and Civil Engineering."
  *Computer-Aided Design* 19(4):171-187. DOI:10.1016/0010-4485(87)90062-2. Engineering-DTM
  hard/soft-breakline context, cited alongside Hugentobler for task 054. **[from project docs only]**
- **Tsai, V.J.D. (1993).** "Delaunay Triangulations in TIN Creation: An Overview and a Linear-Time
  Algorithm." *IJGIS* 7(6):501-524. DOI:10.1080/02693799308901979. CDT-with-breaklines
  infrastructure background. **[from project docs only]**
- **Note (project's own design choice, not from any source):** "z-double" (one edge carrying two z
  values, water side vs land side) is NOT a standard term. Standard practice (ESRI) models a vertical
  face as TWO PARALLEL breaklines (top-z + bottom-z); leadline cites the breakline-discontinuity
  CONCEPT from the sources above, and records the z-double data structure itself as an own design
  choice in `DECISIONS.md`, not a reproduction of a named method.

## F. C1 stitching across patch seams + overshoot control

- **DeRose, T. (1990).** "Necessary and Sufficient Conditions for Tangent Plane Continuity of Bezier
  Surfaces." *CAGD* 7(1-4):165-179. DOI:10.1016/0167-8396(90)90028-P. G1/tangent-plane-continuity
  conditions for stitching adjacent Bezier patches without a visible seam. **[from project docs only]**
- **Du, W.-H. & Schmitt, F.J.M. (1990).** "On the G1 Continuity of Piecewise Bezier Surfaces: A
  Review with New Results." *Computer-Aided Design* 22(9):556-573. DOI:10.1016/0010-4485(90)90041-A.
  Rigorous primary source for C1/G1 Coons-patch stitching, cited together with Farin 2002 chs.20+22.
  Dossier note: do NOT cite Coons 1967 itself for stitching — it introduces the patch, not C1
  joining. **[from project docs only]**
- **Kobbelt, L. (2000); Grinspun, E. (2003) "Discrete Shells"; Wardetzky, M. et al. (2007).** Cited
  as the project's canon for HOW to measure global smoothness correctly: thin-plate bending energy
  `integral(z_xx^2 + 2 z_xy^2 + z_yy^2)`, converging for a truly C1 surface and diverging (~1/h) for a
  C0-faceted one — the metric that replaced a flawed earlier probe (finite-difference dihedral angle
  at a fixed offset into the face, which conflates curvature with kink and wrongly penalized C1 for
  its own smoothness). **[from project docs only — exact venue for the Kobbelt 2000 citation not
  recorded in project docs, verify before external citation]**
- **Duchon, J. (1977).** Thin-plate-spline origin, cited as the classical source of the bending-energy
  functional used in the smoothness metric above. **[from project docs only — exact title/venue not
  recorded in project docs]**

## G. Data-dependent triangulation (diagonal choice by DATA, not empty-circle geometry)

- **Dyn, N., Levin, D. & Rippa, S. (1990).** "Data Dependent Triangulations for Piecewise Linear
  Interpolation." *IMA J. Numerical Analysis* 10(1):137-154. DOI:10.1093/imanum/10.1.137. Defines the
  Angle-Between-Normals (ABN) diagonal-swap cost criterion (among four candidate cost functions) —
  the direct source for leadline's post-CDT diagonal-orientation pass (task 084): flip the shared
  diagonal of a face pair if it reduces the angle between the two face normals, orienting diagonals
  ALONG features (channel/slope) instead of blind empty-circle Delaunay. **[from project docs only]**
- **Rippa, S. (1992).** "Long and Thin Triangles Can Be Good for Linear Interpolation." *SIAM J.
  Numerical Analysis* 29(1):257-270. Anisotropic (long/thin) triangles ALONG a feature interpolate
  BETTER than Delaunay's isotropic preference — the theoretical justification for leadline's sliver
  policy: thinness ALONG a feature is acceptable/desirable, thinness OBLIQUE to a feature (a "skew
  sliver") is not. **[from project docs only]**
- **Gudmundsson, J., Hammar, M. & van Kreveld, M. (2000).** "Higher Order Delaunay Triangulations."
  *Comput. Geom.* 23(1):85-98 (also *Algorithmica*). Constrained-departure-from-Delaunay framework
  (order-k) used to bound how far DDT may depart from the empty-circle property, preventing sliver
  return. **[from project docs only]**
- **Gudmundsson, J., van Kreveld, M. & Speckmann, B. (2002).** Higher-Order Delaunay Triangulations,
  *Algorithmica*. Companion/extension citation for the same HODT bounding mechanism. **[from project
  docs only]**
- **Huang, ~. (2001).** Metric tensors for anisotropic mesh generation — cited for the anisotropic
  metric (depth Hessian / structure tensor) that aligns the diagonal direction to the minor
  eigenvector (along isobath/channel/wall), a refinement of pure ABN. **[from project docs only —
  first initial/full title not recorded in project docs]**
- **Ware, J.M. (1998).** "A Procedure for Automatically Correcting Invalid Flat Triangles Occurring in
  Triangulated Contour Data." *Computers & Geosciences* 24(2):141-150.
  DOI:10.1016/S0098-3004(97)00088-5. Flat-triangle (all three vertices at the same elevation)
  correction by edge-swap of the shared diagonal — leadline's `flat`-face fix (task 041), a special
  case that DDT (task 084) generalizes. **[from project docs only]**
  **Adjacent, stop-flagged:** "Eliminating contour line artefacts by using constrained edges,"
  *Computers & Geosciences* (2009) — author/DOI NOT confirmed verbatim during the dossier's
  verification pass; do not rely on it before independently verifying.

## H. Coons patch as a per-face/per-quad interpolant

- **Coons, S.A. (1967).** "Surfaces for Computer-Aided Design of Space Forms." MIT Project MAC,
  MAC-TR-41. Primary source for the bilinearly-blended/transfinite Coons patch — an INTERPOLATING
  (not approximating) alternative surface class leadline tested against P1 (task 043). Status:
  OPEN HYPOTHESIS per the dossier, not a given win — P1 on Delaunay-TIN is already near-optimal for
  linear/interpolating data. **[from project docs only]**
- **Triangular Coons (Side-Vertex/Side-Side operators).** *PLOS One* (2020). DOI:10.1371/journal.
  pone.0231617. CC-BY, open access. C1 triangular-Coons construction adapting the classical 4-sided
  patch to a triangle — the dossier's own stop-flag: the exact formula should be verified against the
  text before implementing; "where the patch is safe" (face-quality gating, e.g. min-angle/aspect
  ratio) is leadline's OWN heuristic, not a published criterion. **[from project docs only]**

## Where this feeds the project

`src/interpolate/` (P1 sampler, Clough-Tocher, Powell-Sabin attempt, Coons experiment);
`src/geomorph/feature_alignment` or equivalent DDT pass (task 084); crease/breakline detection (task
055, `src/dcel` adjacency + `wall` flag). The measured method-comparison table (kink degrees / worst
overshoot / ringing % / continuity class for P1, Clough-Tocher, Powell-Sabin, Coons, MlsC0,
TangentBlend) lives in `DECISIONS.md` (2026-06-21 "Comparison of all smoothing methods on REAL
seafloor") — this digest backs the citations behind that table, it does not reproduce the numbers.
