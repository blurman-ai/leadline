# Terrain morphometry, flow, drainage enforcement, surface networks / persistence — digest

Compiled 2026-07-10. This is the largest cluster: slope/aspect, curvature, D8/D-infinity flow
direction, flow accumulation, drainage enforcement/carving, morphometric point-classification
(peak/pit/pass/channel/ridge), and the Morse-Smale/persistence family used for channel-network
topology (tasks #108/#113). **Cross-reference, do not duplicate:**
`docs/refs/THALWEG_CHANNEL_ALGO_DIGEST.md` already covers the five thalweg-tracing raster papers in
depth (Orlandini 2003, Orlandini & Moretti 2009, Passalacqua et al. 2010, Thommeret et al. 2010,
Moretti & Orlandini 2023) — they are only listed here by name where a DIFFERENT fact about them is
relevant. Most citations below trace to `docs/GEOMORPHOLOGY_METHODS.md` sections 2-6 (already
independently web-verified there, tagged "(verified)" by a prior deep-research pass) plus
`DECISIONS.md` and task files 024-029, 042, 059, 088, 108, 113. **REFERENCE ONLY — not ground
truth.**

## A. Slope / aspect on TIN

- **Horn, B.K.P. (1981).** "Hill Shading and the Reflectance Map." *Proc. IEEE* 69(1):14-47.
  DOI:10.1109/PROC.1981.11918. 3x3-window finite-difference slope/aspect — used ONLY as a raster
  analogue for validation against held-out DTM, never in the TIN pipeline. **[from project docs
  only]**
- **Zevenbergen, L.W. & Thorne, C.R. (1987).** "Quantitative Analysis of Land Surface Topography."
  *Earth Surface Processes and Landforms* 12(1):47-56. DOI:10.1002/esp.3290120107. Partial-quartic
  9-point raster slope/aspect; same raster-only-for-validation role as Horn. Also the correctly
  attributed source for **profile** curvature only (see C below — tangential/plan curvature must NOT
  be attributed to this paper). **[from project docs only]**
- **Thurmer, G. & Wuthrich, C.A. (1998).** "Computing Vertex Normals from Polygonal Facets." *J.
  Graphics Tools* 3(1):43-46. DOI:10.1080/10867651.1998.10487487. Angle-weighted vertex-normal
  aggregation scheme — one of the weighting options for leadline's per-vertex slope/aspect (1-ring
  half-edge traversal). **[from project docs only]**
- **Max, N. (1999).** "Weights for Computing Vertex Normals from Facet Normals." *J. Graphics Tools*
  4(2):1-6. DOI:10.1080/10867651.1999.10487501. Weight `sin(alpha_i)/(|V_i|^2 * |V_{i+1}|^2)` — the
  dossier notes the ORIGINAL formula squares the edge lengths (a detail easy to mis-transcribe).
  **[from project docs only]**
- **Jin, S., Lewis, R. & West, D. (2005).** "A Comparison of Algorithms for Vertex Normal
  Computation." *The Visual Computer* 21(1-2):71-82. DOI:10.1007/s00371-004-0271-1. Comparative
  survey backing the choice of weighting scheme. **[from project docs only]**
- **Pike, R.J., Evans, I.S. & Hengl, T. (2009).** "Geomorphometry: A Brief Guide." Ch.1 in Hengl &
  Reuter (eds.), *Developments in Soil Science* 33, Elsevier. DOI:10.1016/S0166-2481(08)00001-9.
  General geomorphometry survey, cited repeatedly as secondary confirmation for older/harder-to-access
  sources (e.g. Hormann 1969, Cayley 1859, Maxwell 1870 content). **[from project docs only]**
- **Mancinelli, C., Livesu, M. & Puppo, E. (2019).** "A Comparison of Methods for Gradient Field
  Estimation on Simplicial Meshes." *Computers & Graphics* 83:92-102. DOI:10.1016/j.cag.2019.03.005
  (STAG 2018 conference version: "Gradient Field Estimation on Triangle Meshes"). Compares per-face
  piecewise-constant gradient (PCE) against vertex-based estimators (AGS/LSDD, local regression);
  concludes vertex-based is more accurate — the cited basis for task 088's plan to replace the naive
  per-face P1 gradient with a k-ring vertex-based estimator as the morphology direction source. **[from
  project docs only]**

## B. Curvature + ridge/valley point detection

