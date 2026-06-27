# Triage of three external docs (point-insertion / feature-detection / gradient-field)

> This is not a task but an index note (like `backlog_review.md`). Three external task docs were
> cross-checked against the backlog, code, and constraints; sorted into what to take, what to reject,
> and reformulated around the author's three skepticism points (insertion point choice, gradient search,
> feature detection).
> **The "claim vs reality" audit was interrupted (stash incident), so each task below
> starts with "first verify current behaviour on real data".**

## Context

Three docs (`adaptive point insertion` / `bathymetric feature detection` / `gradient field
reconstruction`) were written as greenfield specs. leadline has already completed Stages 1–4: 70–85% of each
doc is already committed code, often **measured as an honest negative**. Implementing "as written" would build
a second BPI, second structure-tensor, second Coons, second classifier,
second refine engine — a tangle of competing methods + dead code. So the value of the docs is
**consolidation and fixing real gaps**, not building a second copy.

## Author's three skepticism points (the core)

1. **Insertion point choice.** 040 "completed", but centroid misses flat pockets; 072 measured
   that midpoint of interior edges WORSENS (794→1069 slivers); 077/083/084 still converge on
   "where to insert". In fact "where to insert" is **not resolved**. → task **090**.
2. **Gradient search.** 055 states directly: "per-vertex instead of per-face — the key; gradient is
   currently per-face (`faceSlope`), hence jumps". Deeper: naive TIN-gradient on one triangle gives
   **wrong slope direction** on sparse/curved contours, in flat pockets, near walls, at boundaries.
   Confirmed by literature (Mancinelli 2019: per-face PCE — least accurate).
   → task **088** (root task, underpins all three points).
3. **Feature detection.** 042 "completed", but spike **064**: on real seabed 298 banks/tile, amplitudes
   up to 546 m. "Works" only on smooth analytic. → task **089** (fix criterion, then facade).

## Author's architectural requirement (cross-cutting)

Morphing is a **set of togglable/weighted penalty terms** (penalty for gradient divergence,
bending/wrinkle penalty, bracket — hard-reject, feature-preservation), each —
a **toggle + weight**; viewer shows result **with and without the term** to visually see
the impact of each method and parameter. **NOT** a god-class `PointInsertionPlanner`. → **reformulated
after discussion with author:** task **090** is not "penalty-gates on top of centroid", but a **placement
engine**: insertion point = argmax of high-order surface departure from flat P1 **along the
slope-line** (1D spline for slope / 2D Coons strip for channel-ridge → point lands on the feature axis at
the extremum); penalties (gradient-divergence, bending) — **terms of the departure score**, not gates.

## Architectural gap: correspondence layer (092)

Between the **contour graph** and the **gradient field** a layer was missing: given a point on the 10 m
isobath — **who is its morphological neighbour on the 20 m isobath?** From this correspondence comes the
gradient direction, Hormann distance, channel/ridge axis. 088 assumes the field is ready, but its **source**
between sparse contours is not formalised. → task **092** (nearest / normal-ray / mutual-nearest
correspondence; slope-line tracing; SSSC TIN-natively; ambiguity at saddles; branch selection at
channels/ridges). This is the foundation layer below 088/090/091.

## Task set

| # | Task | Source | Role |
|---|---|---|---|
| 087 | BPI/TPI as one named k-ring operator (extract duplicate from bank_pit+curvature) | doc3 §7-8, doc2 §1 | consolidation |
| **088** | **Robust gradient field (vertex-based), replace naive per-face** | doc3 §1/§3/§10 + 055 | **root under 1,2,3** |
| **089** | **Robust feature detection on real data (close 064) + thin `BathyFeature` facade** | doc2 | point 3 |
| **090** | **Placement engine: argmax-departure along slope-line (1D spline / 2D Coons strip), penalties as departure terms + visual ablation** | doc1 + author architecture | point 1 |
| 091 | SPIKE: Hormann C1 slope-line reconstruction vs naive P1 (kill-criterion) | doc3 §2 | untested class |
| **092** | **Contour correspondence + slope-lines (source of gradient field: neighbour on adjacent contour)** | doc3 §1/§4/§5 + author | **gap: field source** |
| 093 | Revision of surface/refine method zoo (extract measured negatives/dead code) | author request | anti-tangle |

Dependencies: **092** (correspondence) — foundation layer, feeds 088/090/091. 087, 088 — foundation.
089 ← 087+088. 090 ← 092+088+089(+087). 091 ← 092+088+083. 093 — independent.

## Rejected (recorded so we don't revisit)

- **Rasterize TIN to a temporary grid** (doc2 "rasterize to temporary regular grid") — direct
  violation of C2; all metrics are already TIN-native, raster not needed even as scratch.
- **QuadGridFill / QuadPatch / Coons-UV sampling** (doc1) — C2 + no "quad" structures in leadline
  (grep: only a transit pair in `ddt.cpp`); Coons is already per-triangle and does not beat P1 (043).
- **god-classes** `BathymetricFeatureDetector` (12 deliverables) and `PointInsertionPlanner`
  (PQ + 6 CandidateKind + 8 weights) — one-responsibility / commit limits / YAGNI / 0-new-
  abstractions. The weights idea revives in 090, but as an **ablation tool**, not an engine.
- **SSSC as a raster DEM generator** (Ardiansyah-Yokoyama 2002) — rejected (raster, C2). BUT its
  *concept* of "chain of nearest steepest segments" is reused TIN-natively in **092** as one
  slope-line tracing method (lineage, via DCEL, without grid fill).
- **mean/Gaussian curvature** (doc3 §9) — duplicate of committed plan/profile curvature without gain.
- **spline-t float edge split** (doc1 Cand 1) — reopens the measured dead-end `refineSliversInterior`.
- **DBSCAN ridge/valley**, **Vec3-float positions** — off-pattern / against C3.

## Clean-room

No trip-wires — all keeper methods are public (Mancinelli-Livesu-Puppo 2019; Evans 1980 /
Zevenbergen-Thorne 1987; Wardetzky 2007 / Meyer-Desbrun-Schröder-Barr 2003; Hormann-Spinello-
Schröder 2003; TPI Weiss 2001 / BPI Lundblad-Wright 2006). The only mine — do not vendor
Triangle/Shewchuk code (we take the method, CDT is our own) — observed.
