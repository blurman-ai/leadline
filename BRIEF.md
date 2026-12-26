# Leadline — project brief for Claude Code

> Synthetic bathymetry: densify isobaths *between* charted depth contours so the
> seabed reads with real geomorphology — channels, banks, slopes, walls — while
> never contradicting the source chart. Clean-room reimplementation on **public
> data only**, built end-to-end with an agent, with a visual gate at every stage.

The name `leadline` (the hand lead-line, oldest depth-sounding tool) must not be
hard-wired into logic — keep it to the repo/package name so renaming is one `sed`.

---

## 0. Why this project exists (read first)

Two goals, in priority order:

1. **The artifact.** A pipeline that takes a sparse vector chart and produces
   denser, geomorphology-aware isobaths that (a) pass through the original chart
   data unchanged and (b) look closer to what a hydrographer would draw than naive
   "triangulate-and-slice".
2. **The story.** Show that a task that was years of team R&D can have its *core*
   rebuilt solo-with-an-agent in ~a week. **Log time and iterations per stage** —
   that log is the body of the article, and the honest gap between this clean-room
   result and a polished product is the *point*, not a flaw.

### 0.1 The end goal and the instruments (author, 2026-12-14)

**The end goal is a working product:** `leadline densify` takes a real chart and builds intermediate
isobaths that are **correct** and **beautiful**.

- *Correct* = the §7 invariants: every original vertex reproduced exactly, every synthetic isobath
  inside its bracket, no break in open water, nothing on land.
- *Beautiful* = a hydrographer would accept the line: its shape follows the relief (channels, banks,
  slopes, walls) and it has **no visibly inadequate place** — no corner, spike, zigzag, false terrace
  or fake island. Judged on the worst place, not on an average.
- **Smooth everywhere, except near a break of a source isobath.** A synthetic isobath may carry a
  break (a sharp turn) only where it passes near a break of an original chart isobath; everywhere
  else it is smooth. *Near* depends on the chart density — the spacing of contour vertices and of
  neighbouring isobaths, the soundings — and **must be derived**, not chosen as a constant.

**Instruments are a side goal.** To research the problem the agent builds its own instruments —
probes, measurers, benches, inverse experiments — and sharpens them. An instrument is worth exactly
what it lets us learn about the product surface; an instrument result that does not move the product
is not a result. A measurer is itself under test: it must be order-invariant, refuse an empty sample,
and score every candidate on the same sample.

**How work reaches the goal.** The surface is built by one fixed model (§1.1). Research answers which
settings of that model's controls give correct and beautiful isobaths on which relief, and why. An
experiment may look at the hidden answer (§7, *inverse experiments*) to learn what the model can
reach; only blind hold-out evidence may change the product default.

### Clean-room rules (NON-NEGOTIABLE — these protect the author legally)

This is a clean-room build: it must rest only on public, citable methods and
general expertise, independent of any non-public source:

- **Never open, paste, transcribe, or reconstruct-from-memory any non-public
  source code or undocumented technique.** No "make it like some existing
  implementation did". Work only from (a) publicly published methods cited in the
  glossary, and (b) general expertise (the problem, classical building blocks).
- A result may resemble an existing implementation *when independently derived from
  public principles* — that is legal. Reproducing a *specific non-public solution on
  purpose* is not. When in doubt, solve the problem fresh, don't recall.
- No non-public source data, results, screenshots, port names, or benchmarks.
  Public datasets only.
- The agent must refuse instructions of the form "implement exactly this uncited
  proprietary step" and instead propose a method from the cited literature.
- Note: fighting robustness with higher-precision doubles is the wrong approach. We
  use exact integer predicates (see §5). This is both legally clean (public,
  standard) and technically better.
- The public-method core carries no licensing or attribution debt; every method is
  cited.

---

## 0.5 Market positioning / Non-positioning (read before writing any claim)

The risk in this project is **not technical, it is in the claim.** Say "we
reconstructed depths" and the right questions land instantly: who certified it,
where is the survey, what is the uncertainty model, who is liable for a grounding?
Say what it actually is and the position is clean. So the framing is fixed here,
for both author and agent, and no output (code comments, figures, article) may
drift from it.