- **Evans, I.S. (1980).** "An Integrated System of Terrain Analysis and Slope Mapping."
  *Zeitschrift fur Geomorphologie*, Suppl.-Bd. 36:274-295. Correctly attributed as the source of
  **profile** curvature terminology (no open PDF; cite from print). **[from project docs only]**
- **Peckham, S.D. (2011).** "Profile, Plan and Streamline Curvature: A Simple Derivation and
  Applications." *Geomorphometry 2011*, Redlands CA, 27-30. Restates/clarifies the profile/plan/
  streamline curvature family used throughout leadline's channel/ridge/bank classification
  (`GLOSSARY.md` "Channel", "Ridge/bank", "Slope"). **[from project docs only]**
- **Krcho, J. (1991)** and **Mitasova, H. & Hofierka, J. (1993)**, *Mathematical Geology* — correct
  attribution for **tangential/plan** curvature (the "sign of plan/tangential curvature = valley vs
  ridge" criterion). The dossier explicitly flags: do NOT credit this to Zevenbergen-Thorne 1987,
  which only covers profile curvature. **[from project docs only — full bibliographic detail (title,
  volume/pages) not recorded in project docs, verify before external citation]**
- **Meyer, M., Desbrun, M., Schroder, P. & Barr, A.H. (2003).** "Discrete Differential-Geometry
  Operators for Triangulated 2-Manifolds." In Hege & Polthier (eds.), *Visualization and Mathematics
  III*, Springer, 35-57. DOI:10.1007/978-3-662-05105-4_2. Mixed-Voronoi area weighting + cot-Laplacian
  discrete curvature operators. **[from project docs only]**
- **Rusinkiewicz, S. (2004).** "Estimating Curvatures and Their Derivatives on Triangle Meshes."
  *Proc. 3DPVT 2004*, 486-493. DOI:10.1109/TDPVT.2004.1335277. Per-face tangent-frame + LSQ
  second-fundamental-form fit for principal curvatures/directions — leadline's target method for
  principal curvature (more robust than the cot-path on irregular chart-derived meshes per the
  dossier's own assessment). **[from project docs only]**
- **Ohtake, Y., Belyaev, A. & Seidel, H.-P. (2004).** "Ridge-Valley Lines on Meshes via Implicit
  Surface Fitting." *ACM TOG (SIGGRAPH 2004)* 23(3):609-612. DOI:10.1145/1015706.1015768. Extremality
  coefficient / sign-change ridge-valley line extraction — the "extremum path" alternative to the
  geomorphometric (curvature-sign) ridge/valley path. **[from project docs only]**
- **Peucker, T.K. & Douglas, D.H. (1975).** "Detection of Surface-Specific Points by Local Parallel
  Processing of Discrete Terrain Elevation Data." *Computer Graphics and Image Processing*
  4(4):375-387. DOI:10.1016/0146-664X(75)90005-2. Classifies pits/peaks/saddles from the sign pattern
  of the 1-ring around a vertex — leadline's Morse-critical-point detector (`classifyCritical`) and
  the prominence-proxy ridge/thalweg pruning (task 028, DECISIONS 2026-06-23) both trace to this
  50-year-old public algorithm; raster-native originally, leadline takes only the sign-logic and
  orders the network via DCEL. **[from project docs only]**
- **de Goes, F., Crane, K., Desbrun, M. & Schroder, P. (2013).** "Digital Geometry Processing with
  Discrete Exterior Calculus." SIGGRAPH 2013 Course Notes. — and **de Goes, F., Desbrun, M. & Tong, Y.
  (2016).** "Vector Field Processing on Triangle Meshes." SIGGRAPH 2016 Course.
  DOI:10.1145/2897826.2927303. — and **Crane, K. (2019).** n-dimensional cot-formula note
  (cs.cmu.edu/~kmcrane/Projects/Other/nDCotanFormula.pdf). Correct attribution for the per-face
  gradient / cot-Laplacian DDG formulas, REPLACING an earlier mis-cited "Crane et al. 2016" that was
  rejected during the dossier's own verification pass (conflated authors/year/URL). **[from project
  docs only]**

## C. Flow direction: D8 / D-infinity / steepest descent on TIN

- **O'Callaghan, J.F. & Mark, D.M. (1984).** "The Extraction of Drainage Networks from Digital
  Elevation Data." *CVGIP* 28(3):323-344. DOI:10.1016/S0734-189X(84)80011-0. D8 baseline (single
  steepest-descent direction, 8-neighbor grid) — cited as historical/baseline only; leadline's actual
  flow direction is per-face on the TIN. **[from project docs only]**
