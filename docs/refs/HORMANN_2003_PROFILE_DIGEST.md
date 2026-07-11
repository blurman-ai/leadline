# Hormann-Spinello-Schröder 2003 — shortest-distance contour profiles (091 spike source)

Compiled 2026-07-11 from the FULL paper (local copy:
`data/refs/Hormann-Spinello-Schroeder-2003_C1-terrain-from-sparse-contours_VMV.pdf`, fetched from
the author's public page). **[verified from document — read end to end this session]**
Citation: Hormann, K., Spinello, S. & Schröder, P. "C1-Continuous Terrain Reconstruction from
Sparse Contours." *Proc. VMV 2003*, pp. 289-297.
**REFERENCE ONLY — not ground truth; the leadline verdict lives in docs/ALGO_WIKI.md.**

## Problem setting (their assumptions — read before reusing formulas)

Nested, non-crossing, CLOSED C1 contours c_i with heights h_i partition the plane into regions Ω.
NO point soundings exist in their model — contours are the only data. Region cases: standard
(exterior/interior boundaries at different heights), surface branching (k>1 interior boundaries →
saddles), summit/pit (no interior boundary), circular summit/pit (equal heights both sides).

## Core formulas (as implemented in leadline's 091 spike replay)

- Distances (eq. 3): d_i(p) = min over q∈c_i of |p−q| — EUCLIDEAN shortest distance to each
  bounding contour (the gradient path Γ is approximated by the piecewise-linear (p1, p, p2) through
  the closest points; the segment [p, p_i] is orthogonal to c_i).
- LINEAR height (eq. 2): h(p) = (h2·d1 + d2·h1)/(d1 + d2). C1 everywhere except the medial axes of
  the c_i, where it is C0 — the authors treat those creases as a FEATURE (ridge/valley lines).
  Known prior users of eq. 2 cited by the paper: [21, 32, 23]. Weakness: only C0 ACROSS contours
  ("contours clearly recognizable" in renders).
- HERMITE height (eq. 4): monotone rational scheme of Gregory & Delbourgo (their ref [19]) —
  with slopes s1, s2 at the contours: t_i = s_i(d1+d2)/(h2−h1), u1 = d1 + t1·d2, u2 = d2 + t2·d1,
  h = (h2·d1·u1 + u2·d2·h1)/(d1·u1 + u2·d2). Monotone → h stays INSIDE [h1, h2] (bracket by
  construction; plain cubics violate it, which is why they rejected cubics).
- Contour slopes (eq. 5): at contour c with next rungs below/above: s̄ = (h2⁺ − h1⁻)/(d2⁺ + d1⁻) —
  weighted average of the one-sided linear slopes ŝ1⁺ = (h2−h1)/d2, ŝ2⁻; one-sided fallback at
  ladder ends (outermost contour, summit/pit). C1 across a contour ⇔ equal slopes both sides.
- Summits/pits: h = h1 + s·d1 (resp. h2 − s·d2), s a free constant (they use 1) — i.e. the model
  has NO intrinsic headroom bound; leadline's chart-bracket semantics must own that.
- Interior slope FIELDS s_i(p): closest-point assignment is discontinuous at medial axes ("crack"),
  so the paper solves Laplace Δs_i = 0 with boundary values s̄/ŝ (their Fig. 7). NOTE: the Laplace
  step exists for C0-crack cosmetics at medial axes, not strip-interior accuracy — leadline's 091
  replay used closest-point assignment and measured accuracy only.

## Discretization (their §4 — relevant to a future production sampler)

Contours resampled uniformly via cubic B-splines (centripetal parameterization); CDT by Shewchuk's
triangle WITH Steiner points; the DISCRETIZED MEDIAL AXIS of each contour (Voronoi edges whose dual
Delaunay edges do not connect consecutive samples — their ref [3]) is clipped to the neighbouring
regions and added as CDT constraints so ridge/valley creases land on mesh edges. Distances by a
Dijkstra-like propagation with local closest-point refinement; slopes by a sparse SPD Laplace solve
(preconditioned CG). Scale: up to ~10^5 contour points / ~10^6 triangles in seconds (2003 hardware).

## What leadline implements vs skips (091 spike, tools/upscale_lab.cpp)

Implemented: eq. 2 (horm-lin), eq. 4+5 with closest-point slopes (horm-C1), strips bounded by two
ladder rungs only (datum/headroom strips skipped and counted). Skipped: Laplace slope fields,
medial-axis CDT constraints, summit/pit reconstruction (case-2/042 territory in leadline), B-spline
resampling. Soundings are OUTSIDE the paper's model entirely — see the ALGO_WIKI verdict for why
that decides the production shape.