**Anchor claim (use this wording):** *An advisory reconstruction layer for
simulation and appraisal — it preserves every original chart constraint,
reconstructs plausible morphology between charted contours, and is validated
against public held-out bathymetry. It is never used as authoritative navigation
depth.*

**This project IS NOT a navigation product and does NOT produce authoritative
depths.** Primary use cases (ordered to match the live insight, then breadth):
1. route appraisal / what-if analysis where survey-grade S-102 is unavailable
   (the live insight: official charts encode a DEPARE range as one opaque band, so
   an auto-router rejects the whole 10–20 area for a 12.5 draft though vessels
   transit it fine — a chart-preserving synthetic surface resolves the band);
2. maritime simulation and autonomous-navigation V&V (plausible seabed between
   charted contours);
3. port digital-twin visualisation and dredging pre-analysis;
4. S-100/S-102 readiness experiments;
5. technical portfolio: clean-room, agent-assisted C++ engineering on a hard
   domain problem.

**Non-goals (state explicitly):**
- no ECDIS-certified navigation layer;
- no replacement for a hydrographic survey;
- no claim of safe passage;
- no production hydrographer-grade cartographic polish (see §8.3).

**Uncertainty is a built-in property, not a footnote.** Because the depth is
synthetic, every depth-bearing output must *show* its confidence, not just carry an
"advisory" label in small print: render least-reliable interpolation (wide gaps,
far from any constraint, ambiguous morphology) with visible transparency/hatching,
and expose a per-cell confidence value the routing demo consumes. This converts the
"who is liable for grounding" risk into a feature: the layer never asserts
passability, it shows plausibility with an explicit measure of trust.

---

## 1. Core data model (read before touching geometry)

**The surface is a TIN built ON the chart data as its skeleton. There is NO depth
raster/grid anywhere in the pipeline.** This is the whole point of "does not
contradict the chart": original soundings and contour vertices are the nodes,
original contours/coastlines/walls are constrained edges, and they are
**immutable**. New vertices are inserted *between* them; originals are never moved,
resampled, or rounded away. A regular grid would resample the chart and break this
invariant — so grids are banned as a primary structure. (A dense DTM appears ONLY
as held-out ground truth for validation, never as pipeline input — see §4.)
("Originals" here = the chart the pipeline *receives*; for the synthetic fixture that
is the *synthesized* chart, which may be generalized/corner-smoothed at fabrication
time — this invariant binds the pipeline over that chart, not the fabrication. See
the sparse-source trick below and DECISIONS 2026-06-27.)

Consequence for geomorphology: slope / flow / curvature / thalwegs are computed
**over the TIN** (per-face gradients, per-vertex normals, traversal over half-edge
adjacency), NOT via raster terrain libraries. Anything that assumes a regular grid
(richdem/scipy.ndimage/GRASS rasters) is out of scope by construction.

### 1.1 How the surface is built (author's model, 2026-12-14 — not a research question)

One step, repeated greedily until the insertion budget or the candidate queue is exhausted:

1. **Insert one point** — the best live candidate, strictly inside a face or on a constrained edge.
2. **Re-triangulate locally** — restore the constrained Delaunay property around the new point by edge
   flips (Lawson 1977), never flipping a constrained edge.
3. **Relax locally** — the heights of free (inserted) nodes in the touched neighbourhood settle on the
   elastic under their neighbours, inside their chart-interval bracket. Originals stay pinned.

The next candidate is chosen on the relaxed surface. Relaxation is mandatory: **no height is assigned
by bypassing it.** A proposal height may rank or initialise a candidate; the node's height is what the
relaxation settles.

**The controls** — the only levers research may turn:
- where and how densely points are inserted (candidate rules, spacing, budget);
- normals / slope targets at original contour vertices;
- the elastic / spline parameters of the relaxation (tension, stiffness, physical length in metres,
  neighbourhood size, iteration and convergence rules).

Geomorphology (§6 Stage 4) acts **through these controls**; it never writes heights directly.
**Known gap (2026-12-14):** the code inserts greedily with local Lawson repair but relaxes once,
globally, after the whole budget (`solveTensionSurface`). Bringing the code to this model is product
work, not an experiment to be justified.

---

