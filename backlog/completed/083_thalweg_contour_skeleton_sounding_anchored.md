# 083 — Thalweg by contour skeleton (medial axis) + sounding-anchor: PRIMARY method

- Status: completed (backlog hygiene close 2026-12-09; delivered scaffold, remainder superseded)
- Stage: 4 (geomorphology — headline; core review)
- Module: GEOMORPH / INTERPOLATE
- Complexity: hard
- Depends on: CDT/Delaunay (exists), contour_loop, 042 (shoal-bias — mirror)
- Debugged via: 085 (debug-draw probe) — parts B/C/D on PAUSE until probe tool
  so can see inserted points / skeleton axis / bottom bend, not guess from final surface
- Related/changes priority: 028/026/027/081 (flow-accumulation — wrong tool for sparse-contour input)
- Blocks: honest closure of flat pockets (041/040), asymmetric channels
- Progress (2026-07-02): **(A) medial-axis skeleton committed** (`a3e4333`: `src/geomorph/skeleton.cpp` +
  5 tests + `z_thalweg` viewer layer). (B)/(C)/(D) open — were paused on #085, now **unblocked** (#085 done).

## Context (read first — DECISIONS 2026-06-23, JOURNEY §54)
Thalweg for CONTOUR input is built NOT from flow-accumulation / surface curvature (tradition of dense
rasters; degrades on sparse contours — §50/§51), but from the **skeleton / Voronoi medial axis of contours**
(Thibault-Gold 2000). The skeleton works from contour shape, works in flat pockets (which vertex insertion
040 does not handle), gives height at constant-slope between contours.
TWO subtleties (found by author, confirmed by literature):
1. **Skeleton = SYMMETRIC prior.** The real thalweg is pushed to the DEEP bank (asymmetry; point bar / shoal
   on the inside). Medial axis is only the centre.
2. **A sounding in the corridor overrides both position AND depth.** Deeper than axis → thalweg moves there,
   dives to it (depth may be BELOW both contours — bracket for MEASURED deep is not applied). Shallower → point bar,
   thalweg on the other half.

## Bed-laying recipe — 4 steps (lit. research 2026-06-23, JOURNEY §61)
Confirmed by measurement (`tools/channel_probe.cpp`): the channel is NOT fixed by edge-swap (084) — the channel
floor is not a TIN vertex, swapping only rearranges bank-rim vertices, cannot invent a trough. Only INSERTING
a bed vertex fixes it:
1. **WHERE (plan):** medial axis / Voronoi skeleton between a pair of contours — our Delaunay is available. *Thibault-Gold
   2000; Aumann-Ebner-Tang 1991.*
2. **DEPTH without sounding:** height of skeleton point above contour = `empty-Delaunay-circle radius × local slope`
   (Blum MAT; "all slopes equal → radius ∝ height"). Radius = distance to nearest contour, free from
   Delaunay. Stays IN BRACKET. Sign by feature (042). *Thibault-Gold 2000; Dakowicz-Gold ISPRS.*
3. **OVERRIDE by sounding:** deepest visible sounding in corridor → thalweg moves to it, depth from it (deep-bias).
4. **INSERTION (surface dives):** axis → constrained break-edges with monotonic descent along the channel;
   insertion makes bridging diagonals non-Delaunay → they leave on their own (convergence 083/084). *Hutchinson 1989 ANUDEM drainage
   enforcement; constrained-TIN compound.*
Raster methods (Thommeret 2010; Orlandini D8-LTD; Passalacqua GeoNet) — for DTM-input by flow, NOT contour-based
(DECISIONS: do not use filling/raster on contours). Steps 1–4 = (A)–(D) below.

## What to do (cut into sub-commits)
**Goal: thalweg/ridge = (contour skeleton as axis prior) + (sounding-anchor, deep-bias, asymmetric).**
- **(A) Medial axis from our Delaunay.** CDT is already built. Corridor skeleton between contours = Voronoi
  edges (Delaunay dual) connecting points from DIFFERENT contour segments / separating points of the SAME
  contour (Thibault-Gold). Extract axis candidates from TIN faces between contour pairs. TIN-native, no raster.