- **Tarboton, D.G. (1997).** "A New Method for the Determination of Flow Directions and Upslope
  Areas in Grid DEMs." *Water Resources Research* 33(2):309-319. DOI:10.1029/96WR03137. D-infinity
  (continuous flow-direction angle split between the two nearest facet edges) — the direct source for
  leadline's per-face anti-gradient flow direction and exit-edge selection (`src/geomorph/flow`,
  DECISIONS 2026-06-23 "TIN flow direction"). **[from project docs only]**
- **Quinn, P.F., Beven, K.J., Chevallier, P. & Planchon, O. (1991).** "The Prediction of Hillslope
  Flow Paths for Distributed Hydrological Modelling Using Digital Terrain Models." *Hydrological
  Processes* 5(1):59-79. DOI:10.1002/hyp.3360050106. Multiple-flow-direction (MFD) partitioning —
  background alternative, not adopted (leadline uses single-direction D-infinity per face). **[from
  project docs only]**
- **Freeman, T.G. (1991).** "Calculating Catchment Area with Divergent Flow Based on a Regular Grid."
  *Computers & Geosciences* 17(3):413-422. DOI:10.1016/0098-3004(91)90048-I. MFD exponent-p
  partitioning formula. **[from project docs only]**
- **Holmgren, P. (1994).** "Multiple Flow Direction Algorithms for Runoff Modelling in Grid Based
  Elevation Models: An Empirical Evaluation." *Hydrological Processes* 8(4):327-334.
  DOI:10.1002/hyp.3360080405. **[from project docs only]**
- **Jones, N.L., Wright, S.G. & Maidment, D.R. (1990).** "Watershed Delineation with Triangle-Based
  Terrain Models." *J. Hydraulic Engineering* 116(10):1232-1251.
  DOI:10.1061/(ASCE)0733-9429(1990)116:10(1232). Direct precedent for per-face flow on a TIN (as
  opposed to grid) — cited alongside Tarboton 1997 in the 026 flow-direction task. **[from project
  docs only]**
- **Theobald, D.M. & Goodchild, M.F. (1990).** "Artifacts of TIN-Based Surface Flow Modeling." *Proc.
  GIS/LIS'90*, 955-964. Documents pits/flats artifacts on TIN flow models — motivates leadline's
  spilling-saddle (Priority-Flood) approach over naive single-direction tracing. **[from project docs
  only, grey literature]**
- **de Berg, M., Haverkort, H. & Tsirogiannis, C. (2011).** "Implicit Flow Routing on Terrains with
  Applications to Surface Networks and Drainage Structures." *SODA'11*, 285-296. Dossier corrects the
  year (2011, not 2009) and third author (Tsirogiannis). **[from project docs only]**
- **Yu, S., van Kreveld, M. & Snoeyink, J. (1996).** "Drainage Queries in TINs." *Proc. SDH'96*,
  Delft. Grey literature, TIN-native drainage-query precedent; also cited (as "SDH'97") in the #113
  merge-tree/flooding literature review as a domain-adjacent TIN precedent for flooding a triangulated
  terrain. **[from project docs only]**

## D. Flow accumulation / catchment area / channel initiation threshold

- **Tarboton, D.G. & Baker, M.E. (2008).** "Towards an Algebra for Terrain-Based Flow Analysis." Ch.
  12 in *Representing, Modeling and Visualizing the Natural Environment*, Innovations in GIS 13, CRC
  Press. DOI:10.1201/9781420055504. Master recursion `A_i = r_i*Delta + sum P_ki*A_k`, explicitly
  stated (verbatim, per the dossier) as applicable to grid, TIN, AND contour-flow-tube — the direct
  license for leadline's element-agnostic topological accumulation over TIN faces. **[from project
  docs only]**
- **Rheinwalt, A., Goswami, B. & Bookhagen, B. (2019).** "A Network-Based Flow Accumulation Algorithm
  for Point Clouds: Facet-Flow Networks (FFNs)." *JGR: Earth Surface* 124:2013-2033.
  DOI:10.1029/2018JF004827. Published TIN-native flow-accumulation analogue (per-facet gradient +
  shared-edge specific-catchment-area + topological/BFS accumulation with confluence waiting for all
  contributors) — the direct public precedent for `src/geomorph`'s topological-accumulation
  implementation. Stop-flag (dossier): the exact multi-edge split weights were behind a paywall and
  not read verbatim — leadline either needs the full text or must design the split from first
  principles and document that it did so. **[from project docs only]**
