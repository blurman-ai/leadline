# Local 4th-order relaxation, overlapping Schwarz, natural BCs, and monotone QP on TIN/CDT — digest

Compiled 2026-12-15 (backlog task `#214`). Covers the four literature tracks required to design
in-loop local relaxation for Leadline's BRIEF §1.1 surface model (`insert -> local Lawson repair ->
local relax`): (A) local/iterative 4th-order solvers on irregular TIN/CDT, (B) overlapping Schwarz
domain decomposition and box-constrained QP solvers under greedy insertion, (C) contour slope
targets and natural boundary conditions without fake rings around isolated soundings, and
(D) monotone / shape-preserving local relaxation.

**REFERENCE ONLY — not ground truth.** Every external citation carries its honest provenance flag
per `docs/refs/README.md` (`[verified from document]` / `[search-snippet only]` /
`[from project docs only]`). All newly surveyed papers in this pass were verified via web search
summaries/metadata only (`[search-snippet only]`); verify page numbers and exact equations from
primary PDFs before external publication.

---

## A. Local and iterative 4th-order solvers on irregular TIN/CDT

- **Briggs, I. C. (1974).** "Machine contouring using minimum curvature." *Geophysics* 39(1):39–48.
  DOI:10.1190/1.1440410. Foundational finite-difference biharmonic (`\Delta^2 z = 0`) minimum-curvature
  gridding and iterative relaxation for geophysical contouring; motivates 4th-order smoothness while
  exposing unconstrained biharmonic overshoot in sparse regions. `[search-snippet only]`
- **Smith, W. H. F. & Wessel, P. (1990).** "Gridding with continuous curvature splines in tension."
  *Geophysics* 55(3):293–305. DOI:10.1190/1.1442837. Introduces tensioned biharmonic interpolation
  `(1 - T)\Delta^2 z - T \Delta z = 0` (equivalently `L_t^2 \Delta^2 z - \Delta z = 0` with physical
  tension length `L_t`) to suppress extraneous inflection points and overshoot rings of pure minimum
  curvature while preserving slope continuation. Already used globally in `src/interpolate/tension_surface.cpp`;
  taking `L_t(x)` as a spatially varying field (`#204`/`#213`) interpolates smoothly between 4th-order
  slope transfer (`L_t > 0`) and 2nd-order maximum-principle harmonic interpolation (`L_t -> 0`).
  `[search-snippet only]`
- **Floater, M. S. (2003).** "Mean value coordinates." *Computer Aided Geometric Design* 20(1):19–27.
  DOI:10.1016/S0167-8396(03)00002-5. Defines strictly positive, linear-precise 1-ring weights
  `w_{ij} = (\tan(\alpha_{j-1}/2) + \tan(\alpha_j/2)) / \|p_i - p_j\|` for arbitrary planar star-shaped
  polygons. Adopted in `#203` for `LocalRelaxer`'s 2nd-order elastic; guarantees discrete maximum
  principle and exact affine-plane reproduction, but is inherently asymmetric (`w_{ij} \neq w_{ji}`)
  and 2nd-order (cannot carry slope across wide strips). `[search-snippet only]`
- **Botsch, M. & Kobbelt, L. (2004).** "An Intuitive Framework for Real-Time Freeform Modeling."
  *ACM Transactions on Graphics* (SIGGRAPH 2004) 23(3):630–634. DOI:10.1145/1186562.1015772.
  Formulates interactive k-harmonic (`\Delta^k z = 0`, `k = 1, 2`) surface fairing on irregular
  triangle meshes using sparse Cholesky factorization of the squared discrete Laplacian on local
  editing regions with fixed boundary rings. Demonstrates that direct/Cholesky solves on local patches
  of a few hundred vertices run in sub-millisecond time, avoiding the `O(h^{-4})` stiffness stall of
  explicit Jacobi/Gauss-Seidel. `[search-snippet only]`
- **Jacobson, A., Tosun, E., Sorkine, O. & Zorin, D. (2010).** "Mixed Finite Elements for Variational
  Surface Modeling." *Computer Graphics Forum* (SGP 2010) 29(5):1565–1574.
  DOI:10.1111/j.1467-8659.2010.01759.x. Recasts biharmonic energy minimization
  `\frac{1}{2}\int_\Omega (\Delta z)^2 dA` on `C^0` P1 triangle meshes via an auxiliary curvature
  variable `v = \Delta z` and Green's identity. With a lumped mass matrix `M`, `v = M^{-1} L z`
  eliminates algebraically into a single symmetric positive semi-definite 1-DOF-per-vertex system
  `L^T M^{-1} L` while naturally exposing boundary normal-derivative terms
  `\int_{\partial\Omega} \lambda \frac{\partial z}{\partial n} ds`. Directly compatible with Leadline's
  `C^0` P1 CDT without requiring `C^1` macro-elements (Argyris/Clough-Tocher). `[search-snippet only]`
