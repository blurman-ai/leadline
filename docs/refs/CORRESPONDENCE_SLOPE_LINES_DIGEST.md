# Contour correspondence + slope lines / surface-from-contours — digest

Compiled 2026-07-10. Covers the classic "reconstruct a surface between two adjacent contours"
literature (task 092 correspondence, task 091 Hormann spike, task 090 error-driven insertion). All
citations below were adversarially verified in a prior deep-research pass and already recorded, with
full DOIs, in `backlog/citation_decisions.md` (2026-06-27) and `DECISIONS.md` (2026-06-27 entry
"Citations approved for 7 clean-room stop-points"); this digest just consolidates them into one
citable file per task 121's mandate. **REFERENCE ONLY — not ground truth.**

## A. Contour-to-contour correspondence (which vertex on level L matches which vertex on level L+1)

- **Christiansen, H.N. & Sederberg, T.W. (1978).** "Conversion of Complex Contour Line Definitions
  into Polygonal Element Mosaics." *SIGGRAPH '78 Proceedings*, *ACM Computer Graphics* 12(3):187-192.
  DOI:10.1145/800248.807388. Nearest-point correspondence heuristic between vertices of adjacent
  contour levels — the simpler of the two correspondence rules leadline surveyed for task 092.
  **[from project docs only — already adversarially verified per `backlog/citation_decisions.md`]**
- **Fuchs, H., Kedem, Z.M. & Uselton, S.P. (1977).** "Optimal Surface Reconstruction from Planar
  Contours." *Communications of the ACM* 20(10):693-702. DOI:10.1145/359842.359846. Optimal /
  minimum-cost correspondence via a toroidal graph search between two contour levels — the "solid"
  alternative correspondence rule for task 092. **[from project docs only]**
- **Keppel, E. (1975).** "Approximating Complex Surfaces by Triangulation of Contour Lines." *IBM J.
  Research and Development* 19(1):2-11. Founding prior for both Fuchs-Kedem-Uselton and
  Christiansen-Sederberg — earliest cited work on triangulating between contour levels. **[from
  project docs only]**
- **Gale, D. & Shapley, L.S. (1962).** "College Admissions and the Stability of Marriage." *American
  Mathematical Monthly* 69(1):9-15. DOI:10.2307/2312726. Stable-matching (deferred acceptance)
  algorithm — leadline cites this for the "mutual-nearest-neighbor = stable matching" correspondence
  rule considered for task 092 (a point on level L and a point on level L+1 that are each other's
  nearest neighbor form a stable pairing). **[from project docs only]**

## B. Slope lines / steepest path between two contour levels

- **Hormann, K., Spinello, S. & Schroeder, P. (2003).** "C1-Continuous Terrain Reconstruction from
  Sparse Contours." *Proc. Vision, Modeling, and Visualization (VMV) 2003*, pp.289-297. Reconstructs
  a C1 surface from sparse contours by building slope-line profiles between adjacent levels; task 091
  is a spike explicitly built to test this method against naive P1 on leadline's sparse-contour
  fixtures, with a kill-criterion before promoting it to a feature. Public author PDF (Caltech
  multires library) — re-implementable clean-room per the task file. **[from project docs only —
  exact page range as recorded in task 091; not independently re-fetched this session]**
- **Ardiansyah & Yokoyama, N. (2002).** "DEM Generation Method from Contour Lines Based on the
  Steepest Slope Segment Chain." *ISPRS Journal of Photogrammetry and Remote Sensing* 57(1):86-101.
  DOI:10.1016/S0924-2716(02)00117-X. "SSSC" (steepest-slope segment chain) — a raster-DEM method for
  the same problem (slope line between contours); leadline cites it as lineage only, explicitly
  **does not implement** it (its C2/raster assumptions do not transfer to sparse TIN input). **[from
  project docs only]**
- **Dakowicz, M. & Gold, C.M. (2003).** "Extracting Meaningful Slopes from Terrain Contours." *IJCGA*
  13(4):339-357. DOI:10.1142/S0218195903001220. Voronoi/medial-axis angle criterion for slope-line
  direction — shared citation with the skeleton cluster (see
  CONTOUR_SKELETON_MEDIAL_AXIS_DIGEST.md); ties task 092's slope-line work back to the 083 skeleton
  machinery. **[from project docs only]**

## C. Related — error-driven insertion placement (task 090, not a correspondence method per se)

- **Rippa, S. (1992).** "Long and Thin Triangles Can Be Good for Linear Interpolation." *SIAM J.
  Numerical Analysis* 29(1):257-270. Cited for the general principle of error-indicator-driven
  adaptive placement (equidistribution of interpolation deviation) underlying task 090's "insert
  where P1 departs most from the gradient-interpolated surface" rule. Also foundational for the DDT
  ABN criterion — see `docs/refs/DDT` material in TIN_INTERPOLATION_SMOOTHNESS_DIGEST.md. **[from
  project docs only]**
- **Wardetzky, M., Bergou, M., Harmon, D., Zorin, D. & Grinspun, E. (2007).** "Discrete Quadratic
  Curvature Energies." *Computer Aided Geometric Design* 24(8-9):499-518. Hinge-angle-squared
  (theta^2) discrete bending energy — one of three candidate PENALTY terms surveyed for task 090's
  error-driven placement scoring (alongside Meyer-Desbrun-Schroder-Barr 2003 |H|/cotan-Laplacian, and
  Hildebrandt & Polthier 2007 deviation-bounded fairing). **[from project docs only — DOI not
  recorded in project docs]**
- **Hildebrandt, K. & Polthier, K. (2007).** Deviation-bounded discrete fairing energy — cited in
  task 090 as approximating the project's own "bracket" invariant (a synthetic isobath must not leave
  the interval between its two bounding source contours) in energy-minimization terms. **[from
  project docs only — exact venue/title not recorded in project docs, treat as search-snippet-level
  and verify before external citation]**

## Where this feeds the project

`backlog/wip/092_contour_correspondence_and_slope_lines.md` (correspondence + slope-line skeleton,
feeds hLocal-v2 bandwidth for the anisotropic MLS estimator per `docs/HANDOFF_GEOMORPH.md`);
`backlog/new/091_hormann_c1_slope_line_spike.md` (spike, kill-criterion gated); `backlog/new/
090_morphing_penalty_terms_visual_ablation.md` (error-driven Steiner placement). `ALGO_WIKI.md` entry
"Contour correspondence + slope-line profiles (case-1 replacement)" carries the project's own verdict
(PLANNED-running as of 2026-07-10) — read that for status, this file only backs the citations.