- **Moore, I.D., Grayson, R.B. & Ladson, A.R. (1991).** "Digital Terrain Modelling: A Review of
  Hydrological, Geomorphological, and Biological Applications." *Hydrological Processes* 5(1):3-30.
  DOI:10.1002/hyp.3360050103. Defines specific catchment area SCA = A/b. **[from project docs only]**
- **Montgomery, D.R. & Dietrich, W.E. (1988).** "Where Do Channels Begin?" *Nature* 336(6196):232-234.
  DOI:10.1038/336232a0. Generalized slope-area channel-initiation threshold `A*S^theta >= C`. **[from
  project docs only]**
- **Montgomery, D.R. & Dietrich, W.E. (1992).** "Channel Initiation and the Problem of Landscape
  Scale." *Science* 255(5046):826-830. DOI:10.1126/science.255.5046.826. `(A/b)*S^2` band [25,200] m —
  cited (task 027) as the channel-initiation-threshold form; leadline's own note (`ALGO_WIKI.md`)
  demotes this to CROSS-CHECK-ONLY because underwater there is no precipitation, so
  accumulation != discharge and the physical basis for the threshold does not transfer. **[from
  project docs only]**
- **Montgomery, D.R. & Dietrich, W.E. (1989).** "Source Areas, Drainage Density, and Channel
  Initiation." *Water Resources Research* 25(8):1907-1918. DOI:10.1029/WR025i008p01907. **[from
  project docs only]**
- **Tarboton, D.G., Bras, R.L. & Rodriguez-Iturbe, I. (1991).** "On the Extraction of Channel
  Networks from Digital Elevation Data." *Hydrological Processes* 5(1):81-100.
  DOI:10.1002/hyp.3360050107. Constant-stream-drop objective test for picking a support-area
  threshold. **[from project docs only]**
- **Pelletier, J.D. (2013).** "A Robust, Two-Parameter Method for the Extraction of Drainage Networks
  from High-Resolution Digital Elevation Models (DEMs)." *WRR* 49(1):75-89.
  DOI:10.1029/2012WR012452. **[from project docs only]**

## E. Drainage enforcement / carving / spurious-pit removal

- **Hutchinson, M.F. (1989).** "A New Procedure for Gridding Elevation and Stream Line Data with
  Automatic Removal of Spurious Pits." *J. Hydrology* 106(3-4):211-232.
  DOI:10.1016/0022-1694(89)90073-5. ANUDEM's founding paper: enforce monotone descent along stream
  lines, which carry NO elevations of their own — leadline's ADOPTED-ADAPTED reference for
  `src/geomorph/carve.{h,cpp}` and the "geometry-first, depth-later" contract that also underlies the
  thalweg work (task #118). Adaptations are ALL bathymetry-specific: fill is forbidden (raising the
  bed is anti-conservative for a nautical surface, opposite sign convention from land hydrology),
  carved depth is bracket-clamped, only Steiner vertices move. **[from project docs only]**
- **Hutchinson, M.F., Xu, T. & Stein, J.A. (2011).** "Recent Progress in the ANUDEM Elevation
  Gridding Procedure." *Geomorphometry 2011*, 19-22. Public description of the "lowest adjacent
  saddle / descending-chain condition / elevation tolerance" mechanics read verbatim by the dossier's
  verification pass — used explicitly so the project works from public description, not from
  proprietary ANUDEM code. **[from project docs only]**
- **Hutchinson, M.F., Stein, J.A., Stein, J.L. & Xu, T. (2009).** "Locally Adaptive Gridding of Noisy
  High Resolution Topographic Data." *18th IMACS/MODSIM Congress*, Cairns. Dossier corrects the
  author list to four (not two, as sometimes mis-cited). **[from project docs only]**
- **Barnes, R., Lehman, C. & Mulla, D. (2014).** "Priority-Flood: An Optimal Depression-Filling and
  Watershed-Labeling Algorithm for Digital Elevation Models." *Computers & Geosciences* 62:117-127.
  DOI:10.1016/j.cageo.2013.04.024. Min-priority-queue flood-from-boundary routing — leadline's
  ADOPTED accumulation-routing algorithm (task 027/081): guarantees every face drains to the domain
  boundary, works on irregular meshes, no raster filling of the underlying surface. **[from project
  docs only]**
