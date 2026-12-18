# 194 — Typed-wall crossing reconciliation

> **Closed 2026-12-18 as done: the CATSLC 4 linear-pier filter shipped; the fresh typed corpus `data-local/crossband_typed_194` has 0 crossings on all 7 coarse charts including AU439145 (handoff 2026-12-15), and `leadline densify AU439145` runs (#216 runtime table).**

- Stage: 4 (input geometry / CDT boundary)
- Module: INGEST / CDT / WALLS / VALIDATE
- Complexity: hard — all 27 AU439145 crossing pairs, exact integer geometry, chart-semantics decision, crossing_audit diagnostics, synthetic fixtures, real typed AU439145 smoke
- Depends on: #129, #133, #192 item 1 typed walls
- Blocks: #170 authoritative typed-wall promotion evidence
- Wave: corrective, alongside #192
- Touches: tools/crossing_audit.cpp, possible CDT/input-assembly code, tests/fixtures, DECISIONS.md, GLOSSARY.md, STATUS.md
- Executor: agent; author decision only if reconciliation is semantic/product rather than clearly implied minimal repair
- Filed: 2026-12-09
- Start date: 2026-12-09
- Status: **in progress — CATSLC 4 linear-pier decision implemented; AU surface smoke and closure review remain open**

Audience for this report: the author, who owns typed-wall semantics, and the #170 executor, who needs to know why AU439145 was crossing-blocked and what the implemented filter changes.

## Goal

Unblock typed AU439145 without hiding chart evidence: classify every crossing constraint pair introduced by typed `SLCONS` quays, inspect representative geometry, and implement only the smallest deterministic reconciliation that follows clearly from project constraints. If the correct reconciliation is a semantic/product choice, stop with `needs-author` and a decision matrix.

## Evidence inputs

Typed input audited here:

- chart: `data-local/crossband_typed/AU439145.chart` (symlinked to the #170 worktree copy), SHA-256 `664ecc8229c29e4e4dae1379acde01a9e8186b3f3c704fe92f69f5b7e0f766b5`;
- raw source: `data/enc/crossband/AU439145.000`, SHA-256 `cd807685127b91662598f96e6546e50f85b31d623588173b9aedf6a2797cb205`;
- chart scale: `scaleX=2065.814425`, `scaleY=2066.115702` integer units per metre; one grid unit is about 0.484 mm.

Public chart semantics used:

- IHO S-57 Appendix A, chapter 2, attribute CATSLC (`31ApAch2.pdf`, clause 2.84): CATSLC 4 is “pier (jetty)”, defined as a long, narrow structure extending into the water; CATSLC 15/16 separately distinguish solid-face and open-face wharves;
- the same document, attribute WATLEV (clause 2.187): WATLEV 1 is partly submerged at high water, WATLEV 2 always dry;
- IHO S-57 Appendix B.1 Annex A (UOC 4.3.0), clauses 4.5 and 4.5.2: COALNE/SLCONS form the boundary of land; SLCONS may be point, line, or area and should be broken into constituent parts by CATSLC/WATLEV.

These sources do not say that every zero-width CATSLC 4 LineString is a vertical seabed wall through which depth contours cannot pass. They also do not say the opposite. That gap is the author decision.

## Classification artifacts

All 27 rows are classified in machine-readable form:

- [au439145_contour_wall_classification.tsv](../glm/194_wall_crossings/au439145_contour_wall_classification.tsv) — 24 contour×wall rows;
- [au439145_wall_wall_classification.tsv](../glm/194_wall_crossings/au439145_wall_wall_classification.tsv) — 3 wall×wall rows;
- [AU439145_crossing_audit_post192.log](../glm/194_wall_crossings/AU439145_crossing_audit_post192.log) — current `tools/crossing_audit` detail/count output;
- [typed_seven_crossing_brief.txt](../glm/194_wall_crossings/typed_seven_crossing_brief.txt) — seven-coarse-chart crossing counts.

Measurement method: proper crossings are exact integer predicate results. Crossing positions along segments are exact rationals; metre lengths/distances are derived through the chart's anisotropic integer-to-metre scale and are diagnostic output only. Contour chains are exact endpoint-connected components. SLCONS provenance rows were matched back to the raw S-57 geometry by exact integer polyline equality; all matched chart quay polylines are exact, so these crossings are not ingest quantization artifacts.

Column note: `endpoint_distances_m_feature1end1_feature1end2_feature2end1_feature2end2` is distance from each feature's own segment endpoints to the opposite crossing segment. `near` labels use a descriptive 5 m visual-inspection bin, not a geometric tolerance.

## Contour×wall classification (24 pairs)

Feature types:

- all 24 are `DEPCNT × QUAY`;
- levels: 14 at 0 m, 9 at 2 m, 1 at 5 m;
- every crossed quay is CATSLC 4 (`pier/jetty`), source geometry `LineString`;
- every contour-crossed CATSLC 4 line has WATLEV 2 (`always dry`);
- no contour-crossed wall is CATSLC 5 or 6;
- the 24 pairs involve 16 distinct quay records and 18 distinct crossed quay segments.

Geometry:

- all 24 crossings are proper crossings under exact integer predicates; none is a shared-endpoint join;
- both endpoints of every crossed contour segment have degree 2 in their contour level: even when a crossing is close to a contour vertex, that vertex is an interior chain vertex, not a chain terminus;
- distance from crossing to contour segment end: 1 pair under 1 m, 12 pairs 1–5 m, 9 pairs 5–20 m, 2 pairs at least 20 m; maximum 119.327 m;
- distance from crossing to wall segment end: 2 pairs under 1 m, 2 pairs 1–5 m, 15 pairs 5–20 m, 5 pairs at least 20 m; maximum 116.261 m;
- crossed contour segment length total is 883.531 m (24 distinct segments), out of 3,070,571.891 m of DEPCNT line length in the typed chart (0.0288%);
- crossed contour lengths by level: 532.563 m at 0 m, 331.943 m at 2 m, 19.022 m at 5 m;
- unique contour-crossed quay segment length is 1,616.966 m.

Contour-chain termination:

- no crossed contour chain terminates on the crossed quay itself;
- nearest chain-end distance to the crossed quay is at least 34.085 m in every case; measured by row, only 5 rows are below 50 m, and 19 rows are 67 m to 12.9 km away; measured by distinct chain, only 1 chain is below 50 m;
- the 24 rows belong to 15 distinct contour chains; 9 of those chains have an end exactly on some wall constraint, 2 end 32–40 m from any wall, and 4 end 54–110 m away. Of the 9 chains with exact wall incidence, 5 have an exact endpoint on a different quay, so contour/wall incidence at shared endpoints is chart-native; proper crossing in a chain interior is the different case at issue;
- therefore these are chain-interior pier/contour intersections, not contours intentionally terminating at the pier.

Visual inspection:

- `A_dense_quays`: multiple straight red quay/pier lines project into the harbour and cross nested blue/cyan contours in their interiors. The pattern repeats across several adjacent piers; it is not one anomalous coordinate.
- `B_southwest_quay`: long straight pier lines cross curved 0 m contours away from contour chain termini.
- `C_long_wall_mid`: a long pier crosses two generalized contours that continue on both sides.
- `D_two_quays`: two separate pier lines cross the same local contour system; both are chain-interior crossings.
- `E_long_quay_endpoint`: crossings can be close to contour vertices, but those vertices are degree-2 interior vertices.
- `pair2` and the isolated windows: the same finger-pier pattern occurs outside the dense harbour cluster. In pair 2 the pier ends about 1 m beyond the crossed 0 m isobath, so “near the wall endpoint” does not mean a bad endpoint join; it is exactly where the pier tip happens to lie relative to the isobath.
- gate images are local/untracked under `gates/194_au439145_*.png`; the table's `visual_window` column names the window for every row.

## Wall×wall classification (3 pairs)

All three are proper `COASTLINE × QUAY` crossings, not overlaps. The quay is again a CATSLC 4 LineString pier in each case. They are clustered pier-root T-joins encoded as slight crossings: the pier root extends past the coastline by a few metres instead of ending exactly on it.

| pair | crossing | quay source | crossing-to-end distances | whole-line endpoint evidence |
|---:|---|---|---|---|
| 25 | `COASTLINE:w251:s271 × QUAY:w316:s0` | SLCONS row 10, CATSLC 4, WATLEV 1 | coastline 0.554 m; quay 3.616 m | quay end nearest coastline is 3.520 m away; root overshoots by about 3.5 m |
| 26 | `COASTLINE:w251:s384 × QUAY:w315:s0` | SLCONS row 9, CATSLC 4, WATLEV 1 | coastline 2.110 m; quay 6.372 m | quay end nearest coastline is 6.350 m away; root overshoots by about 6.4 m |
| 27 | `COASTLINE:w310:s252 × QUAY:w345:s0` | SLCONS row 63, CATSLC 4, WATLEV 2 | coastline 0.688 m; quay 2.872 m | quay end nearest coastline is 2.872 m away; root overshoots by about 2.9 m |

The visual window `F_wallwall_north` shows the first two as red pier roots crossing the black coastline and stopping just inland. Pair 27 is the same configuration in the dense harbour window. These are near-endpoint topological joins, unlike the contour×wall chain-interior crossings. They are still proper crossings, so the current CDT correctly rejects them.

## Evidence quantities

Quantities needed by the decision matrix:

- direct crossed contour evidence: 883.531 m in 24 segments; deleting whole crossed segments would discard at most 0.0288% of total DEPCNT length, concentrated entirely in harbour/pier areas;
- unique crossed wall segments across all 27 pairs: 24 segments, 2,144.495 m total — 2,020.271 m quay plus 124.224 m coastline;
- distinct wall records involved in all 27 pairs: 19 quay records plus 2 coastline records;
- involved quay record length: 2,447.384 m, 20.0% of the chart's 12,230.927 m of ingested quay line length;
- all CATSLC 4 LineString quays in AU439145: 56 of 64 quay records, 5,945.678 m of 12,230.927 m (48.6%); all 56 lack HORWID;
- all CATSLC 4 quays of any geometry: 61 of 64 records, 10,807.286 m (88.3%);
- coastline total in chart: 539,442.219 m; the two involved coastline records total 11,489.383 m (2.13%), but the directly crossed coastline segments total only 124.224 m;
- snap-rounding every exact rational crossing point to its nearest integer grid point would move it by at most 0.466 grid units on either axis and at most 0.609 grid units Euclidean, i.e. under 0.000295 m; that is numerically inside the one-cell bound discussed by v2-relax, but using it would still pull deferred snap-rounding forward while BRIEF is unamended;
- if a snapped crossing became one shared node under current `cdtInputFromChart`, wall ownership would pin that node at quay dry depth −3 m while the contour expects 0/2/5 m positive-down depth. The vertical conflicts are 3 m for the 14 crossings at level 0, 5 m for the 9 crossings at level 2, and 8 m for the 1 crossing at level 5.

## Reconciliation decision matrix

| option | evidence discarded or displaced | exactness / determinism | implementation scope | unresolved semantic choice | assessment |
|---|---|---|---|---|---|
| keep current hard failure | no input geometry altered, but all downstream surface evidence from AU439145 is unavailable | exact and deterministic now | none | none | correct safety behavior, not a reconciliation |
| wall-precedence clipping/trimming of contours | up to 883.531 m contour if whole crossed segments are removed; less if trimmed, but the trim side/width is undefined; wall×wall roots also need a loser | exact only if new endpoints are integer/snapped; deterministic if a precedence rule is chosen | small/medium locally, but touches immutable originals and evidence retention | whether the pier really overrides the contour, and on which side/width; whether CATSLC 4 is a vertical obstruction | not clearly implied; numerically small loss but semantically arbitrary |
| snap-round intersection insertion under the deferred snap-rounding/v2-relax design | horizontal displacement under 0.000295 m per crossing; no horizontal evidence dropped; under current single-node assembly it displaces vertical contour evidence by 3/5/8 m at shared nodes | integer output and exact predicates possible; deterministic ordering possible | deceptively small geometrically, but current input assembly deduplicates exact coordinates and lets the wall own depth | whether contour and wall genuinely share one z node; whether contour terminates, passes underneath, or is masked | not a valid minimal repair without a vertical-wall ownership decision |
| full arrangement support with duplicated/two-z wall topology | no horizontal evidence needs to be dropped; vertical evidence can be represented honestly if duplicated/side-dependent semantics are designed | compatible with exact integer predicates after snap-rounding; deterministic but complex | large: arrangement, split topology, duplicated vertices or side-dependent wall field, ingestion/consumers/tests; overlaps the deferred snap-rounding design space in BRIEF §8.1–8.2 | same semantic question, now explicit in the data model; also scope expansion beyond a local repair | technically honest long-term route, not a minimal #194 repair |
| ingest filtering: drop CATSLC 4 LineString piers from hard constraints | all such piers in AU: 56/64 records and 5,945.678 m (48.6%) of quay line evidence removed as wall constraints; filtering only currently involved records removes 19 records / 2,447.384 m but is crossing-dependent and unstable | simplest exact deterministic behavior if done by static feature type | small in ingest, large in meaning | whether CATSLC 4 LineString piers are hard vertical seabed walls at all | a product/chart-semantics decision; must not be done silently |
| downgrade CATSLC 4 LineString piers to non-wall evidence | no source evidence need be deleted if retained in a separate layer, but it no longer constrains the seabed | exact and deterministic if type-based | medium: chart format/consumer semantics must distinguish evidence classes | same as above, plus what “non-wall evidence” means in surface construction | possible author-defined hybrid; not implied by current DECISIONS |

## Why no implementation is justified yet

The geometric part is easy: all intersections can be snap-rounded well inside the numeric one-cell bound discussed by v2-relax. That does not make the operation currently licensed: BRIEF still defers snap-rounding, and the blocking part is semantic/product scope, not computational.

1. Every contour crossing is a CATSLC 4 LineString pier. S-57 defines such a pier as a long narrow structure extending into the water. The S-57 remark says CATSLC encodes usage. Values 15/16 do distinguish solid-face and open-face wharves, but neither value occurs in these crossings; CATSLC 4 by itself does not establish whether water circulates underneath.
2. The AU CATSLC 4 LineStrings carry no HORWID. The chart therefore does not give a zero-width line enough footprint information to decide where a depth contour is obstructed, terminated, or passes beneath/around the structure.
3. Current input assembly has one node per exact plan coordinate and lets wall ownership overwrite depth at shared nodes. Naively inserting intersection nodes would therefore distort the charted constant-depth contour line by 3–8 m at exactly the crossing points, even though original contour vertices themselves remain fixed. BRIEF Stage 2 calls for duplicated two-z wall vertices, but #192 records that production `densify`/`tension` do not have that topology. Adding it together with arrangement nodes is an architecture decision, not a local snap fix.
4. Wall-precedence clipping chooses the pier over the contour without evidence that this is the right chart semantics for CATSLC 4. Ingest filtering chooses the contour over the pier and discards up to 48.6% of AU quay line evidence as hard constraints. Neither follows uniquely from BRIEF.md, DECISIONS.md, or the public S-57 text.
5. The wall×wall crossings look like independent-generalization root overshoots and are more clearly repairable by a join/arrangement rule, but repairing only those three cannot unblock AU439145 while the 24 contour×wall semantics remain undecided.

This is a genuine evidence/semantics contradiction, not a domain-obvious engineering call. Per the ticket constraint, no author decision is invented here.

## Author decision requested by classification

The classification phase asked the author to settle these linked questions before implementation:

1. **Hard-wall class.** Should zero-width CATSLC 4 LineString piers be hard vertical seabed/wall constraints, non-wall chart evidence, or excluded from hard constraints while CATSLC 5/6/15/16 remain hard?
2. **Contour interaction.** If they remain hard, what does a depth contour do at the pier line: terminate at it, clip on a defined side, pass underneath/through as independent evidence, or interact only with an area/width model?
3. **Vertical topology.** Should #194 implement full duplicated/two-z wall topology at arrangement nodes, or is a narrower ownership rule enough for the first unblocking patch?
4. **Pier-root joins.** At coastline/quay proper crossings, is the coastline authoritative, the pier root authoritative, or should both be split at a snap-rounded shared arrangement node?
5. **Scope.** Is the intended #194 patch a local deterministic reconciliation sufficient for AU439145, or the first increment of full arrangement support? If arrangement machinery is used, decide explicitly how much of BRIEF §8.1–8.2 is being pulled forward from deferred work.

Only after those answers exist is there a smallest implementable semantics whose tests can mean something.

## Author decision implemented (2026-12-09)

The author settled the hard-wall class for the AU-blocking evidence: zero-width CATSLC 4 linear piers are most
likely pile-supported/open structures and must be ignored as hard wall constraints. The implemented rule in both
active typed S-57 ingest paths (`tools/enc_to_chart.py`, `tools/ingest_s57.py`) is:

- CATSLC 4 `LineString`/`MultiLineString` parts are not emitted as `WALL` records;
- CATSLC 5/6 remain hard-wall input unchanged, as does CATSLC 4 polygon/area geometry because the decision is
  explicitly scoped to zero-width linear piers;
- ingest diagnostics print `ignored_open_pier(rows=... lines=...)` rather than silently dropping the features;
- no arrangement support, crossing insertion, clipping, moving, snapping, or CDT semantic change was added.

Regression/evidence:

- `tests/s57_slcons_test.py` pins CATSLC 4 linear rejection, CATSLC 4 area preservation, CATSLC 5/6 acceptance,
  and unsupported-CATSLC rejection; it is registered as ctest `s57_slcons_filter`.
- Worktree-local typed conversion `data-local/crossband_typed_194/AU439145.chart` (gitignored) reports
  `slcons=8 ignored_open_pier(rows=56 lines=56)` and `collapsed=0`. The raw AU inventory has exactly 56
  representable CATSLC 4 LineString parts, 5 CATSLC 4 polygon rings, and 3 CATSLC 6 wall-candidate parts, so the
  8 emitted walls are the preserved non-linear CATSLC 4 plus CATSLC 6 input rather than hidden CATSLC 4 lines.
- `crossing_audit data-local/crossband_typed_194/AU439145.chart` prints `crossing pairs: 0` over 277,385
  constraint segments, versus 27 in the pre-filter typed chart.

This removes `needs-author` for the hard-wall classification point. Questions about full arrangement/two-z
topology remain future architecture only; they are not needed for this filtered input class. The ticket stays
open for surface smoke/closure review, not for another semantics decision.

## Validation performed

Classification-phase validation:

- Configured this worktree Debug with `LEADLINE_BUILD_LABS=ON` and built only `crossing_audit` with `-j4`.
- Pre-filter `crossing_audit --brief` over the seven typed coarse charts reported: AU439145 27; JP34NC8G,
  GR3CFQQK, GR4APP12, US3EC08M, NO3B1208, JP44MONC all 0.
- Detailed pre-filter AU439145 audit reported exactly 14 `DEPCNT@0 × WALL`, 9 `DEPCNT@2 × WALL`,
  1 `DEPCNT@5 × WALL`, and 3 `WALL × WALL` pairs.
- Debug `leadline_tests` and `gallery_profile_parity` passed then: 2/2 ctest tests, 110.29 s.

Post-decision validation on this branch:

- Debug configured with `LEADLINE_BUILD_LABS=ON`; `leadline`, `leadline_tests`, and `crossing_audit` built with `-j4`.
- Full ctest passed 3/3 in 110.31 s (`leadline_tests`, `s57_slcons_filter`, `gallery_profile_parity`); after the
  final helper guard for non-wall geometry, `ctest -R s57_slcons_filter` passed again.
- `python3 -m py_compile` passes for `tools/s57_slcons.py`, `tools/enc_to_chart.py`, `tools/ingest_s57.py`, and
  `tests/s57_slcons_test.py`.
- Worktree-local `tools/enc_to_chart.py` conversion of AU439145 reports `slcons=8`,
  `ignored_open_pier(rows=56 lines=56)`, and `collapsed=0`; the legacy `tools/ingest_s57.py` path reports the same
  ignored row/line accounting. Both output charts contain 311 `COASTLINE` and 8 `QUAY` wall records.
- `crossing_audit data-local/crossband_typed_194/AU439145.chart` prints `crossing pairs: 0` over 277,385
  constraint segments.
- No shared `data/enc/crossband` input or typed chart was overwritten; regenerated outputs are only in gitignored
  `data-local/crossband_typed_194/`.

## Definition of Done

- [x] A reproducible classification table covers all 27 AU439145 pairs, with no inferred rows.
- [x] Representative crossing geometry is rendered or otherwise directly inspected and described.
- [x] The four reconciliation options are compared by evidence discarded/displaced, implementation scope, exactness, determinism, and effect on immutable originals.
- [x] Either the smallest justified deterministic repair is implemented, or the ticket returns `needs-author` with a decision matrix because the choice is semantic/product. **Result: classification returned `needs-author`; the author then chose CATSLC 4 linear-pier filtering, implemented above.**
- [ ] If implemented: exact-predicate/unit tests; synthetic crossing fixture(s); typed AU439145 smoke reaches surface construction; crossing_audit before/after is recorded; the other six typed coarse charts remain unchanged unless semantics genuinely affect them.
- [x] No promotion/default behavior changes.
- [x] Debug build and relevant tests pass.

## Rules

Work in branch `t/194-wall-crossings` in this worktree. Commit and push with `git push -u origin HEAD`; no force-push, no master, no PR, no subagents. Build Debug with at most `-j4`. Do not rerun the full #170 corpus; #170 owns that after AU is unblocked. Do not invent author decisions.

## Backlog hygiene placement (2026-12-09)

Moved from `new/` to `wip/` in the 2026-12-09 hygiene pass because the classification phase is merged and the ticket was actively waiting on the author semantics decision recorded in this file. That wait ended with the author decision implemented above; the wip placement is still not closure because surface smoke and closure review remain open.

## Finding from the #195 contour-hinge study (2026-12-13)

The filter is merged, but the typed corpus was never regenerated with it. The copy that worktrees link
(`data-local/crossband_typed/AU439145.chart`, real directory `.worktrees/170/data-local/crossband_typed/`,
SHA-256 `664ecc8229c29e4e…`, 375 `WALL` records: 311 `COASTLINE` and 64 `QUAY`) predates it: `crossing_audit`
reports the same 27 pairs as the pre-filter audit above, and `crossband_bench` aborts on every AU439145 pair
for `naive` and `canonical` alike (`delaunayConstrained: crossing constraints unsupported`, exit 134). The
worktree-local `data-local/crossband_typed_194/` validated above no longer exists. Regeneration, the check of
the other typed charts and the three unmeasured corpus pairs are #196; its second checkbox is this ticket's
open item "typed AU439145 smoke reaches surface construction".
