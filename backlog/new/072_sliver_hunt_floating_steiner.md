# 072 — Sliver hunt: floating Steiner points with deferred geomorph height

- Type: triangulation quality / surface (includes author know-how)
- Stage: 3→4 (bridge: clean TIN for proper smoothing)
- Open: author idea (2026-06-22, JOURNEY 38)
- Related: 040 (refinement points), 041/059 (flat/PST), 029 (Steiner-carving), 055/065 (smoothness/wrinkles)

## Why (author motivation)

Sliver triangles (narrow "slivers", **32%** on real chart US5CA13M) break **gradient and
normal reading from sides** — without them smoothing can't work properly (§35/§37: on slivers finite
differences are unreliable, we currently just SKIP them in metrics, but surface still suffers). To make
smoothing truly work, slivers must be FIXED, not bypassed.

## Idea (method)

1. **Detect slivers:** face with minimum angle < threshold (faceMinAngleDeg, exists).
2. **Insert Steiner points on EDGES of slivers** (split long edge), breaking narrow triangle. *(Known:
   Delaunay refinement — Ruppert 1995, Chew, Shewchuk; split constrained segments.)*
3. **Mark new points FLOATING:** their X,Y fix geometry (break sliver), but **height Z
   DEFERRED** — not assigned immediately. *(This is the separation "2D fix now / Z later".)*
4. **Local re-triangulation** with new points (CDT; keep constrained/feature edges to avoid
   Steiner explosion — fix as immutable break-edges, cf. 029).
5. **Assign Z to floating points from GEOMORPHOLOGY** — after features set: thalweg/ridge (028),
   reconstructed CT surface, medial axis. That is, height comes from GEOMORPHOLOGY, not bare contour.
   *(Author know-how — see below.)*

## Known vs know-how (clean-room)

- **Known (cite):**
  - **Ruppert, J. (1995).** A Delaunay refinement algorithm for quality 2D mesh generation. *J. Algorithms*
    18(3):548–585. (Steiner for eliminating skinny triangles; segment split.)
  - **Shewchuk, J.R.** Delaunay refinement (Triangle; off-center Steiner). **Chew** — quality refinement.
  - **Zhu et al. (2014).** Dichotomizing interpolation for TIN refinement from contours: supplementary
    elevation points, heights from neighboring contours (PST elimination). *Computers & Geosciences*.
  - Mesh smoothing (Laplacian/smart Laplacian) — move free vertices for quality.
- **KNOW-HOW (author, 2026-06-22, no public source found):** "**floating** Steiner point with
  DEFERRED height, assigned LATER from GEOMORPHOLOGY (not from contours/dichotomizing)". Phase separation
  "fix 2D sliver geometry → geomorph Z later" — our angle. Marked honestly as know-how (clean-room: not
  imported, ours). If public source found — remove flag and cite.

## Rules (as always)

- Originals immutable (ZERO tolerance); Steiner strictly on edges/inside faces; no constructed
  intersections, no snap-rounding (v1).
- Z of floating points — strictly in **bracket / DEPARE range** (no fantasies outside measured).
- Feature/carved edges fix constrained → protection from Steiner explosion (flip cascade, cf. 029).
- Determinism; per-commit limits; test+gate each step.

## Acceptance (DoD)

- Detect slivers + insert floating-Steiner + re-triangulate → min angle rose, slivers fell.
- Assign geomorph Z holds bracket; originals exact.
- **Effect on smoothing measurable:** dihedral angle / gradients in former sliver zones readable;
  badFolds/dihedral improved. Gate: before/after on real chart.
- Invariant test + gate image.

## Findings → JOURNEY (§38).

---

## Implementation checkpoints

### Step 1 (commit 97a6216): detect + floating Steiner candidates
`sliverSteiner(mesh, minAngle)` — faces with min angle < threshold → Steiner candidate at midpoint of LONG
edge, dedup. No geometry mutation (safe foundation). On seabed: 794 slivers → 791 candidate.
`sliverCount(mesh, minAngle)` — honest count of sliver faces (for before/after measurement).

### Step 2: TWO cases of slivers (skeptic analysis on real seabed)
`refineSliverConstraints(in, mesh, minAngle)` — splits CONTOURED (constrained, non-wall) long sliver edges:
new node at midpoint, `(u,v) → (u,m),(m,v)`. **Z of midpoint = contour level** (both ends at one
level) — DETERMINED, not floating. Source: Ruppert 1995 (segment split).

**SKEPTIC caught (test `sliver_refine_noop_when_slivers_interior`):** on analytical seabed refine —
**NO-OP** (794→794, nodes 819→819). Reason: those slivers' LONG edge — INTERIOR (spans across gap to distant point),
along contour — SHORT. Contour-split hits long edge → misses. Mesh indices = CdtInput indices (proven by pipeline: origBad=0),
so no-op — genuine, not bug.

**So TWO cases:**
1. **Sliver WITH CONTOUR long edge** (contour sampled COARSE relative to neighbor data density —
   author idea: "insert points in contour edges if nearby depth density > edge length").
   → `refineSliverConstraints` (Z=level, determined). DONE, test `sliver_refine_splits_contour_long_edge`.