- **Planchon, O. & Darboux, F. (2002).** "A Fast, Simple and Versatile Algorithm to Fill the
  Depressions of Digital Elevation Models." *CATENA* 46(2-3):159-176.
  DOI:10.1016/S0341-8162(01)00164-3. Cited as a FILL-algorithm contrast (leadline forbids fill by
  default; sign convention makes filling anti-conservative for bathymetry). **[from project docs
  only]**
- **Soille, P., Vogt, J. & Colombo, R. (2003).** "Carving and Adaptive Drainage Enforcement of Grid
  Digital Elevation Models." *WRR* 39(12):1366. DOI:10.1029/2002WR001879. Carving (as opposed to
  filling) drainage enforcement — direct methodological ancestor of leadline's carve-only policy.
  **[from project docs only]**
- **Lindsay, J.B. (2016).** "Efficient Hybrid Breaching-Filling Sink Removal Methods for Flow Path
  Enforcement in Digital Elevation Models." *Hydrological Processes* 30(6):846-857.
  DOI:10.1002/hyp.10648. Least-cost breach / hybrid breach-fill fallback. **[from project docs only]**
- **Garbrecht, J. & Martz, L.W. (1997).** "The Assignment of Drainage Direction over Flat Surfaces in
  Raster Digital Elevation Models." *J. Hydrology* 193(1-4):204-213.
  DOI:10.1016/S0022-1694(96)03138-1. Flat-surface drainage-direction assignment (graded Steiner
  insertion precedent) — flats are documented as a HARDER problem than pits (V-shape flat edges, sink
  nodes) requiring this separate treatment before steepest-descent tracing. **[from project docs
  only]**
- **Zhang, F., Zhou, Q., Li, Q., Wu, G. & Liu, J. (2018).** "An Enhanced Approach for Surface Flow
  Routing over Drainage-Constrained TINs." *Transactions in GIS* 22(1):43-57. DOI:10.1111/tgis.12294.
  Closest published precedent for drainage enforcement DIRECTLY on a TIN (as opposed to grid); dossier
  corrects the first-author attribution (Fangli Zhang; "Loaiciga"/"Du" are NOT authors) and the
  volume/pages (22(1):43-57, not 22(2):471-487, a commonly mis-cited version). **[from project docs
  only]**
- **Wang, L. & Liu, H. (2006).** "An Efficient Method for Identifying and Filling Surface
  Depressions in Digital Elevation Models for Hydrologic Analysis and Modelling." *IJGIS*
  20(2):193-213. DOI:10.1080/13658810500433453. **[from project docs only]**

## F. Morphometric point classification (peak/pit/pass/channel/ridge)

- **Wood, J. (1996).** "The Geomorphological Characterisation of Digital Elevation Models." PhD
  thesis, University of Leicester. Local-quadric classification of peak/pit/pass/channel/ridge/planar
  by sign of slope and curvature; implemented publicly in LandSerf and SAGA (`ta_morphometry`).
  Leadline's `ALGO_WIKI.md` records this as **REJECTED as the channel/ridge LINE definition**
  (measured: scattered, non-connected faces on real charts — "does this section look concave" is not
  "is a connected valley here") but **kept as the areal Slope/Flat background weight** and as one of
  two independent signals (with closed-contour topology) for bank/pit point classification (task
  042). **[from project docs only]**
- **Weiss, A.D. (2001).** Topographic Position Index (TPI), ESRI User Conference poster; also
  **Guisan, A., Weiss, S.B. & Weiss, A.D. (1999).** "GLM versus CCA Spatial Modeling of Plant Species
  Distribution." *Plant Ecology* 143:107-122. DOI:10.1023/A:1009841519580 (TPI formalized as
  `elevation - mean(neighborhood)`). Leadline's bank/pit classification (task 042) IS a TPI: +TPI =
  local shoal/bank, -TPI = pit. **[from project docs only]**
- **Lecours, V., Dolan, M.F.J., Micallef, A. & Lucieer, V.L. (2016).** "A Review of the Global
  Grand Challenges in Marine Geomorphometry." *Hydrology and Earth System Sciences (HESS)*
  20:3207-3244. DOI:10.5194/hess-20-3207-2016. Marine-context TPI/LTP review — background for
  applying land-derived geomorphometry to bathymetry. **[from project docs only]**
