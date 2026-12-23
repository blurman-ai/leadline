# Thalweg / channel-axis algorithms — digest

Compiled 2026-12-23 for the author-directed reactivation of landform work (expected thalwegs,
banks/pits/deeps, classifier and model-layer display). This file fills the long-standing index entry
`THALWEG_CHANNEL_ALGO_DIGEST.md`: it combines the raster/DEM thalweg family with the vector skeleton
and water-polygon centerline literature that matters when a bay or corridor has few or no soundings.

**REFERENCE ONLY — not ground truth.** Every entry carries a confidence flag. Do not cite a
search-snippet-only item externally until its document has been read. Local PDFs follow the storage
policy in `docs/refs/README.md`: explicit CC-BY copies may live in `docs/refs/`; free-to-read but
non-CC copies are local-only in `data/refs/` and are not committed.

## 0. Terms used in this digest

- **Observed / source-supported channel axis** — an axis section whose depth form is supported by
  chart soundings or bracketing isobaths. This is the product object shipped by #238 in
  `<out>.iso.channels`.
- **Expected thalweg / expected channel axis** — a geometry-only hypothesis for where a channel or
  bed line should run, derived from the shape of a water area, a flat-bottom pocket, contour bends,
  coastline/land boundaries, or corridor boundaries. It is not evidence that the centre is deeper
  than the flanks.
- **Fairway / route centreline** — a navigational or route-planning line. Not a synonym for either
  thalweg concept above.

The distinction matters because much of the literature can produce a plausible centreline with no
depth evidence at all. That output is legitimate as an **expected axis**, but it must not borrow the
authority of a measured deepest-water line.

## A. Contour-skeleton family: axes from contour shape

- **Thibault, D. & Gold, C.M. (2000).** “Terrain Reconstruction from Contours by Skeleton
  Construction.” *GeoInformatica* 4(4):349–373. DOI:10.1023/A:1026509828354. Springer page:
  https://link.springer.com/article/10.1023/A:1026509828354. The abstract states that the skeleton /
  medial-axis transform can be extracted from the Voronoi diagram of a well-sampled contour map and
  used to insert additional points that eliminate “flat triangles”; elevations may then be estimated
  at those points, yielding intermediate TIN points and slope estimates. The full text was not
  obtained in this pass. **[abstract verified from publisher page; full text not obtained]**
- **Dakowicz, M. & Gold, C.M. (2002).** “Visualizing Terrain Models from Contours — Plausible Ridge,
  Valley and Slope Estimation.” *ISPRS Archives* XXXIV-5/W3. Open PDF:
  https://www.isprs.org/proceedings/XXXIV/5-W3/download/maciej.pdf; local reading copy
  `data/refs/Dakowicz-Gold-2002_Visualizing-Terrain-Models-Contours.pdf`. The paper uses the
  Delaunay/Voronoi crust-skeleton relationship: if crust edges form the contour boundary, remaining
  skeleton edges express shape. Skeleton branches separating points on the **same** contour generate
  ridge/valley lines, and inserting skeleton points removes flat triangles, including inside closed
  summits. It then separates geometry from a modelling assumption: heights can be estimated either
  from empty-circle radius under an equal-side-slope assumption, or by relative distance along the
  valley skeleton where a valley head can be found. Those heights are reconstruction assumptions,
  not measurements. **[verified from document]**
- **Moretti, G. & Orlandini, S. (2008).** “Automatic Delineation of Drainage Basins from Contour
  Elevation Data Using Skeleton Construction Techniques.” *Water Resources Research* 44, W05403.
  DOI:10.1029/2007WR006309. Local reading copy
  `data/refs/Moretti-Orlandini-2008_Drainage-Basins-Skeleton.pdf`. Between contours of different
  elevation the skeleton forms “stems” resembling intermediate contours; where contour lines are
  markedly nonstraight, skeleton branches form ordered trees. First-order branches connect stems to
  contours; same-level/closed-contour branches reveal minor ridges, valleys, peaks and depressions.
  Flat triangles are not a defect for this method but the very feature that exposes a morphological
  branch. The paper uses this structure for drainage divides, saddles, peaks/depressions and flow
  nets directly from contours. **[verified from document]**
