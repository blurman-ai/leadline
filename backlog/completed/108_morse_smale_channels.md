# 108 — Channels/ridges from Morse-Smale separatrices (connected network), NOT from plan curvature

- Stage: 4 (geomorphology) — feature classifier definition
- Module: GEOMORPH
- Complexity: hard
- Depends on: 028 (Morse critical points + traceNetwork exist), 083 (contour skeleton/medial), 027 (flow-accum + slope-area classifyChannels)
- Related / fixes: #103 (feature classifier; coherence filter feature_coherence — is a patch, see below)
- Blocks: honest "Classifier" layer in gallery (106)
- Start date: 2026-07-02

## Status
WIP (started 2026-07-02, after #113 mapped the substrate). Created from review with author (2026-06-26): author saw
in 3D viewer that **channels are scattered across map where no channels exist**, and asked "search sources for how
to define channels — you missed it". Research confirmed: missed. Implementation option chosen by author — **C
(Morse-Smale)**.

### Landscape re-check (2026-07-02, before coding) — the gap is NOT "build separatrices"
Verified by grep + reading `thalweg.h`: the separatrix tracer ALREADY exists and is NOT the missing piece.
- `traceNetwork` already traces, from each saddle, steepest-descent-to-pit (channel) and steepest-ascent-to-peak
  (ridge) edge arcs; `traceNetworkPruned` (type-gate) and `pruneBySignificance` (drainage/dispersal-area) already
  prune; `smoothNetwork` already does non-dispersive face tracing. So commit-1 "build separatrices" would DUPLICATE
  existing code — do NOT.
- **The real gap #1 (wiring):** `classifyFace`/`classifyAll`/`classifier_scene` do NOT consume the separatrix
  network — the classifier still labels Channel/Ridge per-face by `classifyCorridor` (the scatter the author saw).
  The connected network exists but never reaches the labels. Wiring it in is the core fix.
- **The real gap #2 (persistence):** no topological persistence cancellation exists anywhere (pruning today is by
  drainage-area, not persistence). This is where #113's `merge_tree` substrate (commit 57cb89e) feeds in directly:
  the merge tree gives the saddle↔extremum persistence pairing that Edelsbrunner-2003 / Bremer-2004 cancel by.
- Revised plan therefore: (1) exercise existing `traceNetwork`/`Pruned` on analytic + real, judge quality;
  (2) bind the network to faces → Channel/Ridge and wire into `classifyAll` (corridor → areal background only),
  GATE on /view (connected, no scatter); (3) add persistence cancellation driven by `merge_tree` if drainage-area
  pruning leaves noise; (4) remove/trim #103 coherence patch. Substrate for (3) is #113 Stage A.

