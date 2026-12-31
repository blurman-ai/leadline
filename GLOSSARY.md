# GLOSSARY

One term — one definition in our words + one public source. No proprietary definitions (clean-room,
CLAUDE.md §1). Expands as new concepts emerge.

## Domain (hydrography)

- **Isobath / depth contour** — line of equal depth on a chart. *IHO S-4; S-32 (Hydrographic Dictionary).*
- **Sounding** — single depth measurement at a point. *IHO S-57 / S-101.*
- **DEPARE (depth area)** — polygon area of depths with min/max range (e.g., 10–20 m). *IHO S-57 object catalogue.*
- **UKC (under-keel clearance)** — draft margin: depth − draft − safety margin. *IHO S-4.*
- **Safe-side / shoal bias** — errors should "err on the shallow side". *IHO S-4.* (In leadline
  synthetic depth always marked advisory, not trustworthy nav depth — BRIEF §0.5.)
- **Contour generalization** — simplification of isobaths for chart scale: segment length and vertex
  density bounded below by readability (IHO ENC rule ≈ **0.3 mm at chart scale**; literature also 0.5 mm),
  shape simplified by Douglas-Peucker — denser vertices at bends, sparse on straights. Vertex step ∝ scale
  denominator (0.3 mm × 1:50k ≈ 15 m, × 1:200k ≈ 60 m). *IHO S-4; Douglas & Peucker 1973;
  Skopeliti, Tsoulos & Pe'eri 2021 (IJGI 10(4):197, depth-contour generalization for harbour/approach charts).*
- **Chaikin corner-cutting** — line/curve smoothing by repeatedly replacing every corner with two points
  at ¼ and ¾ of its adjacent edges; the limit curve is a uniform quadratic B-spline. Rounds sharp angles
  and spikes without deleting genuine bends (unlike angle-threshold vertex dropping, which collapses
  coarsely-sampled tight curves). *Chaikin 1974 (Computer Graphics and Image Processing 3(4):346–349);
  limit = quadratic B-spline, Riesenfeld 1975.* In leadline used **display-only** (new constructed
  points) for the chart-like smooth look of generalized isobaths; the pipeline/CDT keeps the exact
  thinned polyline (clean-room originals-exact). See task 086.
- **S-57 / ENC** — vector format for electronic navigational charts. *IHO S-57 ed.3.1 (public spec).*
- **COMF / SOMF** — coordinate/sounding encoding multipliers in S-57 (quantization to integer grid). *IHO S-57 ed.3.1.*

## Geometry

- **Delaunay / CDT (constrained Delaunay triangulation)** — triangulation respecting specified edge constraints. *Shewchuk; de Berg et al., Computational Geometry.*
- **Constrained edge / break-edge** — edge that triangulation must preserve (contour, coastline, wall).
- **DCEL / half-edge** — topology with half-edges for traversing face/vertex adjacency. *de Berg et al.*
- **Exact geometric predicates** — exact sign of orient2d/incircle (integer/adaptive arithmetic), no double. *Shewchuk 1997; Kettner et al., Classroom Examples of Robustness Problems.*
- **WGS84 inverse geodesic** — shortest path distance/azimuth between two geodetic positions on the WGS84
  ellipsoid. Used as the metric-truth oracle for the ingest audit; this is a diagnostic measurement, not pipeline
  geometry. *Karney 2013, “Algorithms for geodesics”, Journal of Geodesy 87(1):43–55, DOI
  10.1007/s00190-012-0578-z; PROJ `geod` documentation.*
- **Meridian / prime-vertical radii of curvature** — the two principal ellipsoidal curvature radii `M` and `N`;
  local metres-per-degree are `(pi/180)M` along a meridian and `(pi/180)N cos(lat)` along a parallel.
  *Snyder 1987, Map Projections: A Working Manual, USGS Professional Paper 1395.*
- **Transverse Mercator** — conformal cylindrical projection onto a meridian-centred plane; scale error grows
  with easting distance from the central meridian, so it is local rather than exact over arbitrarily wide cells.
  *Snyder 1987; PROJ `tmerc` documentation.*