- **Prasad, L. (1997).** “Morphological Analysis of Shapes.” *CNLS Newsletter* No. 139,
  LALP-97-010-139. The original was not obtained; the construction is verified through the later
  rectification paper below. **[bibliographic record/search-snippet only for the 1997 original]**
- **Prasad, L. (2005).** “Rectification of the Chordal Axis Transform and a New Criterion for Shape
  Decomposition.” Los Alamos report / DGCI lineage. Public PDF:
  https://www.osti.gov/servlets/purl/977914; local reading copy
  `data/refs/Prasad-2005_rectification-chordal-axis-transform.pdf`. The discrete CAT replaces
  maximal discs by empty circles through boundary samples; the corresponding CDT triangles are
  classified as terminal, sleeve or junction. Sleeve skeletal segments join midpoints of internal
  edges; junction triangles join edge midpoints to the circumcentre when acute or to the midpoint of
  the longest side when obtuse. Raw CAT oscillates in tapered regions and forces degree-3 branching.
  The rectification assigns a chord strength from approximate co-circularity of the two flanking
  triangles, suppresses weak chords, groups triangles into Delaunay polygons, and produces smoother
  branches plus higher-degree natural branch points. **[verified from document]**

**Leadline consequence.** This family proves that a contour/area shape can carry an axial hypothesis
before any depth is assigned. It does not prove depth. In leadline the geometry-first rule of #118
is therefore the right split: axis geometry first, depth only through the later evidence/relaxation
pass.

## B. Water-polygon centreline family: axes without depth evidence

- **McAllister, M. & Snoeyink, J. (1997).** “Medial Axis Generalisation of
  Hydrology Networks.” *AutoCarto 13*; journal version “Medial Axis Generalization of River Networks,”
  *Cartography and Geographic Information Science* 27(2):129–138 (2000), DOI:10.1559/152304000783547966.
  Public conference PDF:
  https://cartogis.org/docs/proceedings/archive/auto-carto-13/pdf/medial-axis-generalization-of-hydrology-networks.pdf;
  local reading copy `data/refs/McAllister-Snoeyink_medial-axis-hydrology-networks.pdf`. A medial
  edge of a river polygon is the bisector of the two nearest banks. That pairing identifies opposite
  banks, gives half-width as the distance to a bank, ties network attributes back to source banks,
  and extends Horton/Strahler ordering through lakes and wide rivers. The authors approximate the
  medial axis by adaptively densifying polygon boundaries and computing a point Voronoi diagram.
  They also warn that centroid joining can zig-zag; for long thin triangles a representative point
  based on the shortest edge and opposite vertex is smoother. Flow direction in lakes is completed
  by topological rules, not by geometry alone. **[verified from document]**
- **Lewandowicz, E. & Flisek, P. (2020).** “A Method for Generating the Centerline of an Elongated
  Polygon on the Example of a Watercourse.” *ISPRS IJGI* 9(5):304. DOI:10.3390/ijgi9050304. CC-BY
  local copy `docs/refs/Lewandowicz-Flisek-2020_centerline-elongated-polygon.pdf`. The method builds
  a TIN from polygon boundary breakpoints, keeps edges crossing the channel approximately
  perpendicular to flow and touching opposite banks, uses their midpoints, adds user/dataset start
  and end points, partitions the polygon into segments, and connects midpoints through topological
  adjacency. Because only selected cross-edges are used, side streams are not generated and then
  pruned; they are absent from the graph from the start. **[verified from document]**