- **Calder, B.R. & Mayer, L.A. (2003).** "Automatic Processing of High-Rate, High-Density Multibeam
  Echosounder Data." *Geochemistry, Geophysics, Geosystems (G-Cubed)* 4(6):1048.
  DOI:10.1029/2002GC000486. CUBE algorithm; cited for the **shoal-bias hydrographic principle**
  (shallow soundings are PRESERVED for safety, never averaged away) — the direct source for
  leadline's rule "raise a bank to the SHALLOWEST sounding inside the loop, not the mean" (mirror of
  "thalweg -> deepest visible sounding"). Also cited elsewhere as domain-language for per-cell
  measurement uncertainty (NOT a method to copy) — see ROUTING_UKC_CONFIDENCE_DIGEST.md. **[from
  project docs only]**
- **Fisher, Wood & Cheng (2004)** and **Kweon & Kanade (1994)** — see
  `docs/refs/CONTOUR_SKELETON_MEDIAL_AXIS_DIGEST.md` §C (recorded there, cross-referenced here to
  avoid duplication).
- **Marine BPI/BTM precedent (position-index rasters over bathymetry):** **Lundblad, E.R. et al.
  (2006).** "A Benthic Terrain Classification Scheme for American Samoa." *Marine Geodesy*
  29(2):89-111. DOI:10.1080/01490410600738021. — and **Walbridge, S. et al. (2018).** "Unified
  Geomorphological Analysis Workflows with Benthic Terrain Modeler." *Geosciences* 8(3):94.
  DOI:10.3390/geosciences8030094. Cited (task #108) as the maritime-domain precedent for
  Bathymetric-Position-Index-style classification relying on position-index + curvature rather than
  hydrological runoff — noted explicitly as a "nuance" that supports leadline's non-hydrological
  reinterpretation of channel/ridge classification underwater. **[from project docs only]**

## G. Surface networks (topological structure lines) + Morse-Smale / persistence (tasks #108/#113)

- **Cayley, A. (1859).** "On Contour and Slope Lines." *Phil. Mag.* 18(120):264-268.
  DOI:10.1080/14786445908642760. — and **Maxwell, J.C. (1870).** "On Hills and Dales." *Phil. Mag.*
  40(269):421-427. DOI:10.1080/14786447008640422. The founding 19th-century papers on surface
  networks (critical points + connecting slope/course lines) — the historical root cited for
  thalweg/ridge lines as topological structure (task 028) and again as the classical precedent for
  Morse-Smale separatrices (task #108). Content confirmed only via the secondary source Pike, Evans &
  Hengl 2009 (dossier note: primary texts not read in full). **[from project docs only]**
- **Pfaltz, J.L. (1976).** "Surface Networks." *Geographical Analysis* 8(1):77-93.
  DOI:10.1111/j.1538-4632.1976.tb00530.x. **[from project docs only]**
- **Werner, C. (1988).** "Formal Analysis of Ridge and Channel Patterns in Maturely Eroded Terrain."
  *Annals of the Association of American Geographers* 78(2):253-270. DOI:10.1111/j.1467-8306.1988.
  tb00206.x (dossier corrects a wrong DOI suffix ...tb00205.x sometimes seen elsewhere). **[from
  project docs only]**
- **Edelsbrunner, H., Harer, J. & Zomorodian, A. (2003).** "Hierarchical Morse-Smale Complexes for
  Piecewise Linear 2-Manifolds." *Discrete & Computational Geometry* 30(1):87-107. — and **Bremer,
  P.-T. et al. (2004).** Simplification/hierarchy of Morse-Smale complexes by persistence — the
  `ALGO_WIKI.md` "ADOPTED-ADAPTED" entry for `persistentNetwork` in `src/geomorph/thalweg.{h,cpp}`:
  thalwegs = descending separatrices saddle-to-pit, simplified by persistence-pair cancellation.
  Leadline's measured adaptation (task #108): per-arc filters (terminal persistence, arc span) do NOT
  collapse spurious counts; the working primitive is "one main-stem arc (deepest col to pit) per
  significant merge-tree branch" — this modification is the project's own, driven by measurement, not
  from the papers. **[from project docs only — exact venue for the Bremer et al. 2004 paper not
  recorded in project docs beyond "et al. 2004", verify before external citation]**
- **Carr, H., Snoeyink, J. & Axen, U. (2003).** "Computing Contour Trees in All Dimensions."
  *Computational Geometry* 24(2):75-94. Sweep-by-value + union-find construction of the merge tree of
  level-set components, defined directly on simplicial complexes (TIN-native, O(n log n) +
  union-find) — the core algorithm behind task #113's "flooding" reformulation of channel/bank/pit
  classification (deeps/shallows sweep -> merge tree -> persistence-pruned basins/crests). **[from
  project docs only]**
- **Edelsbrunner, H., Letscher, D. & Zomorodian, A. (2002).** "Topological Persistence and
  Simplification." *Discrete & Computational Geometry* 28:511-533. Defines persistence as a principled
  (non-epsilon) noise threshold: a component that merges into a larger one almost immediately after
  birth is noise. **[from project docs only]**
- **Cohen-Steiner, D., Edelsbrunner, H. & Harer, J. (2007).** "Stability of Persistence Diagrams."
  *Discrete & Computational Geometry* 37:103-120. Stability-under-perturbation result that makes the
  persistence threshold a principled knob rather than epsilon-tuning — cited explicitly for this
  reason in task #113. **[from project docs only]**
- **Vincent, L. & Soille, P. (1991).** "Watersheds in Digital Spaces: An Efficient Algorithm Based on
  Immersion Simulations." *IEEE TPAMI* 13(6):583-598. Watershed-by-immersion family — graph-
  generalizable flooding pedigree cited in task #113. **[from project docs only]**
- **Najman, L. & Schmitt, M. (1996).** "Geodesic Saliency of Watershed Contours and Hierarchical
  Segmentation." *IEEE TPAMI* 18(12):1163-1173. Hierarchical merging by saliency/dynamics — same
  flooding-pedigree citation group. **[from project docs only]**
- **Agarwal, P.K., Arge, L., Danner, A. & Holland-Minkley, B. (2004).** "Flooding Triangulated
  Terrain." *Proc. 11th Int. Symp. Spatial Data Handling (SDH 2004)*. Domain-adjacent TIN precedent
  for flooding directly on a triangulated terrain. **[from project docs only]**
- **Kleinhans, M.G. et al.** *SoCG 2017* — braided-channel networks via a quasi-Morse-Smale complex.
  **[from project docs only — full citation (title, exact author list) not recorded in project docs
  beyond "Kleinhans et al., SoCG 2017", treat as search-snippet level and verify before external
  citation]**
- **Ophelders, T. et al.** *SoCG 2025* — a documented low-relief caveat for the quasi-MS-complex
  approach, cited in task #113 as a known limitation to watch for. **[from project docs only — same
  caveat as above: exact title not recorded]**
- **The Topology ToolKit (TTK).** BSD-licensed reference implementation, arXiv:1805.09110 — cited in
  task #113 as an "existence proof" per the project's clean-room policy (implement from the papers,
  use the existence of a working implementation only as evidence the method is real and tractable, not
  as a source to read/copy code from). **[from project docs only]**