- **Bobenko, A. I. & Springborn, B. A. (2007).** "A Discrete Laplace-Beltrami Operator for Simplicial
  Surfaces." *Discrete & Computational Geometry* 38(4):740–756. DOI:10.1007/s00454-007-9006-1
  (arXiv:math/0503219). Proves that the cotangent Laplacian on an intrinsic Delaunay triangulation has
  strictly non-negative edge weights (`\alpha + \beta \le \pi`), guaranteeing a discrete maximum
  principle. **2D planar CDT corollary for Leadline:** in a planar Euclidean CDT where Lawson flips are
  maintained on all unconstrained edges, *every* unconstrained interior edge already satisfies
  `\alpha + \beta \le \pi \implies w_{ij}^{\text{cot}} \ge 0`; negative cotangent weights can only occur
  on constrained edges (pinned chart contours/walls) or one-sided obtuse triangles bordering a barrier.
  `[search-snippet only]`
- **Sharp, N., Soliman, Y. & Crane, K. (2019).** "Navigating Intrinsic Triangulations." *ACM Transactions
  on Graphics* (SIGGRAPH 2019) 38(4):Article 55. DOI:10.1145/3306346.3322979. Practical data structures
  (signpost/integer-coordinate intrinsic triangulations) for computing intrinsic Delaunay Laplacians on
  poor-quality meshes without moving input vertices. Audited for Leadline: unnecessary for interior
  unconstrained water edges (already Euclidean Delaunay in `LiveCdt`) and inadmissible across hard
  hydrographic barriers (walls/coastlines). `[search-snippet only]`
- **Stein, O., Grinspun, E., Wardetzky, M. & Jacobson, A. (2018).** "Natural Boundary Conditions for
  Smoothing in Geometry Processing." *ACM Transactions on Graphics* 37(2):Article 23.
  DOI:10.1145/3186564. Shows that squaring the discrete Laplacian (`\int (\Delta z)^2 dA`) implicitly
  enforces artificial zero-Neumann boundary conditions at free boundaries, bending isolines to hit
  domain boundaries perpendicularly. Minimizing the squared Frobenius norm of the Hessian
  `\int \|\operatorname{Hess}(z)\|_F^2 dA` yields natural free-boundary conditions without boundary
  warping. Audited for Leadline: directly explains isoline warping at chart edges/walls; full mixed-FEM
  Hessian triples per-vertex DOFs (heavy for per-insertion inner loop), so use its lesson selectively
  (never impose artificial zero-Neumann/contour-slope penalties on wall/outer boundaries).
  `[search-snippet only]`

---

## B. Overlapping Schwarz domain decomposition and local box-constrained QP solvers

- **Toselli, A. & Widlund, O. (2005).** *Domain Decomposition Methods — Algorithms and Theory.*
  Springer Series in Computational Mathematics, Vol. 34. ISBN 978-3-540-20696-5.
  DOI:10.1007/b137868. Authoritative theory of overlapping Schwarz methods. For 2nd-order elliptic PDEs,
  two-level overlapping Schwarz achieves condition number `\kappa \le C(1 + H/\delta)` independent of
  fine mesh size `h`; without a coarse space (one-level Schwarz), convergence degrades as `O(1/(H\delta))`
  because low-frequency errors propagate only one subdomain width per sweep. `[search-snippet only]`
- **Zhang, X. (1996).** "Two-Level Schwarz Methods for the Biharmonic Problem Discretized by Conforming
  `C^1` Elements." *SIAM Journal on Numerical Analysis* 33(2):555–570. DOI:10.1137/0733029. And
  **Brenner, S. C. (1996).** "A two-level additive Schwarz preconditioner for nonconforming plate
  elements." *Numerische Mathematik* 72(4):419–447. DOI:10.1007/s002110050176. Establish that for
  4th-order biharmonic problems, overlapping Schwarz requires (i) sufficient overlap `\delta` (condition
  number scales more steeply with `H/\delta`, up to `(H/\delta)^3`–`(H/\delta)^4` depending on element
  and interface coupling) and (ii) coarse-space propagation to transmit low-frequency bending modes
  across wide domains. **Leadline consequence:** a fixed small ball (`R = 250 m`) on a refined mesh
  cannot propagate slope across a 3.7 km strip, whereas a **topological k-ring / strip-scaled ball**
  during **coarse-to-fine greedy insertion** acts as a natural cascadic coarse-to-fine Schwarz hierarchy
  (early insertions span the entire strip on a coarse mesh with `< 80` nodes; later fine insertions
  refine locally against an already-bent exterior). `[search-snippet only]`