- **(B) Height along axis without soundings: constant-slope. CONCRETE FORMULA (Blum MAT, Thibault-Gold; lit.
  research 2026-06-23, JOURNEY §61).** Skeleton point = centre of empty (Delaunay) circle tangent to contours;
  its **radius r = distance to nearest contour — FREE from our Delaunay**. Under equal-slope assumption s,
  depth = `L_contour ± r·s` (Blum: height = function of boundary distance; "all slopes identical →
  radius ∝ height"). Between DIFFERENT levels L1,L2 — linear interpolation by distance (as before). Between
  two branches of the SAME level (pocket) — `±r·s` from level, sign from 042 (TPI: pit→thalweg down, bank→ridge
  up). **Depth STAYS IN BRACKET** (between L and L+Δ) — this is "bed without sounding", bracket-safe. Slope s
  taken as local (per-face slope, available) or mean between contours. This eliminates the previous vagueness
  "slightly deeper" — the quantity is now defined by MAT radius.
- **(C) Sounding-anchor (deep-bias) — MIRROR of shoal-bias 042.** Sister of `shoalVisible` → `deepVisible`:
  find the DEEPEST visible sounding in the corridor. If deeper than constant-slope estimate → move thalweg TO
  it (asymmetry) and take depth FROM it (can be below contours — bracket for measured deep is lifted). Shallow
  sounding → point bar, push axis AWAY from it. No sounding → pure skeleton+constant-slope (naive prior).
- **(D) Insertion as constrained break-edges + carving** (reuse 029 carveThalwegs/Steiner): thalweg axis →
  TIN edges, depth — monotonic descent to anchors. Originals immutable.

## Acceptance (DoD)
- On analytic/fixture WITH CHANNEL: skeleton thalweg follows the channel bed; on flat-pocket fixture —
  skeleton gives an axis (which vertex insertion 040 couldn't give), flat terrace broken WITHOUT sounding.
- With sounding in half-corridor: thalweg SHIFTED to deepest sounding (asymmetry, verify by number —
  offset from medial axis), depth = sounding (may be < min(contours)). Shallow sounding → thalweg on
  other half.
- Compare with flow-accumulation (028): skeleton must trace pockets where curvature/flow degraded.
- Invariant tests: skeleton axes inside corridor (exact orient2d); constant-slope heights in bracket WHERE
  no soundings; sounding-anchor takes deepest (deep-bias), may exit bracket — that is OK and a test for it;
  originals exact; determinism. Gate: skeleton-thalweg vs flow-thalweg vs naive on channel AND on pocket.
- Project rule: gate + test. Any outcome is a result (if skeleton is no better — report honestly).

## Sources (verified — DECISIONS 2026-06-23)
- Thibault & Gold (2000), GeoInformatica 4(4):349–373, DOI:10.1023/A:1026509828354.
- Dakowicz & Gold (2002), ISPRS Workshop Visualization of Landscape.
- Moretti & Orlandini (2008), WRR 44 W05403, DOI:10.1029/2007WR006309.
- Leopold, Wolman & Miller (1964), Fluvial Processes in Geomorphology (thalweg at outer bank, asymmetry).
- Hutchinson (1989) ANUDEM, J.Hydrology 106:211–232 (spot heights + streamlines as constraints).
- Cayley 1859 / Maxwell 1870 (structure lines, already 028).

## Clean-room / invariants
- TIN-native (skeleton from our Delaunay/Voronoi), no raster. Exact predicates (orient2d) for axes inside
  corridor. Originals (soundings/contours) immutable. constant-slope where no data; sounding = measurement,
  overrides (bracket for measured deep lifted INTENTIONALLY — recorded in DECISIONS). Filling forbidden;
  carving via 029. Sign (thalweg/ridge) from 042. Advisory: axis-in-pocket without sounding is a guess,
  low confidence (031).

## Check sounding / triage 2026-07-06 (#117 session; rule: task-needs-check-sounding)

NOTE 2026-07-06: 092 (now first in queue, protocol appended there) consumes this skeleton as the
locus of correspondence ambiguity — keep interfaces stable.
CHECK SOUNDING: 092's invariant tests exercise the skeleton indirectly; own check sounding = skeleton layer in /view.

## Author steer 2026-07-06 — geometry first, depth deferred (see #118)

Steps (B)-(D) are re-phased, NOT changed in substance: the line is laid as PURE GEOMETRY
first; the depth math of (B) constant-slope MAT and (C) sounding-anchor moves to the later
depth pass (#118 Phase Z), applied to the finished line — never computed at trace/insertion
time. (D) insertion/carving unchanged (029 machinery). Anti-jaggedness is handled at trace
time per the lit digest (`docs/refs/THALWEG_CHANNEL_ALGO_DIGEST.md`) — no post-hoc smoothing
without a citation. Execution spec incl. the per-point check sounding table lives in #118 —
this task keeps ownership of the skeleton (A, committed) and its /view layer.

## Progress 2026-07-10 — pocket classifier reworked (component + bounding-isobath verdict)

floodFlatClass now gives ONE verdict per connected flat pocket from apex depths across its
BOUNDING contour edges; interior soundings carry no vote (they poisoned the old per-rim flood race
— a 12 m fairway sounding re-labeled a whole 10 m tongue "bank" on the v2 fixture). v1 gate:
channel improved (21 verts mean 1.2), true gully at (250,260) now found; real US5NY1CM A/B: no
regression. Tests updated to chart-realistic fixtures (pocket bounded by a constrained isobath).
Diagnostic: LL_LOG=SKELETON prints the pocket summary. REMAINING STRUCTURAL LIMIT: soundings
puncture CAT chords themselves → axis holes; the boundary-CAT redesign is specced as #120 with its
промеры (verif_gate coverage bins; US5NY1CM continuous-axis bar).

## Backlog hygiene disposition (2026-12-09)

Closed in `completed/` under the agent-applied #168 triage delegated in DECISIONS 2026-12-09. Delivered the medial-axis/contour-skeleton thalweg scaffold. The sounding/depth part was explicitly re-scoped into #118, the sounding-puncture blocker was fixed by #120, and later channel/tension-surface work superseded the rest.