- **Lewandowicz, E. & Flisek, P. (2020).** “Base Point Split Algorithm for Generating Polygon
  Skeleton Lines on the Example of Lakes.” *ISPRS IJGI* 9(11):680. DOI:10.3390/ijgi9110680. CC-BY
  local copy `docs/refs/Lewandowicz-Flisek-2020_BPSplit-lake-skeletons.pdf`. Base points are boundary
  points such as a river source/mouth where it enters a lake. They split the boundary into segments;
  the algorithm selects TIN edges whose endpoints touch two different boundary segments, removes
  edges incident to base points, and uses edge midpoints plus base points to build the skeleton by
  adjacency inside the partitioned polygon. For holes/islands the boundary must be sufficiently
  densified; otherwise skeleton edges can cross islands. Hole-boundary identifiers can be used to
  force or forbid skeleton passage between islands and outer banks. The paper also discusses zig-zag
  reduction, but that is a post-processing choice rather than the core evidence for leadline.
  **[verified from document]**
- **Wu, P., Yin, Y. & Li, C. (2019).** “Skeleton Line Extraction Method in the Areas with Dense
  Junctions Considering Stroke Features.” *GISTAM 2019*, pp. 193–200. DOI:10.5220/0007712601930200.
  Public PDF: https://www.scitepress.org/PublishedPapers/2019/77126/77126.pdf; local reading copy
  `data/refs/Wu-Yin-Li-2019_skeleton-dense-junctions-strokes.pdf`. Uses boundary-constrained Delaunay
  triangles: type I/II/III by adjacency count; type III triangles mark branch convergence. It notes
  three classical failure modes: saw-teeth at branches, spike skeletons from tiny boundary bumps, and
  elongated/offset end split lines when boundary nodes are sparse. The method densifies selected long
  boundary edges adaptively, associates nearby trident nodes when the effective connecting arc is
  shorter than the local approximate width, clusters dense junction areas, and orders arcs into
  strokes so continuity of the main structure is preserved. **[verified from document]**
- **Zhang, F., Sun, Q., Wen, B., Ma, J. & Lv, Z. (2022).** “Skeleton Line Extraction for Areal
  Hydrographic Elements Considering Spatial and Hierarchical Relationships.” *Geocarto International*
  37(27):16398–16417. DOI:10.1080/10106049.2022.2108910. Publisher page:
  https://www.tandfonline.com/doi/abs/10.1080/10106049.2022.2108910. The abstract says the method
  structures areal hydrographic elements as a graph, prunes it using spatial relationships and a
  length threshold, and improves the traditional unconstrained-edge-midpoint connection using spatial
  and hierarchical relationships; reported benefits are natural continuity, hierarchy and topological
  consistency. The full text is paywalled and was not obtained. **[abstract/search-snippet only]**
- **Wang, D. & Qian, H. (2026).** “Research on Skeleton Line Extraction Method for Polygonal
  Hydrological Elements with Complex Boundaries.” *Geocarto International*.
  DOI:10.1080/10106049.2026.2769678. The publisher/search abstract describes initial skeleton
  extraction plus branch clustering: Voronoi extraction, main skeleton first, branch skeletons as
  secondary paths, feature extraction/clustering, then merge. It is marked open access, but the
  publisher PDF endpoint returned HTTP 403 from this environment on 2026-12-23.
  **[abstract/search-snippet only]**

**Leadline consequence.** This is the most direct literature base for the author's “expected
thalweg”: a water area can yield a centreline before depths are known. BPSplit/CAT-style methods are
TIN-native, handle sparse uneven vector boundaries, expose opposite-bank width, and can be extended
to holes. The open literature also warns that junction topology and boundary sampling are first-class
parts of the algorithm, not cosmetic cleanup.

## C. Detecting the bay/embayment whose centreline is wanted