## 2. Robustness — exact integer predicates (decided)

Geometric predicates (orientation, in-circle) decide CDT correctness. In `double`
they are **provably unreliable** on long, near-collinear edges: the true
determinant is smaller than the rounding error, so the sign is effectively random.
Increasing `double` precision only moves the threshold; it does not fix it.

Decision:
- **Chart coordinates are integers** (S-57 already quantises coords via COMF/SOMF —
  keep them on a fixed integer grid). Originals stay exact; nothing is rounded.
- **Predicates are exact**, computed in wide integers (`__int128`, or big-int for
  in-circle if coordinate range needs it). Use **Shewchuk's `predicates.c`**
  (public domain — adaptive exact `orient2d`/`incircle`) OR an integer
  determinant sign in `__int128`. Either way the predicate sign is mathematically
  exact, always.
- **Forbidden:** "solve it with long double / quad / epsilon tuning". That approach
  is wrong.

This removes sign failures on *original* data and on insertion-in-face operations
(new vertices placed strictly inside a face or on a constrained edge — their
orientation vs the face sides is unambiguous, far from zero, so no construction of
intersection points, no rounding, no snap needed).

---

## 3. Glossary (terms + public sources)

Agent writes `GLOSSARY.md`: one-line definition + one public source per term, in
the author's words. No proprietary definitions.

**Domain**: isobath/depth contour (IHO S-4, S-32); sounding (S-57/S-101); depth
area DEPARE = polygon with min/max range, e.g. 10–20 m (S-57 object catalogue);
safe-side/shoal bias = errors must err shallow (IHO S-4) — *note we densify between
two real contours, not generalize, so safety is bounded, but synthetic depth is
always labelled advisory, never trustworthy nav depth*; under-keel clearance (UKC);
S-57/ENC vector chart format (IHO S-57 ed.3.1 public spec).

**Geometry**: Delaunay / constrained Delaunay CDT (Shewchuk; de Berg et al.,
*Computational Geometry*); break-edge/constrained edge; Coons patch (Farin,
*CAGD* — classical 1960s, free); TIN contouring; DCEL/half-edge topology; exact
geometric predicates (Shewchuk 1997; Kettner et al., *Classroom examples of
robustness problems*).

**Geomorphology-over-TIN (public route to "looks natural")**: per-face gradient /
slope direction; flow direction over a triangulated network (D8 O'Callaghan & Mark
1984, D-infinity Tarboton 1997 — *adapted to TIN, not raster*); thalweg/channel &
ridge extraction by surface curvature (Wood 1996 morphometry thesis); drainage
enforcement (Hutchinson ANUDEM, from public description); anisotropic interpolation
along slope direction.

---

## 4. Data — all public

- **Bathymetry (primary): EMODnet Bathymetry** (dense over Europe, free DTM) —
  pronounced relief (channels, banks, slopes).
- **Bathymetry (global fallback): GEBCO** grid.
- **Vector chart features (DEPARE, contours, soundings): NOAA ENC** (free S-57, US
  waters) — real DEPARE polygons + contour/sounding structure.
- **AIS tracks (routing demo): NOAA / Marine Cadastre** historical AIS (free, US).
- If a download domain is blocked in the build env, generate an **analytic test
  seabed** (channel + bank + slope + a quay wall) so the pipeline is testable
  offline; real-data runs happen on the author's machine.

**Sparse-source trick:** take a *dense* public DTM, extract coarse contours (keep
10 m and 15 m, drop everything between) + a few soundings → that coarse vector set
is the INPUT. Keep the dense DTM aside as **ground truth** (validation only). Gives
an honest, reproducible before/after/truth comparison. Synthesizing this input —
thinning AND corner-smoothing the extracted contours so they resemble a real
(already-generalized) chart — is chart **fabrication** and may construct points
(snapped to the integer grid); see DECISIONS 2026-06-27. From there on the
*synthesized* chart is "the originals" the pipeline preserves exactly.

---

## 5. Stack & conventions

- **Language: C++ from the start.** The surface is a TIN with irregular half-edge
  traversal (vertex insertion, per-face gradient/flow, contouring) — pointer-chasing
  graph work that does not vectorise, so C++ is the right primary language, not a
  later port. (Author is fluent in C++; it is also the better artifact language for
  showing to domain employers.)