- **Cryer, C. W. (1971).** "The Solution of a Quadratic Programming Problem Using Systematic
  Overrelaxation." *SIAM Journal on Control* 9(3):385–392. DOI:10.1137/0309028. Classic Projected SOR
  (PSOR / projected Gauss-Seidel) for SPD box-constrained quadratic programs. Guaranteed convergence for
  any SPD matrix, trivial to implement, zero extra memory — but convergence rate degrades as
  `O(\kappa) \sim O((R/h)^4)` on 4th-order biharmonic patches, making it slow on balls with `R/h > 4`.
  `[search-snippet only]`
- **Moré, J. J. & Toraldo, G. (1991).** "On the Solution of Large Quadratic Programming Problems with
  Bound Constraints." *SIAM Journal on Optimization* 1(1):93–113. DOI:10.1137/0801008. Gradient
  Projection Conjugate Gradient (GPCG): alternates Cauchy projected-gradient steps (to identify the active
  face) with conjugate gradient on the inactive free subspace. Well suited to sparse SPD QPs with box
  constraints `[lo_i, hi_i]`. `[search-snippet only]`
- **Hintermüller, M., Ito, K. & Kunisch, K. (2002).** "The Primal-Dual Active Set Strategy as a
  Semismooth Newton Method." *SIAM Journal on Optimization* 13(3):865–888.
  DOI:10.1137/S1052623401383558. Proves that the Primal-Dual Active Set (PDAS) algorithm for box-constrained
  elliptic obstacle/QP problems is locally superlinearly convergent (semismooth Newton) and typically
  converges in **3–6 active-set iterations**, each requiring one unconstrained SPD linear solve on the
  inactive set (via small dense Cholesky or Jacobi-PCG for `|I| \le 150`). Unlike post-hoc clamping
  (which destroys smoothness and caused 4.5M clamp oscillations in `#201`/`#203`), PDAS solves the exact
  variational KKT obstacle problem. `[search-snippet only]`

---

## C. Contour slope targets and natural BCs without fake rings around isolated soundings

- **Fritsch, F. N. & Carlson, R. E. (1980).** "Monotone Piecewise Cubic Interpolation." *SIAM Journal on
  Numerical Analysis* 17(2):238–246. DOI:10.1137/0717021. Necessary and sufficient slope-limiting
  conditions for a Hermite cubic to remain monotone on an interval. Already used in `tension_surface.cpp`
  (`fcNormalWeight`) to bound target normal slopes `g_v` at original contour vertices; in `LocalRelaxer`,
  incorporating `g_v` via a symmetric quadratic edge-slope penalty `\frac{1}{2}\gamma_{vj}(z_j - z_v - g_v \cdot (p_j - p_v))^2`
  preserves SPD structure while realizing BRIEF §1.1's contour slope-target control without auxiliary DOFs.
  `[search-snippet only]`
- **Stein, O. et al. (2018)** (see §A) and **Jacobson, A. et al. (2010)** (see §A): motivate separating
  three chart boundary classes in `LocalRelaxer`:
  1. *Smooth original contour vertices:* pinned Dirichlet `z_v`, active contour-slope target `g_v`
     (released to a `C^0` Navier hinge `u_v = 0, \gamma = 0` at source contour breaks per BRIEF §0.1).
  2. *Walls / coastlines / chart outer boundary:* barrier-guarded (no cross-barrier edges), no artificial
     normal-slope or zero-Neumann clamping.
  3. *Isolated `SOUNDG` pins (`z \approx L`):* pinned Dirichlet `z_s`, **zero** biharmonic tension length
     `L_t \to 0` within the sounding's local data spacing `R_s` (`#204` mechanism, grounded in Smith &
     Wessel 1990 + Ciarlet & Raviart 1973) so the biharmonic `r^2 \ln r` ringing lobe is replaced locally
     by a monotone harmonic cone that cannot spawn closed `level_mark` rings (`#207`).

