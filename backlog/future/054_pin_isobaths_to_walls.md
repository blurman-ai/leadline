# 054 — Pin isobaths to walls: z-double at wall-edges (depth holds to wall)

## Deferred to future (2026-06-24) — why

**Node-based version IMPLEMENTED and works.** z-double "two depths at NODE" is done in
[wall_zdouble.cpp](../../src/geomorph/wall_zdouble.h) (`WallField`/`wallBaryDepth`/
`resolveWallNodeDepth`); this is the only region where geomorph beats naive (+4.8% at wall, 096).
But not moved to `completed` — task changes the MEANING (see below), and node-based remains as is.

**Why deferred, not closed.** node-based choice (two depths at NODE) makes the break sharp
only AT NODES → to keep the step from being smeared over large faces, the wall is split into dense
collinear nodes (`buildWall`, 20 m spacing). This is the "fan" of thin faces on the wall —
fixed by upscale audit: [gates/098_upscale_audit_GALLERY.md] + JOURNEY 2026-06-24
(19 nodes exactly on line, ~117 vertices in band |x−770|<30).

**Correct representation (future-scope, edge-based).** A real quay wall is drawn with
ONE segment end-to-end. Move z-double from node to **half-edge** of constrained-edge (water-
half-edge carries deep z, back-half-edge — shallow) along the ENTIRE edge → break is exact at any
length, node subdivision not needed. Scope at reopening: `buildWall` → 1 segment; z-double from node
to half-edge; exact integer predicates NOT touched (z-double — float attribute).

**Why future, not now.** This is a revision of WALL REPRESENTATION (ingest/CDT/buildWall/z-double),
not densify between contours — it does NOT block upscale-umbrella [098](098_upscale_rebuild_umbrella.md).
Following 098 (087→…→090), wall fix later. "Later we'll do it" (marked by author).

---

- Stage: 4 (geomorphology — headline)
- Module: GEOMORPH / INTERPOLATE / GATES
- Complexity: medium
- Depends on: 017 (wall-flags in DCEL), 020 (depth of wall-nodes), 022 (naive-surface), 050/052 (viewer/section)
- Umbrella: [053](053_geomorph_surface_umbrella.md) (direction 2)
- Blocks: —

## Context (read first)

At a quay/embankment (vertical wall — constrained-edge with flag `wall` in
[dcel.h](../../src/dcel.h)) **bottom does NOT slope gently**: at the wall, design
depth is held tight (ships moor there, berth is dredged to navigational depth).
Gentle bottom "from the quay" that naive draws — physically impossible.

The vertical here — is **the wall itself**: depth jump ACROSS the wall (shore/shallow ↔
water/deep). And along the water side, depth stays deep right up to the wall. Naive
blurs this because wall-node has **one z**, and P1-surface interpolates through
it with a gentle slope.

**This is exactly z-double, deferred in task 020** — it says straight out: "one-z value does NOT
convey the two-sided wall jump — z-double deferred to Stage 4". This task closes it: at the wall — **two z**
(water side deep, back shallow), wall = real
vertical face; water side holds depth to wall, isobaths are pinned as
consequence, not from made-up "decay-function".

**This is local operation at marked wall-edges.** NO need for axis, medial line,
global reconstruction — only two-sided depth at `wall`-edges and ban naive
from blurring across wall. Independent of sounding density and gradient → cheapest
and clearest point of umbrella 053.

## Clean-room: mechanism public, but check source

Mechanism — **z-double at break-edge** (surface height discontinuity at breakline/fault in
TIN): documented public technique (TIN with breakline discontinuities — textbook
thing), source cleaner than blurred "form-function from practice". Record in DECISIONS before
code. What to TAKE FROM DATA (not make up):

- **water-side depth** — from soundings/contours of water side (as 020 does for
  one neighbor, now honestly for both sides); no data → naive, don't make up;
- definition "which side is water/back" — from chart geometry (DEPARE/shallow side),
  not from heuristic "by eye".

**Stop-flag remains:** if numeric heuristic without source/without data needed for side-separation or depth choice — STOP, ask.

## What to do

- **Two depths at wall-node** (close z-double from 020). Currently wall-node carries one z
  (depth of nearest non-wall neighbor). Give it two: water side = depth from
  water neighbors/soundings; back = shallow side. Face side determined by sign
  relative to `wall`-half-edge (`HalfEdge.wall`, `neighborFace` already breaks adjacency across
  wall) — each incident face sees "its own" z of node.