- **Swirad, Z.M. & Rees, W.G. (2015).** “Geomorphometric Analysis of a Rocky Coastline: an Example
  from Hornsund, Svalbard.” *International Journal of Geographical Information Science* 29(9):
  1694–1717. DOI:10.1080/13658816.2015.1061131. Abstract and CC-BY supplementary GNU Octave code at
  T&F Figshare: https://tandf.figshare.com/articles/dataset/Geomorphometric_analysis_of_a_rocky_coastline_an_example_from_Hornsund_Svalbard/1466898.
  The algorithm input is an ordered coastline. It redistributes vertices at equal arc-length spacing;
  nearest-neighbour turning angles are too noisy, so it computes angles between vertices a chosen
  number of steps away. Headlands are local maxima of this smoothed angle over four neighbours on
  each side. Embayment edges are then sought in a bounded neighbourhood of headlands using the
  short-vector angle; the public code carries thresholds 206/228/200/240 degrees for the cases
  described in comments. The output is a set of headlands, embayment edges and per-embayment
  width/depth/area/shape coefficients. **[paper abstract verified; exact algorithm details verified
  from CC-BY supplementary code, not from the paywalled paper body]**
- **Wellbrock, N.B., Jung, N.W., Retchless, D.P., Dellapenna, T.M. & Salgado, V.L. (2023).**
  “Introducing ICEDAP: An ‘Iterative Coastal Embayment Delineation and Analysis Process’ with
  Applications for the Management of Coastal Change.” *Remote Sensing* 15(16):4034.
  DOI:10.3390/rs15164034. CC-BY local copy `docs/refs/Wellbrock-etal-2023_ICEDAP-coastal-embayments.pdf`.
  ICEDAP uses epsilon convexity: a rolling circle of a chosen diameter generalizes a coastal bend;
  bends too sharp for the circle are epsilon-non-convex. In GIS implementation the rolling circle is
  approximated by sequential negative/positive buffers. A geometric series of buffer sizes produces
  nested embayments and sub-embayments; the detailed coastline and inlets are retained inside the
  outer embayment extent. The method is regional/remote-sensing oriented and depends on user-defined
  scale series, so it is not directly an ENC algorithm, but it is a verified public precedent for
  scale-dependent bay extraction. **[verified from document]**
- **Mitropoulos, V., Xydia, A., Nakos, B. & Vescoukis, V. (2014).** “The Use of Epsilon-Convex Area
  for Attributing Bends Along a Cartographic Line.” Citeseer summary:
  https://citeseerx.ist.psu.edu/viewdoc/summary?doi=10.1.1.503.7410. The abstract/snippet describes
  rolling circles of decreasing diameter, hierarchical bend trees, and bend size/shape attributes on
  a coastline case study. **[search-snippet only]**
- **Juridical-bay GIS methods** (for example the 2016 *Ocean & Coastal Management* paper) solve a
  legal bay-closing-line problem: maximize area under semi-circle and closing-line criteria. They are
  adjacent evidence that coastline indentations can be enumerated automatically, but their objective
  is legal, not geomorphic. **[search-snippet only; not a leadline method]**

**Leadline consequence.** A bay cannot be defined merely as “no soundings inside”. The ticket work
must first construct an explicit water-compartment/corridor object: coastline/land boundary, mouth or
outer closure, head direction, islands/holes and scale hierarchy. Only then does a medial-axis or
BPSplit centreline mean anything.

## D. Dense-DEM thalweg/channel extraction: evidence extraction, not sparse-data inference

- **Orlandini, S. et al. (2003).** “Path-Based Methods for the Determination of Nondispersive
  Drainage Directions in Grid-Based Digital Elevation Models.” *WRR* 39(6):1144.
  DOI:10.1029/2002WR001639. Local reading copy `data/refs/Orlandini-etal-2003_D8-LTD.pdf`. D8-LTD
  keeps a non-dispersive path but chooses the cardinal/diagonal branch that minimizes cumulative
  transverse deviation from the theoretical steepest ray. It is a published anti-jag mechanism at
  trace time, not smoothing after the fact. **[verified from document]**