### Step-1 exercise (2026-07-02) — RESULTS: tracer is directionally right, drainage-area pruning is the weak link
Ran `thalweg_render` (traceNetworkPruned + smoothNetwork) on analytic + real US3AK1DM; `thalweg_probe` for raw
ridge census. (2D renders were throwaway scratch, not gates — author's gate stays /view.)
- **US3AK1DM** (vertices=32780): raw `traceNetwork`=1756 → `traceNetworkPruned`=**179 arcs** (C=160, R=19), vs
  corridor **4541 Channel faces (6.9%)**. (+) Features confined to real relief — the big smooth slope carries NO
  channels, so the author's original complaint (scatter on smooth slopes) is GONE. (−) 160 channel arcs is
  *hundreds*, not the DoD's "units to tens"; arcs are short/fragmented.
- **Analytic**: raw=48 → pruned=4 (C=4, R=0). Channel arcs fragmentary (4 short segments, not one thalweg down
  the S-valley). `thalweg_probe`: 24 RAW ridges exist, ALL pruned to 0 — most are short (n≤2), channel-adjacent
  (low axisMin) spurious "ridge climbs channel wall" fragments (correct to cut), and the analytic banks are domes
  (→ Peak/Bank via classifyCritical, not elongated Ridge), so R=0 is plausibly OK on THIS fixture — but it proves
  the dispersal-area gate is all-or-nothing on ridges.
- **Verdict:** drainage/dispersal-area pruning is directionally right (kills slope scatter) but (a) insufficient
  (leaves 160 arcs, not tens) and (b) the wrong primitive — it zeroes ridges. **Persistence cancellation (#113
  merge_tree; Edelsbrunner-2003 / Bremer-2004) is LOAD-BEARING, not the conditional step-(3) — it is needed to
  consolidate 160 fragments → tens of connected thalwegs and to retain a significant crest instead of zeroing it.**
- **No new `morse_smale.{h,cpp}` for "build separatrices"** (would duplicate `traceNetwork`, per re-check). The
  persistence layer extends `thalweg` / a thin persistence module reusing `traceNetwork` + `floodMergeTree`.

### Commit 1 (2026-07-02) — DONE, uncommitted: `persistentNetwork` (persistence-cancelled network)
Author picked "persistence first" (clean before wiring). Added `persistentNetwork(tin, dcel, minPersistence)` to
`thalweg.{h,cpp}` (reuses `traceNetwork` + `floodMergeTree` from #113; no new file, no `morse_smale.cpp`).
- **Key finding while tuning:** neither a per-arc filter (terminal-extremum persistence, nor arc depth-span)
  collapses to "tens" — MANY cols pour into ONE deep basin, so each yields a high-persistence/high-span arc
  (terminal-persistence: 565 arcs @7m; arc-span: 258 @14m). The right primitive is the **simplified Morse-Smale
  complex**: keep ONE representative arc (main stem = deepest col→pit) **per significant merge-tree branch**.
  That is exactly the persistence cancellation, and its count = the significant-branch count.
- **US3AK1DM**: raw 1756 → **persistentNetwork 29 arcs @frac0.05/7.0m (23 C, 6 R)**, 13 @frac0.10/14m. Sig
  basins=40@0.05 / 17@0.10. Gate render: connected thalwegs in the valleys, smooth slope clean (no scatter).
  Coverage gap noted: arcs (23) < sig basins (40) — some significant pits are not a raw-arc terminus (merge-tree
  seedFace vs classifyCritical pit mismatch); acceptable for "tens", revisit if the gate wants fuller coverage.
- **Analytic**: 1 channel + **2 ridges** (ridges RESTORED vs traceNetworkPruned's 0). Invariant test
  `thalweg_persistent_channel_survives`: surviving channel is **0.64 m off the channel axis** (on the trough,
  not across) + fan collapsed; `_monotone_in_threshold` (higher thr cancels more, main survives) + `_deterministic`.
  All 310 tests pass, clang-format clean, full build OK.
- **threshold = frac × depth-range** (tool arg; default 0.05). Absolute `minPersistence` (m) is the core API;
  frac→abs conversion lives in the caller. Final default to be settled at the /view gate after wiring.
- Gate tool: `thalweg_render [<chart>|-] [frac]` now runs `persistentNetwork` (frac>0) with a sig-branch DIAG line;
  frac<=0 = legacy type-gate trim. Note: core add ~80 lines in thalweg.cpp (> the 50/commit guideline; one
  cohesive algorithm — flagged, not split).
- **Next (commit 2):** bind `persistentNetwork` arcs → faces → Channel/Ridge; wire into `classifyAll` (corridor →
  Slope/Flat background only); GATE in /view. Then commit 3: trim #103 coherence patch.

### Commit 2 (2026-07-02) — DONE, uncommitted: wired network into `classifyAll` (scatter GONE)
`classifyAll` (feature_support.cpp) now: (1) `networkFaceMarks` = faces incident to `persistentNetwork`
thalweg/ridge vertices (1-ring fans via `af.incident`, a 1-2 face corridor) → Channel/Ridge; (2) any corridor
Channel/Ridge NOT on the network → demoted
to Slope/Flat (plan-curvature scatter); (3) dropped the `coherentFeatureLabels` (#103) call — network is
connected by construction (this begins commit 3). Threshold `kPersistenceFrac=0.05` × depth range (tunable at
gate). Census diagnostic added to `emitClassifierScene` (stderr, keepable single-source).
- **US3AK1DM** (gallery-export, 65529 faces): **Channel=662, Ridge=188** (was corridor **4541 / 6.9%** → now
  1.3%, connected corridors not speckles); Bank=2287, Pit=135, Slope/Flat background. Analytic default /view scene
  (642 faces): Channel=13, Ridge=50 (visible; the thin line-crossed binding gave only 1 channel face — too faint,
  hence the vertex-fan widen). 310 tests pass, clang-format clean, full build OK.
- **Honest caveat (for the /view gate):** the persistence main-stem arcs are SHORT on real rough seabed (median 4
  vertices, max 8) — steepest-descent from a col hits the nearest local pit fast, so thalwegs read as short stubs
  at valley bottoms, not long flowing lines. Longer thalwegs need breaching through minor pits (the #029 carve
  machinery, separate). Binding = precise line-crossed faces (62); could widen to vertex fans (~370) for
  visibility if the gate wants it. Both kill the scatter; which reads best is the author's /view call.
- **Divergence noted:** `tools/inspect_at.cpp` has its OWN local `classifyAll` (line ~475, pre-existing dup) still
  on the corridor+coherence path — so `inspect_at --mapdump` still shows old scatter; only the library
  `classifyAll` (→ /view via classifier_scene) is on the network. Dedup is #110 territory, not touched here.
- **Open for /view gate (author, at a computer):** warmer/colder on (a) short stubs vs wanting fuller/longer
  thalwegs, (b) threshold (62 faces @0.05; lower→more), (c) binding width (thin line vs vertex fan). Then commit 3:
  formally remove/trim #103 `feature_coherence` (decide keep-as-safety-net at the gate).

## Problem (what is wrong now)
Classifier (`classifyFace` → `classifyCorridor`) marks Channel/Ridge **per-face by sign of plan curvature**
(Wood 1996) + local closure profile. On real TIN this is noisy: census US3AK1DM — Channel **4541
(6.9%)**, 75% of components ≤3 faces (median 2). This is not channels, this is noise of second differences. Patch
`feature_coherence` (#103, demout small/non-elongated components) reduced to 2.0%, but treats SYMPTOM.

## Literature verdict (per-face curvature — wrong primitive; verbatim)
- **Wood 1996** (PhD, Univ. Leicester, hdl 2381/34503): strict per-face curvature rule gives
  surface "almost entirely of interlaced channels and ridges" — EXACTLY our scatter.
- **Passalacqua et al. 2010** (GeoNet, JGR Earth Surf. 115:F01002, 10.1029/2009JF001254): raw curvature threshold gives
  "isolated strongly concave patches from inaccurate 2-difference on noisy data".
- **Tarboton, Bras & Rodríguez-Iturbe 1991** (Hydrol. Process. 5(1):81-100, 10.1002/hyp.3360050107):
  local operator (Peucker-Douglas) "has no physical basis and requires smoothing".
Curvature is necessary-but-insufficient: "does section look concave" vs "is valley connected here".

## What was chosen: C — Morse-Smale separatrices (connected by construction, TIN-native)
Thalweg/channel = **descending separatrix (saddle→pit)** of Morse-Smale complex; ridge = **ascending
(saddle→peak)**. These are 1-cells of the complex — **connected arcs by construction**, with **persistence pruning**, which
removes noise WITHOUT breaking connectivity. Perfect for noisy/meandering input and fits existing
Morse critical points (commit b01db05).
- **Maxwell 1870** (Phil. Mag. 40(269):421-427, 10.1080/14786447008640422) — classical source: stream lines /
  watersheds = slope lines through saddles.
- **Peucker & Douglas 1975** (CGIP 4(4):375-387, 10.1016/0146-664X(75)90005-2) — surface-specific points
  (already used for Morse critical points).
- **Edelsbrunner, Harer & Zomorodian 2003** (DCG 30(1):87-107, 10.1007/s00454-003-2926-5) — hierarchical
  Morse-Smale on PL 2-manifold: thalwegs = descending separatrices, persistence cancellation.
- **Bremer, Edelsbrunner, Hamann & Pascucci 2004** (IEEE TVCG 10(4):385-396, 10.1109/TVCG.2004.3) —
  **most TIN-native**: builds/simplifies Morse-Smale DIRECTLY on a triangulated surface;
  persistence-ordered cancellation. Primary source for C.
- **Pfaltz 1976** (Geogr. Anal. 8(1):77-93, 10.1111/j.1538-4632.1976.tb00530.x) — surface network (nodes
  pit/peak/pass, edges channel pit→pass / ridge pass→peak) — GIS equivalent of the Morse-Smale graph.

## What already exists in code (reuse, don't reinvent)
- **src/geomorph/thalweg.{h,cpp}** (028): `classifyCritical` → CriticalPoint{Pit/Peak/Saddle}; `traceNetwork`
  (network tracing); `smoothNetwork`. Morse points and tracing ALREADY exist — C extends separatrices
  from saddles + persistence pruning.
- **src/geomorph/skeleton.{h,cpp}** (083): typed medial axis (channel/ridge/transit) — independent
  connected detector; cross-check/ensemble with Morse.
- **src/geomorph/flow_accum.{h,cpp}** + **channel_init.{h,cpp}** (027): slope-area `classifyChannels`
  (Montgomery & Dietrich 1992) — connected flow detector; census already gives **310 (0.5%)** vs corridor 4541.
  Alternative/complement to C; keep as cross-check.
- **predicates** (orient2d exact) — robust steepest-descent exit edge selection.

## Nuance "bottom" (also from sources)
Underwater flow accumulation does NOT mean discharge (no precipitation): on bathymetry this is **topological
connectivity/thalweg tracer**, not runoff. Maritime literature (BPI/BTM — Lundblad et al. 2006,
10.1080/01490410600738021; Walbridge et al. 2018, 10.3390/geosciences8030094) relies on position-index +
medial axis. So for bottom **Morse-Smale/medial — primary** connected thalweg; slope-area — as
connectivity cross-check, not "runoff-based channel". Sign: elevation = −depth (thalweg = low = max depth),
catch with 5/16-point check ON features (sign-bug 028).

## What to do
- **GEOMORPH/morse_smale** (new file, e.g. `src/geomorph/morse_smale.{h,cpp}`): from `classifyCritical`
  (saddles/pits/peaks) build separatrices: from each saddle two steepest-descent arcs to pits (= **thalwegs/
  channels**) and two steepest-ascent arcs to peaks (= **ridges**). Persistence = |Δ depth saddle↔extremum|;
  cancel pairs below persistence threshold (Edelsbrunner 2003 / Bremer 2004), WITHOUT breaking connectivity. Reuse
  `traceNetwork` where possible.
- **Bind to faces/edges**: separatrix arcs run along TIN edges/faces → mark these faces Channel/Ridge
  (for the classifier layer and gallery). Connected network, not scatter.
- **Classifier** (`classifyFace`/`classifyAll`): Channel/Ridge taken from Morse-Smale separatrices; corridor
  plan curvature left ONLY for areal background (Slope/Flat) and as candidate/weight (not as channel definition).
  Pit/Bank — Morse points (as now, b01db05).
- **Remove patch #103**: when channels are connected by construction, `feature_coherence` demotion for Channel/Ridge
  is redundant — remove or keep only as a safety net (decide at gate). Record in DECISIONS.
- **Cross-check**: agreement Morse-Smale ↔ skeleton(083) ↔ slope-area(027) → confidence; divergence →
  uncertain. Census: add row "morse-channels=N" next to slope-area.
- Record iterations in `TIMELOG.md`; references — in DECISIONS.md / GLOSSARY.md (clean-room).

## Commit order (guidance)
1. `morse_smale` separatrices from saddles (descending→pit, ascending→peak) + invariant test on analytic
   (known channel → descending separatrix follows thalweg).
2. Persistence pruning (cancel low-persistence pairs) + test (small bump removed, channel intact).
3. Bind separatrices to faces → Channel/Ridge marks; dump for render. → GATE (no scatter, connected network).
4. Integrate into `classifyAll` (Channel/Ridge from Morse; corridor → background); remove/trim #103 patch.
5. (Opt.) ensemble Morse ↔ skeleton ↔ slope-area + confidence/uncertain.

## Acceptance (DoD)
- **Gate (author, 3D viewer/map):** channels — **connected thalwegs in valleys**, ridges — on crests,
  WITHOUT scatter on smooth slopes; on US3AK1DM "channels" — units to tens of connected arcs, not thousands of speckles.
- **Invariant tests:** on analytic bottom (known channel+bank) descending separatrix from saddle follows
  thalweg (channel faces marked along trough, not across); persistence pruning removes small noise bump without
  breaking main arc; sign (channel↔ridge) correct on REAL feature, not just canonical profile.
- (Project rule: feature exists only with visible gate AND invariant test.)

## Clean-room notes
- All methods public and cited (see above). C = Morse-Smale on PL surface (Bremer 2004) —
  permissive-compatible, own implementation over own DCEL/predicates, without CGAL.
- TIN-only: separatrices along existing TIN; truth — only held-out validation background, not input.
- Determinism: fixed traversal order, ties by index; persistence threshold fixed/from chart.

## Self-check (before showing author)
Does the descending separatrix really follow the trough (not across/down slope)? Did persistence pruning break
a real channel's connectivity? Does channel↔ridge sign match on REAL feature (elevation=−depth; sign-bug 028
only caught on real data)? Do Morse channels roughly agree with slope-area(027) and skeleton(083) — if three
independent methods sharply diverge, something is wrong. The fact that it drew connected lines is NOT proof
they are on thalwegs; cross-check depth structure of 2-3 features by hand.

## Check sounding / triage 2026-07-06 (#117 session; rule: task-needs-check-sounding)

NOTE 2026-07-06 (#117): the persistent network is the designated CASE-2 mechanism (flats/thalweg
stage) — the measured prize is 1.9-5.1 m of missing depth in channel flats (upscale_lab --spots
FLATS table). Also measured: as a Steiner SOURCE on the sparse base mesh it yields only ~6 interior
points (slope lines hug mesh edges) — pointing at the carve/descending-chain integration (029),
not point-scatter, as the consumption path.
CHECK SOUNDING: upscale_lab --spots FLATS rows (mean/max gap waiting) before/after the carve stage lands.

## Author steer 2026-07-06 — consumption path formalized (see #118)

The network's consumption path is #118 bed-lines: persistentNetwork arcs feed Case B
(thalweg on flats) as the line source; the known-boundary channel case (straight
near-parallel DRGARE/wall boundaries, leveled bed) is #118 Case A and does NOT go through
this classifier. Depth along arcs is DEFERRED (#118 Phase Z; ANUDEM monotone descent via
029) — arcs stay pure geometry here. The "longer thalwegs need breaching through minor
pits" caveat (commit 2 above) is exactly #118 Phase Z + carve territory. Lit basis for
line quality: `docs/refs/THALWEG_CHANNEL_ALGO_DIGEST.md` (LTD / geodesic / tree-cleanliness
— reference only, verify anchors).

## Backlog hygiene disposition (2026-12-09)

Closed in `completed/` under the agent-applied #168 triage delegated in DECISIONS 2026-12-09. Verdict: delivered/superseded — the separatrix network was built and wired; direct-veto integration was superseded by the #143 sum-rule fusion architecture, where the same network remains a weighted witness.