- **Coons patch** — smooth surface interpolation along boundary curves. *Farin, CAGD (classic 1960s).*
- **Shepard inverse-distance weighting (IDW)** — scattered-data interpolation/weighting with influence proportional to inverse distance power; here used only as a local evidence weight, never as a standalone surface method. *Shepard 1968, “A two-dimensional interpolation function for irregularly-spaced data”, Proc. 23rd ACM National Conference, DOI 10.1145/800186.810616.*
- **TIN contouring** — extracting isolines directly from triangular network (not raster).
- **Morton (Z-order) insertion order** — points sorted by bit-interleaved coordinates before incremental Delaunay insertion so Bowyer–Watson cavities stay local (`src/cdt.cpp`, #150). Pure function of the coordinates; determinism unchanged. *Morton 1966, IBM Canada technical report "A computer oriented geodetic data base and a new technique in file sequencing"; Bowyer 1981 / Watson 1981, Comput. J. 24(2).*
- **STR-packed R-tree** — static R-tree bulk-loaded by Sort-Tile-Recursive packing; used for nearest-segment and proper-crossing queries over isobath segments (`src/geomorph/segment_index`, #150), bit-equal to the linear scan. *Guttman 1984, SIGMOD, DOI 10.1145/602259.602266; Leutenegger, Lopez & Edgington 1997, ICDE, DOI 10.1109/ICDE.1997.582015.*

## Data-dependent triangulation (DDT, task 084)

- **DDT (data-dependent triangulation)** — edge-swap pass choosing quad diagonal by VALUES (Z), not just
  Delaunay geometry; diagonals align along channel/slope. *Dyn, Levin & Rippa 1990, "Data Dependent Triangulations
  for Piecewise Linear Interpolation".*
- **ABN (angle between normals)** — swap cost criterion: how sharply surface normal jumps across edge; flip accepted
  if total local Δ ABN decreases. *Dyn-Levin-Rippa 1990; Rippa 1992, "Long and thin triangles can be good for linear
  interpolation".*
- **Feature-alignment** — second term in diagonal score: does it match gradient direction/channel axis/nearest
  breakline. *Dyn-Levin-Rippa 1990 (data-dependent cost).*
- **HODT (higher-order Delaunay)** — constrained departure from Delaunay (order k): feature-alignment without sliver
  return. *Gudmundsson, Hammar & van Kreveld 2000, "Higher Order Delaunay Triangulations".*
- **Breakline / structural line** — edge along which surface changes slope sharply (wall, channel crest, quay); adjacent
  quad diagonals should align with it. *IHO S-4; standard TIN/DTM term.*
- **Sliver** — degenerate-thin triangle (small minimum angle); ruins interpolation. Oblique (non-feature-aligned) sliver
  is bad; thinness ALONG feature is acceptable. *de Berg et al., Computational Geometry.*
- **Guard** — swap rule: don't flip if result creates OBLIQUE sub-floor sliver (new pair min-angle below threshold and not
  feature-aligned). Exact orient2d. *task 084, project policy.*
- **Kill** — fallback: if oblique sliver still arises in feature-location, insert vertex on feature AXIS (channel bed) with
  correct Z; does not reverse alignment. *task 077, project policy.*

## Elastic-kinks (2D edge-kink tension, night 144)

- **2D edge-kink tension tau(e)** — bending price of a FREE interior TIN edge:
  tau = |z_B - z_A| * max(0, phi - phi_allow) / d_e with phi = 1 - (g1.g2)/(|g1||g2|) in WORLD-metre
  gradients (per-axis quant). Every isobath crossing e bends by theta(e) = angle(g1,g2) and the
  depth measure is |z_B - z_A|, so tau is the level-integrated kink load (~ int kappa^2 ds); phi ~
  theta^2/2 is already the quadratic term — do NOT square it. NO eps^2 in the denominator: it makes
  exactly-parallel gradients carry phantom tension (the plane unit test guards this). Flat faces
  carry zero tension by construction — watch flat_faces for plateau escapes. DDT family with a NEW
  cost function. *Dyn, Levin & Rippa 1990; Rippa 1992 (thin-along-feature sliver exception).*
- **phi_allow (source-turning allowance)** — a chart whose own isobaths turn nearby may carry kinks
  there: allowanceDeg(e) = min(90, A * sum(turn(v)·exp(-d(v,e)/R_v))) over STITCHED source-contour
  vertices (raw chart segments are unchained; stitch first). **R_v is the derived near of vertex v**
  (#199): its reach across the strip the edge lives in, i.e. the distance from v to the other rung of
  that strip — chart data, not a constant. Only the two rungs bracketing the edge's mid-depth
  contribute; a turn of another depth band is not evidence for it (DECISIONS 2026-12-14). `allowR > 0`
  is an explicit experiment override. Converted to phi units as (1-cos). Measured stratification
  before the change: smoothed synthetic chart 100% of E exempt, GR strait 45% exempt, sparse-rung fjord
  wall ~0% exempt. One dimensionless parameter A.
  *Same Dyn-Levin-Rippa DDT family; the stitched-turn field is the project's own design.*
- **Kink audit (kink_audit)** — allowance-aware census: energy totals, per-level crossed/k30/k45/
  u30/u45/u45m cards (u45m = MID-EDGE crossings only — near-endpoint crossings blend through the
  vertex and understate the turn), worst edges. Diagnostic/QC eye, not a densify step.
- **Break (source-isobath break)** — a direction change above 50 deg on a stitched chart polyline
  resampled at 10 m: the turn population the #198 gate counts as `spikes50`. Because ENC contours carry
  vertices 1 mm apart (the ingest upscales the 1e-7 deg grid), a raw-vertex 45 deg turn can be numeric
  jiggle — breaks are always read at the 10 m sample step.
- **Near a source-isobath break** (#199, BRIEF §0.1) — the source break's *reach into the strip that
  holds the measured line*: the distance from the break to the other charted rung of that strip. A
  measured break is excused when it lies within the reach of a source break on one of the two rungs
  bracketing its level; a rung with no neighbour falls back to its own median link. The value is chart
  data, never a chosen radius (DECISIONS 2026-12-14). Charted evidence: 8–81 % of charted intermediate
  breaks are excused by this rule across four crossband cells, so the field is necessary but not
  sufficient — level-only features drawn from soundings are not near any source break.
- **Foldback** — an edge with theta(e) near 180 deg: gradients ANTI-parallel across it, the
  extracted isobath reverses direction (direction fold, seen as 180 deg stitched turns / LREC
  direction reversals). Distinct from a mere sharp kink.

## Geomorphology over TIN

- **Per-face gradient / slope** — inclination computed on TIN face.
- **Flow direction (D8 / D-infinity)** — flow direction; adapts to triangulation, not raster. *O'Callaghan & Mark 1984 (D8); Tarboton 1997 (D-inf).*
- **Thalweg** — LINE of greatest depths along channel (channel bed axis, 1D). On sparse contours constructed from medial
  axis and asymmetrically pulled to deepest visible sounding (deep-bias). NOT synonym for "channel". *Aumann, Ebner &
  Tang 1991 (skeleton lines from contours); Thibault & Gold 2000.*
- **Channel** — AREA-corridor (2D) where bed deepens toward center; thalweg is its bed axis. NOTE: the per-face
  plan-curvature sign (kc<0) as the OPERATIVE definition was rejected in #108/#113 (scatter, not corridors — see
  docs/ALGO_WIKI.md); the corridor comes from the persistence network, curvature remains an areal background weight.
  *Peckham 2011; Wood 1996 (background only).*
- **Source-supported channel axis** — axis/section whose channel form is supported by chart soundings or
  bracketing isobaths; this is the #238 product evidence class. It is not the same as a route centreline.
- **Channel walls** (#255) — the two lines of the chart, isobath, coast or quay, between which the water goes down on both sides. At level L a wall is a shore or an isobath of
  level L or shallower, and the depths between them are deeper than L. Sources: Dakowicz & Gold (2002), ISPRS XXXIV-5/W3; Guilbert & Zhang (2012), ISPRS Annals I-2.
- **Expected thalweg / geometry-expected channel axis** — low-confidence centreline hypothesis inferred from
  water-body or terrain shape (embayment/corridor boundary, contour bends, flat-bottom skeleton) where direct
  depth evidence is weak or absent. It may reach toward confirmed-depth evidence but is NOT a measured deepest
  line and must keep distinct provenance/confidence. *McAllister & Snoeyink 1997/2000; Lewandowicz & Flisek
  2020 centerline/BPSplit; Prasad CAT; see docs/refs/THALWEG_CHANNEL_ALGO_DIGEST.md.*
- **Flat water, bridge, head** (#118) — triangles of the chart TIN with all corners on one charted line are flat only because nothing is known between the banks. A side of such a triangle that crosses
  the water is a bridge; a triangle with two sides on the line is a head. *Favalli & Pareschi 2004 (DEST), DOI 10.1029/2004JF000150.* The words bridge and head are ours.
- **Next deep place** (#118, own definition) — charted depth on the way down after which depths are shallower by more than they are uncertain (S-57 CATZOC A1, 0.5 m + 1 %). A thalweg line ends there.
- **Water compartment / embayment** — bounded water area (coastline/land/contour/DEPARE-derived boundary,
  mouth/open closure and head/base points, possibly holes/islands) whose shape can carry an expected axis.
  Detection is a geometry problem separate from assigning depth. In code: `WaterCompartment` (#119). *Swirad & Rees 2015; ICEDAP 2023; BPSplit 2020.*
- **Mouth closure / open end** — straight segment between two chart vertices that closes a compartment on the water
  side. It is constructed, carries no chart provenance and is not a coast. *Swirad & Rees 2015 (embayment edges).*
- **Reach (between shores)** — piece of water between two shores that face each other, from one branch, mouth or head to
  the next. It has two ordered banks, open ends, side mouths and islands. In code: `CompartmentMechanism::OppositeShores`
  (#119). *Prasad 1997; McAllister & Snoeyink 2000; Lewandowicz & Flisek 2020.*
- **Shore turn** — how far the shore of a bay turns from its steepest way into the land to its steepest way out, in degrees,
  measured over a quarter of the mouth width with narrower coves closed: 0 for a straight coast, 180 for a semicircle. Below
  90 the bay is *weak*: a bend of the open coast (#119, own definition).
- **Junction (of reaches)** — water where the ends of reaches meet, bounded by their closures and the shore between them; it may
  have no water of its own. In code: `WaterJunction` (#119). *Prasad 1997 (junction triangle).*
- **Side mouth** — opening in one bank of a reach, narrower than half the channel, that the reach passes (#119, own definition).
- **Detail** — length unit of the compartment detector: 1/1000 of the charted extent (#119, own definition).
- **Barrier** — pier or other loose hard line inside a water compartment, reported but not part of its boundary (#119).
- **Ridge / bank** — mirror of channel: bed shallows toward center (same #108 demotion of the per-face kc>0 sign).
  Bank is special case (shallow protrusion-hazard, anchored to shallowest sounding, shoal-bias; bank-lift — 042).
  *Wood 1996 (background only).*
- **Slope** — transit region (|kc|≤τ or flank signs diverge): no directed reconstruction, nothing augmented. *Peckham 2011.*
- **Medial axis / skeleton** — SYMMETRIC axial between pair of contours (dual to CDT); prior for thalweg/ridge line where
  no soundings. *Thibault & Gold 2000; Prasad 1997 (Chordal Axis Transform).*
- **Deep-bias / shoal-bias** — selection of EXTREMUM among visible soundings: thalweg → deepest visible sounding (deep
  line), bank → shallowest (safety). Mirror operations. *Calder & Mayer 2003; IHO S-44.*
- **Curvature morphometry** — detecting ridges/banks by surface curvature. *Wood 1996 (morphometry thesis).*
- **Drainage enforcement** — "burning" thalwegs for flow connectivity. *Hutchinson ANUDEM (from public description).*
- **Landform object (bank/pit record)** — one consolidated record per support region: kind, evidence class,
  state, region/ring, extremum anchor if measured, amplitude bounds, confidence and provenance ids. It
  replaces scattered per-face labels; a geometry-only candidate and a measured extremum are different
  evidence classes in the same record. *Project term (#251); merge-tree persistence after
  Edelsbrunner-Letscher-Zomorodian 2002.*
- **Extremum anchor** — a chart sounding on the correct side of the reference level, inside the object's
  support (its ring, or one of its faces when it has no ring), that fixes a bank/pit extremum
  (shallowest for a bank, deepest for a pit, shoal bias). Ring containment is membership; a ring-less
  anchor must also be visible from the seed in one monotone strip. One sounding anchors at most one
  object. Without it the object has no amplitude and no target depth. *Calder & Mayer 2003; IHO S-44;
  IHO S-4 §B-410.*
- **Drying shoal / island** — a closed ring at or above the drying line (level <= 0): an island when
  charted `LAND` or coastline lies inside, otherwise an intertidal drying shoal. Neither is a submerged
  bank; both stay in the object output as explicit candidates. *IHO S-4; S-57 DEPARE/LNDARE;
  GEOMORPH_PRINCIPLES P-ba2.*
- **Closed-contour containment** — a closed isobath ring encloses the region. Strong shape evidence for
  an extremum topology, but by itself it proves neither the sign nor the interior depth. *Kweon & Kanade
  1994; Hu, Liu & Wu 2024.*
- **Wall-tainted pocket** — flat pocket whose bounding environment is severed by a quay/coastline wall, so
  its bank/pit verdict is the wall's depth step rather than a navigable landform. Suppressed unless an
  independent sounding anchors it. *Project term (#251, after `wallTaintedPits`).*

## Insertion scheduler (task 153)

- **LiveCdt** — a constrained Delaunay triangulation that is kept, not rebuilt: a point is inserted by
  splitting its face into three and legalizing with edge flips that never touch a constrained edge.
  Every face slot carries a version; a rewrite (split or flip) is version +1. *Lawson 1977; Sloan 1993;
  local-Delaunay criterion Lee & Lin 1986.*
- **Living candidate** — a proposed insertion `(x, y, z)` bound to the face slot it was measured on and
  to that slot's version. It is valid only while the slot still carries the version: once a flip or a
  split rewrites the slot, the candidate is *invalidated* and can never fire, even if its `(x, y)` now
  lies inside a live face. *Project term (#153); the fact it rests on — a flip rewrites both adjacent
  triangles — is Lawson 1977.*
- **Owner version** — the version of the owner face slot at proposal time, stored in the candidate and
  re-checked before any insertion. *Project term (#153).*
- **Benefit (isobath-error area)** — the scheduler's common currency: `|z − z_P1| × (W / G) × meanEdge`
  in m², i.e. how far an isobath is displaced by the face's own surface error, times the face extent. A
  coarse-face candidate has no height evidence, so its benefit is 0 — the split is coplanar, but the
  Lawson flips it triggers do re-triangulate the ring (measured, #153). *Project definition (#153), not a
  literature method; the depth-error-over-slope relation behind it is elementary (isobath spacing =
  depth interval / slope).*
- **Oversize ratio** — resolution score of a face: `meanEdge / max(1.0 × median contour link, 0.10 ×
  local strip width)`. Ranks the zero-benefit class; a coarse face is a candidate only above 1. *Project
  definition (#153).*
- **Regenerated** — a new candidate proposed at the identity of an invalidated one because the need
  survived the topology change; journalled with a link to the old serial, never a revival of the old one.
  *Project term (#153).*
- **Group rule** — a candidate may carry a group, but only its `point` is inserted; the other members
  are journalled `GroupDropped` and must be re-proposed on the new TIN. No atomic group insertion
  exists. *Project rule (#153).*

## In-loop local relaxation (#200, #203)

- **Elastic (relaxation stencil)** — the weighted average a free vertex is pulled to by its barrier-guarded
  1-ring: `z_i <- sum_j w_ij z_j / sum_j w_ij`, clamped into the chart bracket. Swept synchronously
  (Jacobi) over a metric ball around the insertion, so the settle is independent of vertex order.
  *Briggs 1974, "Machine contouring using minimum curvature", Geophysics 39(1):39-48.*
- **Relaxation length** — the radius in world metres of the ball one insertion relaxes (not a hop count),
  so the support follows the chart's own scale. *Project term (#200).*
- **Linear precision** — a stencil property: `sum_j w_j (p_j - p_i) = 0`, so the weighted average of any
  affine surface `z = ax + by + c` equals the vertex's own height and the relaxation leaves a plane
  untouched. *Floater 2003 (mean-value coordinates) and Bobenko & Springborn 2007 (cotangent weights) both
  carry it; plain inverse-distance weights do not on a non-uniform ring.*
- **Mean-value weights** — `w_j = (tan(a_{j-1}/2) + tan(a_j/2)) / |p_i - p_j|` with `a_j` the fan angle at
  `p_i` between consecutive ring neighbours. Positive on any simple ring (so the average cannot leave the
  convex hull of the ring — a maximum principle) and linear-precise. The default in-loop elastic since
  `#203`. *Floater, M. S. (2003), "Mean value coordinates", Computer Aided Geometric Design 20(1):19-27.*
- **Cotangent weights** — `w_ij = (cot a + cot b)/2` from the two angles opposite edge `ij`; the standard
  discrete Laplace-Beltrami weight, linear-precise, non-negative only on a Delaunay star. Used by the
  global tensioned solve; not by the in-loop sweep (a constrained contour edge can make it negative).
  *Bobenko, A. I. & Springborn, B. A. (2007), "A Discrete Laplace-Beltrami Operator for Simplicial
  Surfaces", DCG 38(4):740-756.*
- **Opt-in tension term (`localRelaxTension`)** — a damped biharmonic correction added to each in-loop
  sweep: `u_i = (L z)_i / W_i`, `c_i = (L u)_i / W_i`, `z_i <- z_i + omega c_i`. It carries a contour's
  normal slope across a strip the way the global tensioned solve does; `omega = 0` (the default) is the
  plain harmonic elastic. *Smith & Wessel 1990 tensioned-spline energy (Geophysics 55(3):293-305),
  adapted to the 1-ring.*

## C1 Clough–Tocher path (#229)

- **C1 sector** — the connected fan of face corners around a TIN vertex joined through free
  (non-constrained, non-wall) edges. One gradient is stored per sector, so the cubic macro-element
  is C1 across free edges and may carry a normal-derivative jump (crease) across a constrained
  source isobath. *Project construction; Clough & Tocher 1965; Kosinka & Cashman 2015.*
- **Incenter split reduced CT** — the 3-split macro-element with split point at the triangle
  incenter and generalized barycentric first/second-ring formulas (`buildMicrosGeneral`). Incenter
  orthogonal projections onto all three edges lie inside the edges, so the zero-gradient baseline
  is a convex combination of corner values and range-restricted gradients can remain inside the
  face. *Clough & Tocher 1965; Farin 2002; Kosinka & Cashman 2015; Speleers 2010.*
- **Range-restricted gradient contraction** — when a face's 30 Bézier control ordinates leave its
  corner range, the sector gradients are contracted deterministically toward the zero-gradient
  baseline until all ordinates lie in the face corner range; bounded control ordinates imply the
  cubic patch lies in the corner range by the Bézier convex-hull property. *Schumaker & Speleers
  2010, "Nonnegativity preserving macro-element interpolation of scattered data", CAGD
  27(3):245–261.*
- **C1 contouring** — analytic cubic roots on micro-patch edges; shared macro-edge roots use a
  canonical Hermite cubic cache so neighboring faces emit identical crossings; faces touching an
  exact-level TIN vertex use the P1 symbolic tie rule (#223). *Clough & Tocher 1965 edge-cubic
  restriction; Edelsbrunner & Mücke 1990 symbolic perturbation for ties; #151 continuity rule.*

- **Scale-space Hessian depth ridge (research prototype #236)** — depth ridge where one world-frame
  Hessian eigenvalue is negative and the other is not strongly negative, maximized over Gaussian
  scales and normalized by `sigma^2`; used only by the #236 lab axis prototype, not product code.
  *Lindeberg 1998, "Feature detection with automatic scale selection", IJCV 30(2):79–116;
  Steger 1998, "An unbiased detector of curvilinear structures", IEEE TPAMI 20(2):113–125.*

## Project

- **Sparse-source trick** — extract coarse contours + sparse soundings from dense DTM (this is INPUT), set dense DTM aside as
  ground truth. *BRIEF §4.*
- **Gate** — stage acceptance surface by author. For surface features — interactive 3D viewer (`/view`) with switchable
  LAYERS and naive↔feature toggle: visible how surface and isobaths change from feature introduction. Naive (`z_naive`)
  immutable; each change separate layer. Static image for planar geometry only (dev-aid). No gate means stage not closed.
  *BRIEF §6; DECISIONS 2026-06-23.*
- **Confidence field** — a number in `(0, 1]` beside the evidence class, evaluated on the product TIN, not on a raster (#257). Each class has a third of the scale and the number never leaves it: assumed below
  1/3, bounded from 1/3, measured from 2/3. It ranks places inside a class and promises no accuracy. *Measured*: `C = min(h / (1 + (m/r)^2), L / (L + d))`, `m = g·sqrt(d^2 + p^2) + |z - z1|`, with `d` the distance to
  the nearest charted sounding or isobath of the same water, `p` = 20 m the error in its position, `g` the slope of the chart's own triangle, `z1` its depth, `r` = 1 m + 2 % of the depth, `L` = 3 depths or 25 m, `h` a Gaussian of the
  distance on the scale of the strip. Where `C` is below 2/3 the place is not measured. *Bounded and assumed*: the number falls evenly from the top of the class at the data to its bottom at half the **local gap**, which is twice the distance from the
  middle of a free side of the chart's own triangle to the nearest sounding or line, the widest side counting. A vertex has the least value of the water faces around it, a face the value at its centroid, an isobath
  segment the mean and minimum of five samples. Names in the outputs: `docs/CONFIDENCE_FORMATS.md`. *BRIEF §0.5, §4; Amante & Eakins 2016; IHO S-57 CATZOC; IHO S-44; composition ours, DECISIONS 2026-12-26 (#257).*
- **Evidence class** — what the depth at a place rests on (#257). *Measured*: charted data right here. *Bounded*: limited from both sides by charted data, between isobaths of different level or in a triangle of charted depths, one at least a
  sounding, that agree within one contour interval. *Assumed*: at most one limit is known: flat pocket, bay without soundings, closed isobath without a sounding, strip along a shore, channel between its soundings, ground whose depth
  the limiter decided (#267, #270, #280). *Land*: no depth. *IHO S-4 B-410; Kastrisios et al. 2019; DECISIONS 2026-12-26 (#257).*

- **Quay foot** (#264) — wet-side intersection of a vertical quay and the bed. One charted breakline
  can bound separate wet face fans with distinct depths at identical plan coordinates. Dredged-area
  minima come from DRVAL1 on DRGARE. [IHO S-57 Appendix B.1, Annex A](https://iho.int/uploads/user/pubs/standards/s-57/S-57%20Appendix%20B.1%20Annex%20A_Ed%204.4.0_FINAL.pdf)

**ISO 8211 / S-101 (#319).** ISO 8211 frames each record with an ASCII leader
and a directory locating its fields. The first record describes the data
fields. S-101 fixes their hydrographic meaning. For the contour overlay,
DepthContour refers to a curve with WGS84 vertices and an approximate Spatial
Quality, while Information carries the model confidence. See
[IHO S-100 Part 10a](https://iho.int/uploads/user/pubs/standards/s-100/S-100_5.2.0_Final_Clean.pdf)
and [IHO S-101 Annex B](https://metanorma.github.io/iho-s-101/documents/2.0.0/main/document.html).

**S-57 chain-node contour (#320).** A DEPCNT feature carries its depth in
VALDCO and references an edge. The edge holds interior vertices, points to
connected nodes at both ends and carries QUAPOS = 4 for approximate position.
See [IHO S-57 3.1 Part 3](https://iho.int/uploads/user/pubs/standards/s-57/31Main.pdf)
and [Appendix B.1](https://iho.int/uploads/user/pubs/standards/s-57/20ApB1.pdf).

**Inland ENC overlay (#322).** An S-57-based Inland ENC 2.5 group 2
cell with A in the usage position of the filename. The range encoded in
DSID.INTU identifies the usages of the underlying chart cells. The
overlay carries computed contours and their spatial quality.
[ES-RIS Annex 1, §§2.1 and 5.6.3](https://www.cesni.eu/wp-content/uploads/2024/12/ES_RIS_en_annexes_1_to_4.pdf).