- **Orlandini, S. & Moretti, G. (2009).** “Determination of Surface Flow Paths from Gridded
  Elevation Data.” *WRR* 45, W03417. DOI:10.1029/2008WR007099. Local reading copy
  `data/refs/Orlandini-Moretti-2009_surface-flow-paths-D8LTD.pdf`. Extends D8-LTD to surface flow
  paths; reports that path-based nondispersive LTD is competitive or better than dispersive methods
  for flow-path accuracy. **[verified from document]**
- **Passalacqua, P. et al. (2010).** “A Geometric Framework for Channel Network Extraction from
  LiDAR: Nonlinear Diffusion and Geodesic Paths.” *JGR Earth Surface* 115, F01002.
  DOI:10.1029/2009JF001254. Local reading copy `data/refs/Passalacqua-etal-2010_GeoNet-channel-network.pdf`.
  Uses nonlinear diffusion to remove noise while preserving channel boundaries, then defines channels
  as geodesics/minimal-effort curves whose cost integrates upstream drainage area and iso-height
  contour curvature. This is a global path criterion, not local stepping plus later smoothing.
  **[verified from document]**
- **Thommeret, N., Bailly, J.-S. & Puech, C. (2010).** “Extraction of Thalweg Networks from DTMs:
  Application to Badlands.” *HESS* 14:1527–1536. DOI:10.5194/hess-14-1527-2010. CC-BY local copy
  `docs/refs/Thommeret-Bailly-Puech-2010_Extraction-thalweg-networks-DTM.pdf`. A thalweg is the line
  joining lowest points of a gully. Significant concavity is detected only above a DTM-noise-derived
  convergence/plan-curvature threshold; weighted flow accumulation reconnects significant cells; the
  thick gully-floor area is thinned/vectorized; shortest segments below about twice the DTM resolution
  are removed. **[verified from document]**
- **Moretti, G. & Orlandini, S. (2023).** “Thalweg and Ridge Network Extraction from Unaltered
  Topographic Data as a Basis for Terrain Partitioning.” *JGR Earth Surface* 128, e2022JF006943.
  DOI:10.1029/2022JF006943. The publisher PDF itself states CC-BY; local copy
  `docs/refs/Moretti-Orlandini-2023_LANDMARK-thalweg-ridge.pdf`. Ridge points are cell-border
  midpoints/vertices not crossed by slopelines. Endorheic and exorheic basins are distinguished using
  average rejunction length; basins are connected through spilling saddles in increasing elevation
  order; thalweg/ridge networks are hierarchized by drainage and dispersal area without filling real
  depressions. **[verified from document; note this corrects the older refs README claim that the
  article is closed]**
- **Hiatt, M. et al. (2020).** “Geometry and Topology of Estuary and Braided River Channel Networks
  Automatically Extracted from Topographic Data.” *JGR Earth Surface* 125(1), e2019JF005206.
  DOI:10.1029/2019JF005206. Local preprint reading copy `data/refs/Hiatt-etal-2020_estuary-channel-networks.pdf`.
  LowPath computes a descending Morse-Smale complex; lowest paths traverse MS links. Sequential
  sufficiently different lowest paths form a multichannel network across bed-level jumps, with a
  volume-based “sand function” measuring separation between channels. This addresses bifurcating
  estuaries/braided systems where steepest-descent assumptions fail, but it requires a complete bed
  elevation field. **[verified from document]**
- **Schwenk, J. & Hariharan, J. (2021).** “RivGraph: Automatic Extraction and Analysis of River and
  Delta Channel Network Topology.” *JOSS* 6(59):2952. DOI:10.21105/joss.02952. CC-BY local copy
  `docs/refs/Schwenk-etal-2020_RivGraph-JOSS.pdf`. Converts a user-supplied binary channel mask into
  centreline links and junction nodes, prunes disconnected/invalid pieces, computes width from the
  distance transform along centreline coordinates, and assigns flow directions by morphology/topology.
  It is a networkization tool once a channel mask already exists. **[verified from document]**