2. **Sliver WITH INTERIOR long edge** (across gap between contours/to distant sounding) — dominates
   on analytics. → need **floating-Steiner** on interior edge, Z assigned LATER from geomorphology
   (author know-how). NOT done — next step.

### Author's criterion for case 1 (record in implementation)
Insert point in contour edge when **density of neighbor soundings/data EXCEEDS edge length**
(contour coarser than local detail) — then split justified (contour "catches up" to data). Otherwise don't split.

### Remains
- Case 2: insert Steiner on INTERIOR long sliver edge + floating-Z + assign from geomorphology
  (thalweg/ridge/CT surface) in bracket. Protection from Steiner explosion (constrained feature edges).
- Density criterion for case 1 (threshold "density > edge length").

### Step 3: case 2 (interior edges) — edge-midpoint REFUTED, hit v1 constraint
`refineSliversInterior` — insert floating midpoint node on INTERIOR long sliver edges. **SKEPTIC key
(test `..._WORSENS_..._dead_end`) REFUTED on real seabed:** slivers 794→**1069** (WORSE!), inserted 791
nodes. New point at edge midpoint spawns NEW thin faces — edge-midpoint is NOT the Steiner location.

**Root (literature + v1 constitution):** correct Steiner location to eliminate skinny triangles —
**CIRCUMCENTER** (Ruppert 1995, Shewchuk off-center), not edge midpoint. But circumcenter — CONSTRUCTED
point outside integer grid, and CLAUDE.md §3/§8.1 **forbids** constructed points / snap-rounding in v1.
⇒ **Removal of INTERIOR slivers in v1 blocked.** Function left as measured dead-end (test documents),
NOT for production.

### Summary 072 (what's possible/impossible in v1)
- ✅ Detect (`sliverSteiner`/`sliverCount`).
- ✅ Case 1 (contour long edge): `refineSliverConstraints` — grid-safe, Z=level. Works WHEN
  sliver on coarse contour (criterion "density > edge length"). Not seen on analytics (no-op).
- ❌ Case 2 (interior long edge — DOMINATES): edge-midpoint WORSENS; circumcenter needed but
  forbidden in v1. Floating-Z-from-geomorphology moot in v1 (nowhere to place point correctly).

### FORK for author (needs decision)
Goal "fix slivers for smoothing" in v1 hits no-constructed-points. Options:
1. **Stay v1 strategy:** slivers NOT removed, BYPASSED in metrics (current: §37 sliver-guard, dihedral
   skips needles). Smooth over non-degenerate edges only. Cheap, honest, but slivers remain.
2. **Lift constraint in v2:** allow circumcenter-Steiner with EXACT construction (rational coords /
   grid scaling ×k, not float-snap) — then Ruppert refinement legal. Big architectural change (affects
   predicates/cdt/"no constructed points").
3. **Densify contours (case 1) on real charts** — where contours coarse, grid-safe and helps indirectly.
   Check on downloaded 102 charts (band 3-6) how many slivers are contour-edge only.

### Step 4: probe case-1 on REAL chart (US5CA13M) — works but tiny
`tools/sliver_probe`: slivers initially **53508**/96433 (55%!). case-1 contour-split: **53452** (−56, +79 nodes) —
BETTER (on real COARSE contours, contour long edges on slivers DO exist, unlike no-op analytics). BUT
reduction **−0.1%**: ~99.9% slivers — INTERIOR (v1-blocked by circumcenter). Confirms finally:
v1-safe mechanism (case-1) doesn't solve real sliver problem; need either v2 (lift no-constructed-points for
circumcenter-Steiner), or accept and bypass in metrics (current).

### Step 5 (BREAKTHROUGH, author idea): fan-center — GRID-SAFE, reduces slivers ~47%
Author idea: one thin sliver is empty (lattice-emptiness), but a GROUP of slivers-"FAN" around ONE vertex —
FAT region where integer points DO exist. Insert ONE integer point at fan center (centroid of its vertices),
Delaunay rebuilds around it. `refineSliverFans(in, mesh, minAngle, minSliverTris)`.

**MEASURED on seabed (SKEPTIC — by numbers, not words):**
| minSliverTris | slivers | inserted |
|---|---|---|
| 3 | 794→**420 (−47%)** | 436 |
| 4 | 794→459 (−42%) | 239 |
| 5 | 794→609 (−23%) | 74 |

**WORKS and GRID-SAFE** (integer points, NO Shewchuk/double — lifts my "v1 wall"!). Bypasses lattice-
emptiness that broke both midpoint (worsened) and single centroid. Test
`sliver_refine_fan_center_on_seabed` confirms (k=3 reduces >25%).

**Skeptic remainder (NOT "done"):**
1. **Constrained-edge crossing not checked** — fan center may jump over contour/wall (zone/Z
   wrong). Add `orient2d` point against nearest contours (author invariant "don't cross fixed edge").
2. **Z — stub (average)** — geometry fixed, height from geomorphology not yet assigned.
3. **Literature:** search if public source exists on "fan-center / sliver cluster → one point". No —
   author know-how (clean-room).
