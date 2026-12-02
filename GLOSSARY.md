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
- **Coons patch** — smooth surface interpolation along boundary curves. *Farin, CAGD (classic 1960s).*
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
  there: allowanceDeg(e) = min(90, A * sum(turn(v)·exp(-d(v,e)/R))) over STITCHED source-contour
  vertices (raw chart segments are unchained; stitch first), R ~ 2 x median contour link, converted
  to phi units as (1-cos). Measured stratification: smoothed synthetic chart 100% of E exempt,
  GR strait 45% exempt, sparse-rung fjord wall ~0% exempt. One dimensionless parameter A.
  *Same Dyn-Levin-Rippa DDT family; the stitched-turn field is the project's own design.*
- **Kink audit (kink_audit)** — allowance-aware census: energy totals, per-level crossed/k30/k45/
  u30/u45/u45m cards (u45m = MID-EDGE crossings only — near-endpoint crossings blend through the
  vertex and understate the turn), worst edges. Diagnostic/QC eye, not a densify step.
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

## Project

- **Sparse-source trick** — extract coarse contours + sparse soundings from dense DTM (this is INPUT), set dense DTM aside as
  ground truth. *BRIEF §4.*
- **Gate** — stage acceptance surface by author. For surface features — interactive 3D viewer (`/view`) with switchable
  LAYERS and naive↔feature toggle: visible how surface and isobaths change from feature introduction. Naive (`z_naive`)
  immutable; each change separate layer. Static image for planar geometry only (dev-aid). No gate means stage not closed.
  *BRIEF §6; DECISIONS 2026-06-23.*
- **Confidence field** — per-cell trust field: high at constraints, low in wide gaps. *BRIEF §0.5, §4.*