- **Surface holds depth to wall.** In water faces incident to wall, P1-estimate
  takes water z of node → at wall depth = design, without gentle smear to wall. In back
  faces — shallow z. Wall between them = vertical discontinuity. Wire as branch in
  stage4-evaluator (`anisoEstimateAt`/`baryDepth`-wrapper), NOT rewriting interpolation core
  (Open/Closed: new file + one registration point).
- **Bracket-clamp:** result clamped in [min,max] corner depths of face (with side-dependent
  z), doesn't fantasize deeper than measured. Originals-exact: real soundings untouched.
- **Viewer (050/052):** discontinuity visible on display-refined surface (two sides of wall
  at different heights). Gate — dynamic section ACROSS wall: naive (gentle slope to wall)
  vs z-double (depth holds to wall, vertical = wall, isobaths pinned) by eye.

## Commit order (guide, within per-commit limits)

1. Wall side-separation (for each incident face — which z of node to see) + gathering
   water/back depth from neighbors/soundings + test (sides correct, no data →
   fallback to current one-z = naive). Layer in viewer (side highlighting).
2. Side-dependent P1-estimate at wall + bracket-clamp + originals-exact + test
   ("surface holds depth to wall", break across wall, doesn't flow through barrier).
3. Wiring into stage4-evaluator + dynamic section across wall. → **GATE**.

## Acceptance (DoD)

- **Gate (author verifies):** in viewer/section across wall, it's clear depth
  holds to wall (no gentle smear to quay), vertical = wall, isobaths pinned
  vs naive; toggle naive/z-double live.
- **Invariant-tests** (`tests/wall_zdouble_test.cpp`, `LL_TEST`):
  - **Barrier holds:** water z doesn't leak through wall into back faces (shallow behind wall).
  - **Bracket:** depth clamped in [min,max] corner depths of face (side-dependent), 0 violations.
  - **Originals-exact:** real soundings/contour nodes unchanged.
  - **"No data/no walls → == naive":** without `wall`-edges or without water depth —
    surface byte-identical = naive (fallback to one-z).
  - **Determinism:** one input → byte-identical export.
- (project rule: feature doesn't exist without gate AND invariant-test.)

## Honest metric

Effect is local — measure shape across wall (profile naive vs z-double vs truth, if
held-out at quay), not area-wide RMSE across map (it would drown narrow zone at
wall in mass of flat bottom). Any outcome — result: if no held-out truth at quay —
honestly say we measure only shape/plausibility (depth holds to wall).

## Public sources

- **z-double at break-edge** (surface height discontinuity at breakline/fault in TIN): **RESOLVED
  2026-06-27** — breakline-discontinuity concept cited to **Hugentobler (2004), PhD Univ. Zürich**
  (hard breakline = G0 discontinuity) and **Petrie & Kennie (1987), *CAD* 19(4):171-187,
  DOI 10.1016/0010-4485(87)90062-2**; CDT-infra Tsai (1993, DOI 10.1080/02693799308901979). "z-double"
  is not a standard term (ESRI = two parallel breaklines, top+bottom z); the concept is cited, the
  z-double structure is our own design choice. See DECISIONS 2026-06-27.
- Wall as break-edge (adjacency broken across wall) — already implemented (017/020,
  DECISIONS): own method, documented. Here only z-double is added, which
  020 explicitly deferred to Stage 4.

## Clean-room notes

- Wall remains adjacency barrier — water z doesn't leak into back faces across wall
  (project invariant).
- Task does NOT create new vertices: works on already-fixed TIN, gives wall-node
  side-dependent z and changes depth evaluation IN INTERIOR of incident faces; real
  soundings originals-exact.
- Exact predicates not touched — z-double is float attribute of surface, not predicate.
- Logic in C++, plotting/viewer only read and draw.

## §Self-check (before showing to author)

Before saying "done": does depth REALLY HOLD to wall (no gentle smear to quay — main
physics error of naive), or did clamp/refine kill the effect? Didn't water z leak through wall to back
(must stay shallow there)? Is depth clamped by bracket (no "deeper than measured")? Was water depth
TAKEN FROM DATA, not made up (no data → fallback to naive)? Check by hand 2–3 faces at wall: input
(sides + neighboring depths) → expected side-dependent z.