---

## D. Monotone / shape-preserving local relaxation

- **Ciarlet, P. G. & Raviart, P.-A. (1973).** "Maximum Principle and Uniform Convergence for the Finite
  Element Method." *Computer Methods in Applied Mechanics and Engineering* 2(1):17–31.
  DOI:10.1016/0045-7825(73)90019-4. Proves that P1 finite elements for 2nd-order elliptic equations satisfy
  the discrete maximum principle (no spurious interior extrema / fake rings) when the stiffness matrix is
  an M-matrix (non-positive off-diagonals `w_{ij} \ge 0`, guaranteed on Delaunay interior edges). Provides
  the rigorous foundation for combining a non-negative 2nd-order tension term with localized `L_t(x) -> 0`
  near flat soundings. `[search-snippet only]`
- **Jacobson, A., Baran, I., Popović, J. & Sorkine, O. (2011).** "Bounded Biharmonic Weights for
  Real-Time Deformation." *ACM Transactions on Graphics* (SIGGRAPH 2011) 30(4):Article 78.
  DOI:10.1145/2010324.1964973. Minimizes the biharmonic energy `\frac{1}{2} z^T Q z` subject to pointwise
  box constraints (`0 \le w \le 1`) via active-set quadratic programming. Directly transferable to
  Leadline: minimizing tensioned biharmonic energy subject to chart-bracket + P1-deviation box bounds
  `lo_i \le z_i \le hi_i` (`#212`) yields `C^1`-smooth obstacle contact instead of post-clamp kinks.
  `[search-snippet only]`
- **Oberman, A. M. (2005).** "A convergent difference scheme for the infinity Laplacian: construction of
  absolutely minimizing Lipschitz extensions." *Mathematics of Computation* 74(251):1217–1230.
  DOI:10.1090/S0025-5718-04-01688-6. Monotone, local, maximum-principle-preserving PDE solver (AMLE,
  already wired as opt-in post-pass in `#210`). Audited for `LocalRelaxer`: strictly prevents overshoot
  rings, but is 2nd-order/Lipschitz-minimal and cannot carry contour slopes across wide strips (tends to
  form conical tents around isolated soundings); useful only as a localized post-filter or bound, never
  as the primary slope-carrying elastic. `[search-snippet only]`

## E. Extrema the data do not have, after the solve (#267)

- **Jacobson, Weinkauf & Sorkine 2012**, "Smooth Shape-Aware Functions with Controlled Extrema", *Comput. Graph. Forum* 31(5). A fourth-order energy makes local extrema away from the data. They first solve
  for a harmonic representative, which has none, and let the smooth function have extrema only where that one has them. `[read in PDF]`
- **Zalesak 1979**, *J. Comput. Phys.* 31:335-362; algebraic form by **Kuzmin**. Flux-corrected transport: a monotone low-order solution plus as much of the high-order correction as makes no new extremum. `[Kuzmin read in PDF]`
- **Ciarlet & Raviart 1973**. The discrete harmonic function obeys the maximum principle when the off-diagonal weights are not negative; our cotangent weights are clamped positive.
- **Jacobson, Baran, Popovic & Sorkine 2011**, *ACM Trans. Graph.* 30(4). Bounded biharmonic weights: the least bending energy with every value in an interval. `[abstract only]`
- **Dostal & Schoberl 2005**, *Comput. Optim. Appl.* 30:23-43. Conjugate gradients with projections for a quadratic function under bounds; ends after finitely many steps. `[abstract only]`
- Ours: the extremum is defined by charted vertices. Since #280 it is cut at its rim and the spline is solved again under the rim (`src/interpolate/extremum_limiter.h`, `src/interpolate/bounded_quadratic.h`); the mix with the harmonic function
  of #267 left soundings in narrow pits.

---

## Where this feeds the project

- `backlog/glm/214/LEDGER.md` — full method audit and comparison table against Leadline's real data
  constraints (40–100k nodes, 100 m–15 km strips, immutable contours/soundings/walls).
- `src/interpolate/extremum_limiter.*` — section E.
- `backlog/new/216_local_biharmonic_qp_relaxer.md` — concrete implementation recipe for `#216`
  (adaptive k-ring / strip-scaled local ball, mixed-FEM tensioned biharmonic QP with non-negative
  cotangent weights, PDAS + PCG solver, localized `L_t(x)` near flat soundings, contour slope targets).