- **License target: permissive (BSD/MIT-ish).** So **no CGAL** (GPLv3 — viral; would
  force the whole repo to GPL and make the code commercially un-adoptable, which
  defeats the portfolio purpose). Use permissive building blocks:
  - CDT: `Triangle` (Shewchuk) or a self-written CDT; predicates via Shewchuk
    `predicates.c` (public domain) or `__int128` integer determinants.
  - Topology: own DCEL / half-edge.
  - Wide integers: compiler `__int128`, or `boost::multiprecision` (Boost license)
    for in-circle if range demands it.
  - Geomorphology over TIN: implemented from the public formulas above.
  - Contouring: own marching over faces, with the wall branch (see Stage 3).
- **Rendering for gates:** export to a simple viewable format (PNG via a light 2D
  rasteriser or matplotlib-from-a-thin-Python-script for plotting only; 3D via VTK
  export viewable in ParaView, or OBJ/PLY). Plotting-only scripting is allowed; all
  *logic* stays in C++.
- **Third-party attribution:** any external code (Shewchuk predicates, Triangle,
  Boost) is recorded in `DECISIONS.md` and `THIRD_PARTY.md` with its license.
- **Repo layout:**
  ```
  leadline/
    BRIEF.md GLOSSARY.md DECISIONS.md TIMELOG.md THIRD_PARTY.md
    data/   (gitignored)  public downloads / analytic test seabed
    gates/                one image per stage — visual acceptance trail
    src/
      ingest.{h,cpp}  predicates.{h,cpp}  cdt.{h,cpp}  walls.{h,cpp}
      dcel.{h,cpp}    interpolate.{h,cpp} contour.{h,cpp}
      geomorph.{h,cpp} routing.{h,cpp}    validate.{h,cpp}
    tools/   render/plot helpers (may be Python, plotting only)
    tests/   invariants: originals preserved, bracket, wall topology, predicate exactness
    CMakeLists.txt
  ```
- **Discipline:** small commits per stage; each commit references its gate image;
  `DECISIONS.md` cites a public source for every non-trivial method. If the agent
  cannot cite a public source for a method, it STOPS and asks — that's the
  trip-wire against accidentally importing proprietary know-how.

---

## 6. Pipeline — stages, each with a VISUAL GATE

Rule: **no stage is "done" until its render exists and the author has eyeballed it.**
One image per stage in `gates/`. Stage N may not start before Stage N-1's gate image.

**Stage 1 — Ingest + sparse-source construction. SINGLE CHART, NO INTERSECTIONS.**
- Load dense DTM (or analytic seabed); extract coarse contours + sample soundings →
  the sparse chart, coordinates on the integer grid.
- Define DEPARE polygons (incl. a 10–20 range) and at least one quay/wall.
- Deliberately use **one chart only** so there are no edge–edge intersections and no
  constructed points (see §8 for why multi-chart is deferred).
- *Gate:* plot sparse input (contours + soundings + DEPARE + wall) over a hillshade
  of the hidden truth. Author confirms it looks like a plausible poor chart.

**Stage 2 — Constrained triangulation (CDT) with break-edges + walls**
- CDT over soundings + contour vertices, exact integer predicates. Originals immutable.
- Walls = **constrained break-edges with duplicated vertices at two z values**
  (top/bottom); same mechanism for quays and for "hard" DEPARE-range discontinuities
  judged real (see Stage 4). Flag `wall` edges; DCEL has explicit adjacency break
  across them (traversal/point-location cannot cross a wall).
- *Gate:* raw TIN (wireframe + flat-shaded), walls highlighted. Check walls stand
  vertical and nothing leaks across them.

**Stage 3 — Baseline interpolation + contouring ("naive" reference)**
- Linear/Coons interpolation on faces; insert refinement vertices **inside faces /
  on constrained edges only** (no constructed intersection points → no snap needed);
  slice horizontal sections → isobaths at fine interval (e.g. 1 m).
- Point-location & contouring need a **separate branch for degenerate
  (zero-plan-area) wall faces**: contour runs *along* the wall break-line, no
  plane-triangle intersection, no divide-by-zero.
