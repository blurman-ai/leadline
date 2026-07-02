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