- **Lindsay, J.B. & Seibert, J. (2012/2013).** "Measuring the Significance of a Divide Using the
  Divide Angle Statistic." *International Journal of Geographical Information Science*
  27(7):1453-1468. DOI:10.1080/13658816.2012.705289. Cited in the dossier's thalweg/ridge public-
  sources section alongside the Morse-Smale/surface-networks family. **[from project docs only]**
- **Hormann, K. (1969).** "Geomorphologische Kartenanalyse..." *Zeitschrift fur Geomorphologie* 13:
  75-98. German-language original, no accessible text; content confirmed only secondarily via Pike,
  Evans & Hengl 2009. Note: this is Karl Hormann, NOT Kai Hormann (the C1-terrain-reconstruction
  author in the correspondence cluster, unrelated person despite the shared surname). **[explicit
  uncertain flag carried over from the dossier — do not treat as independently verified]**

## Where this feeds the project

`src/geomorph/slope.{h,cpp}` (024), `src/geomorph/flow.{h,cpp}` (026), flow accumulation (027/081),
`src/geomorph/carve.{h,cpp}` (029), bank/pit (042), `src/geomorph/merge_tree.{h,cpp}` +
`persistentNetwork` in `src/geomorph/thalweg.{h,cpp}` (#108/#113, work in progress as of this
compilation). `ALGO_WIKI.md` carries the project's OWN verdicts (PRODUCTION / ADOPTED-ADAPTED /
REJECTED / CROSS-CHECK-ONLY) for each family above — read that file for current status, this digest
only backs the citations.