- *Gate:* before/after — sparse input contours vs naive densified isobaths beside
  truth contours. Deliberately shows terraces / angular artifacts.

**Stage 4 — Geomorphology layer (the interesting part; public methods only)**
- Per-face gradient / slope direction over the TIN.
- Flow direction (D8/D-inf adapted to the triangulated network) → channel lines;
  curvature → ridges/banks.
- Drainage-enforcement-style carving of thalwegs (ANUDEM-inspired, from public
  description — NOT from any non-public code).
- Anisotropic interpolation along slope where a direction dominates, replacing the
  isotropic blend there.
- All of the above act through the controls of §1.1 (where to insert, slope targets at contour
  vertices, relaxation parameters); none of them writes inserted heights directly.
- **DEPARE-gap rule:** where ranges meet (10–20 abuts 1–5) decide per-context: real
  obstacle (quay/dam nearby, narrow gap) → wall break-edge; else coded discontinuity
  → interpolate a slope across the gap. *The real-vs-coded discriminator is a known
  hard spot — implement a transparent heuristic (gap width, nearby shoreline/quay
  lines, neighbouring soundings), document assumptions, and flag it as a
  "human-years" frontier in the article. Do not pretend it is solved.*
- **Emit a per-cell confidence field** alongside the surface: high near
  constraints (soundings/contours), low in wide gaps, far from data, or where
  morphology is ambiguous. This feeds the uncertainty visualisation and the routing
  demo (see §0.5 — uncertainty is a built-in property, not a footnote).
- *Gate:* three panels — naive vs geomorphology vs real seabed. Headline figure.

**Stage 5 — Routing demo (the killer figure): three modes**
- Passability at sample points: `synthetic_depth − draft − UKC_margin` → go/no-go,
  **carrying the per-cell confidence from Stage 4** (low confidence is shown, never
  silently treated as safe).
- Present the **same DEPARE 10–20 area and draft 12.5** under three route-planning
  modes side by side — the headline market figure:
  1. **raw chart:** conservative rejection — the whole band is no-go, no route can
     be planned (what an auto-router does today);
  2. **naive interpolation:** a route appears but passability is noisy, angular,
     misleading — visibly untrustworthy (this is *why* geomorphology is needed, and
     it mirrors the honest failure mode of plain triangulate-and-slice);
  3. **chart-preserving geomorphology layer:** advisory passability with explicit
     uncertainty/caveats — plausible route + confidence overlay, never an assertion
     of safe passage.
- Optionally overlay public AIS tracks green/amber/red to show real vessels
  transiting where the raw chart says "no".
- *Loud caveat in output + article:* synthetic depth is an **advisory illustration
  for routing/appraisal, not a trustworthy navigational depth.** The confidence
  overlay must appear in the figure itself.
- *Gate:* the three-mode panel (raw / naive / geomorphology-advisory) on one area,
  uncertainty visible in mode 3.

**Stage 6 — Validation + write-up assets**
- Quantitative check vs ground truth (§7). Export gate images + metrics table +
  per-stage time/iteration log as article-ready assets.

---

## 7. How to verify (objective, reproducible)

- **Objective — isobath shape and position together:** reconstructed vs hidden isobath, judged on
  the worst place (corners, spikes, breaks, lost or invented features), never only on a mean.
  Smoothness is scored everywhere; a break is excused only within the derived *near* distance of a
  break of a source isobath (§0.1). This is
  what the product is optimised for (DECISIONS 2026-12-04).
- **Guard — depth fidelity:** synthetic surface vs held-out truth → RMSE / mean-abs / max error,
  overall and per region (channel / bank / slope / flat). A regression guard, never the target: depth
  RMSE at sparse soundings is structurally blind to insertion.