**Leadline consequence.** These methods are strong once a reliable bathymetric surface or channel
mask exists. They cannot be the primary source of an expected axis in an evidence-empty bay, because
they need relief, accumulation, curvature or a mask. They remain relevant for validating extracted
morphology, anti-jag path construction, network hierarchy and future dense-surface analysis.

## E. Hydrographic evidence boundary

See `SOUNDING_ROLES_CHANNEL_DIGEST.md` and `HYDROGRAPHIC_BANKS_DEPRESSIONS_DIGEST.md`. The verified
chart-practice points are:

- least depths over banks/shoals and sills are safety-critical;
- deep soundings and lines of deepest water in narrow channels are real chart objects;
- small pits can be generalized away while shoals are preserved preferentially;
- a contour bend can support an axis hypothesis, but not crater-like inward deepening;
- closed contour containment is much stronger extremum evidence than a partial wrap.

Thus an expected axis must carry provenance. It may guide reconstruction as a low-confidence geometry
hypothesis, but it must not be rendered or consumed as a measured deepest-water line.

## F. Synthesis for leadline tickets

1. **Geometry-only does not mean arbitrary.** Literature supports centreline extraction from contour
   shape, water polygons, lakes, rivers and embayments. Such lines are shape-derived priors.
2. **Best-fit implementation family.** A TIN-native hybrid of CAT/BPSplit is the cleanest fit:
   explicit boundary segmentation and base points; CDT of the water/compartment boundary; selection
   of internal cross-edges that connect different boundary segments; midpoint graph; correct treatment
   of terminal/junction triangles, holes/islands and dense junctions; chord-strength or stroke
   mechanisms to prevent zig-zag rather than post-hoc smoothing.
3. **Width is part of the object.** Medial-axis literature treats width as the distance to opposite
   banks. A centreline without width/opposite-bank provenance is not enough for later corridor use.
4. **Bay extraction is a separate object-detection problem.** Coastline angularity/headland-edge
   methods and epsilon-convex hierarchy literature give public starting points. The bay polygon and
   mouth/head semantics must exist before a centreline is interpreted as going from mouth toward head.
5. **Endpoint anchoring is project-specific.** Literature gives skeleton/centerline construction; it
   does not prescribe leadline's endpoint rule. Project rule remains: an open endpoint may be locally
   anchored to the nearest chart sounding or bounding-isobath vertex **inside the same flat/water
   compartment**. It must not cross banks, isobaths or walls. Connecting inclined channel stretches
   is a separate densification/carving problem.
6. **No depth at trace time.** Thibault/Dakowicz heights are model assumptions. In leadline, depth
   comes only through source evidence and the BRIEF insertion-relaxation controls. An expected axis in
   a sounding-empty bay may influence placement/anisotropy/continuity, but must not create a local
   depth extremum unsupported by chart evidence.
7. **Validation must separate axis recall from depth effect.** Negative controls: flat shelf, closed
   pit, open uniform slope, wall-base false pocket. Positive controls: trapezoid/open channel,
   evidence-empty bay, forked inlet, island/hole, bay with a few soundings. Real-chart checks are
   qualitative only until hidden bathymetry or independent axis truth exists.

## G. Acquisition gaps recorded on 2026-12-23

- Thibault & Gold 2000 full text: not obtained; publisher abstract and Dakowicz/Gold secondary use
  verified. Citeseer download endpoint returned 404.
- Zhang et al. 2022: paywalled; only abstract obtained.
- Wang & Qian 2026: publisher marked open access but PDF endpoint returned HTTP 403 here.
- Prasad 1997 original: not obtained; Prasad 2005 rectification paper verifies the CAT construction
  and its failure modes.