4. minSliverTris tune (k=3 best for reduction, but more points).

### Step 6: literature on fan-center (search, 3 angles) → author KNOW-HOW
Searched for direct source on "sliver fan → one integer point at center". **Found none.** Related (not same):
- Delaunay refinement (Ruppert 1995 / Shewchuk / Chew): Steiner at **circumcenter**, but **per-triangle** and **off-grid** —
  not fan, not center, not integer.
- Off-center Steiner (**Üngör 2004**): also per-triangle, off-grid.
- "Pole vertex / fan" in TIN: fan to vertex, but for COINCIDENT points (multipoint), not sliver-fan removal.
- Supplementary points (**Zhu 2014**): vs PST, but from contours/dichotomizing, not fan center.
- Sliver removal by collapse: OPPOSITE — remove vertices/edges.
- Closer in spirit — **Labelle, "Sliver Removal by Lattice Refinement"** (grid-based sliver removal), but 3D-tetrahedral.

**Distinctive bundle (absent from found literature):** per-FAN (cluster around vertex) + fan center (centroid)
+ INTEGER placement (exploits fat region of fan → bypass lattice-emptiness, grid-safe) + one point
collapses entire fan. ⇒ **AUTHOR KNOW-HOW** (clean-room, no direct source). Mechanism (Steiner insertion +
re-Delaunay) — standard, cite Ruppert/Shewchuk/Lawson. If source on fan-center found — remove flag.

### Step 7: fan-center + containment-guard + P1-Z (skeptic remainder 1&2 closed)
- **Containment-guard:** insert fan center ONLY if it lies INSIDE one of the fan faces (exact
  `orient2d`). At once: (a) author invariant "don't cross constrained-edge" (point in fan face — valid
  zone, no edge crossing); (b) gives face for Z.
- **P1-Z:** Z of new point = barycentric (P1) depth of THAT face at point → point lands ON current
  surface (bracket-valid, between face vertex levels, NOT invented). Not "stub-average".
- Measure: k=3 → 794→**488 (−39%)**, inserted 222 (fewer than 436 without guard — conservatively skip fans whose
  centroid outside faces, e.g. non-convex). Weaker, but CORRECT/SAFE.
- Remains: real chart (probe in release); Z from TRUE geomorphology (thalweg/CT) instead of P1 (P1 — honest
  first step, not distorting); tune k; off-center for non-convex fans.

### Step 8: guard "not close to fixed edges" (author invariant) + upscale analysis
- **Guard:** reject fan center if it HUGS constrained-edge of containing face (barycentric
  weight against edge < 0.15). Implementation: `nearConstraint` by weights, no separate point-segment distance.
- **Cost (skeptic):** on seabed 222→86 insertions (most fan centers close to contours → rejected),
  reduction −39%→**−21%**. Less, but SAFE (point doesn't approach fixed edges — zone/Z stable). Author
  prioritized safety. Test holds (>15%).

### Upscale analysis / insertion at fixed edges (author question "think and verify")
- **CT/Coons upscale SAMPLES, doesn't insert.** Surface = `geomorphDepthAt(q)` at query point (display
  grid, validation). Points NOT inserted into TIN → problem "can't place point on free edge" not relevant to
  sampling. For C0 surface value on free edge continuous → side doesn't matter.
- **BUT at constrained-edge (wall, z-double) value SIDE-DEPENDENT** (jump) → when sampling at wall
  matters WHICH face `locateFace` returned. This by-design (wall = discontinuity), but **verify**
  display/export behavior at walls (TODO).
- **INSERTION (fan-center, contour densify Stage 3):** for fan-center now has guard (inside face +
  not close to constrained). **Stage 3 densify (contour_tin) — verify separately** that synthetic isobath
  points don't land on/near constrained-edges (TODO).
- **Floating heights:** Z for now P1-stub (on surface, not distorting); true Z from geomorphology
  (thalweg/CT) — refine later (author reminder).

### Step 9: REAL data — fan-center churns, needs unification (→ 077)
- **Measure on real chart US5NY1CM** (fast CDT after 076): 12 fan-center passes inserted 9232
  points, slivers 11081→11161 (even +80). **On real data fan-center removes ~0.** Analytics −49%
  (794→406) NOT transferred — different population nature.
- **Skeptic analysis:** real slivers = (a) input NEEDLES (pairs of contour vertices in fractions of grid cell at
  constraint) + (b) FLAT (all 3 points at same isobath = genuinely invalid-flat). Fan-center touches neither.
  Target — only slivers WITH DEPTH CHANGE (isobath→isobath / isobath→sounding).
- **Bug we fix:** `collectSliverTris`/refineSliverFans chased ALL slivers, including flat ones.
  Added classification by depth change (kind 0=flat/invalid-flat, 1=with-change).
- **Unification (author):** fan generalizes to cluster 1..N; N=1 = Ruppert circumcenter; "Ruppert advanced".
  Moved to **task 077** (unified refinement, snap ≤1, encroachment, skip flat, incremental).