- **Two kinds of experiment:** an *inverse experiment* may see the hidden isobath while scoring or
  optimising, to learn what the §1.1 model can reach and with which controls; its numbers are labelled
  "with answer" and never count as product evidence. A *product claim* or a default change uses only
  blind hold-out data not used for tuning (AGENTS.md, #161).
- **Consistency (hard):** every original sounding and contour vertex reproduced
  exactly (zero deviation) — assert.
- **Bracket invariant:** any synthetic isobath between two source contours stays
  numerically between them (a 12 m line never leaves 10–15). Assert; count
  violations (target 0).
- **Predicate exactness:** unit tests on near-collinear / long-edge cases where
  `double` would flip sign — exact predicate must give the correct sign.
- **Never judge by the naive surface** (author, 2026-12-26). Plain triangulation is a starting point to show, not a bar.
  Judge by the rules of [docs/SURFACE_RULES.md](docs/SURFACE_RULES.md) (breaches: 0), by the version before the change,
  and by the real bottom on blind hold-out, with the depth guard not regressing.
- **Visual gates** are themselves acceptance criteria. All metric scripts
  re-runnable on the public dataset by a reader.

---

## 8. FUTURE WORK & KNOWN HARD PROBLEMS (out of scope for v1 — do NOT start)

These are deliberately deferred. Stage 1 uses a single chart precisely to avoid
them. Recorded here so they are designed-around, not stumbled into.

### 8.1 Multi-chart surface (overlay / clipping) — FUTURE TASK
Building one surface from **several overlapping charts** requires clipping the
objects of one chart by another. Unlike single-chart vertex insertion, this
**constructs new points: edge–edge intersections**. Intersection of two
integer-coordinate segments is rational (a ratio of determinants) and does **not**
land on the integer grid — so it must be handled, not assumed away.

Planned approach (permissive, no CGAL):
- **Snap rounding** done properly (NOT naive per-point rounding): intersect all
  segments, every occupied grid node (hot pixel) becomes a vertex, segments are
  routed through those nodes so the left/right order is preserved (Hobby / Greene;
  Guibas–Marimont). Result: all vertices back on the integer grid.
- Then polygon clipping/overlay on the now-consistent integer data via **Boost**
  (Boost.Polygon / Boost.Geometry — Boost license, permissive).
- Original chart vertices are already integers (S-57), so they are NOT rounded; only
  the *constructed intersection points* are snapped — once, to the grid. This is
  one-way (a snapped intersection is not "un-snapped"; its pre-rounding rational
  position is gone and is not needed). "Snap then un-snap" is NOT a thing — do not
  attempt it.

### 8.2 KNOWN PROBLEM to flag in the article: snap-rounding drift
Classic Hobby snap rounding has a known artifact — a vertex can end up attached to
a segment it did not originally cross (drift), and for multi-layer clipping this can
accumulate. **Iterated Snap Rounding** (Halperin–Packer) removes that guarantee
violation at the cost of larger displacement. Open design choice for v2: minimal
displacement (classic Hobby) vs no false incidence (ISR). Decide at the start of the
multi-chart phase, not before. This trade-off is good article material: "the moment
you fuse charts, exact geometry stops being free."

### 8.3 Production "hydrographer's look"
**In scope (the end goal, §0.1):** isobaths without visible defects whose shape follows the relief.
**Out of scope for v1:** the cartographic finishing of a production chart on top of that — scale
generalisation, a particular cartographer's stylistic choices, label placement. State honestly in the
article that this finishing is still human-years of work.

---

## 9. Working rhythm with the agent
1. Agent writes `GLOSSARY.md` + `DECISIONS.md` + `THIRD_PARTY.md` skeletons,
   proposes the Stage-1 plan, waits for go.
2. One stage at a time: implement → produce gate image → write tests → log
   time/iterations → author eyeballs render → explicit "next".
3. Author reviews the product **by result** ("warmer/colder on the output"). The author also owns
   the surface model and its controls (§1.1) — that is design from cited public methods, not a
   clean-room breach; inside it the agent chooses the methods. If steering shifts to a specific
   **uncited** method ("no, do it this exact way" with no public source) — STOP: outside clean-room.
4. Renders mandatory at every gate. If it can't be seen, it isn't done.

## First action for the agent
Write `GLOSSARY.md`, `DECISIONS.md`, `THIRD_PARTY.md` skeletons, set up CMake +
the Shewchuk-predicate / `__int128` predicate module with its exactness unit tests,
then propose the Stage-1 plan (single-chart sparse-source from a public DTM, plus an
analytic fallback seabed). Do NOT start coding later stages until Stage 1 is approved.
