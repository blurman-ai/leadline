# 140 — Channel axis face-set gate: the synthetic centerline must cross exactly OUR channel faces

- Complexity: low-medium — one new thin CLI over EXISTING building blocks (`thalwegFromChart`,
  `skeletonPolylines`, `classifyCorridorProbe`, `locateFace`, `buildLabScene`); no new algorithm is
  designed here. Risk is concentrated in two known geometric weak spots (entrance connectivity,
  offshore tail), both fenced by kill criteria, not by code.

**Status:** completed (backlog hygiene close 2026-12-09) · **Start Date:** 2026-07-18 · **Author decision:** 2026-07-18 ("у нее чёткий критерий: пересечь синтетической
линией грани канала и убедиться, что два множества совпадают; когда будет сделана — вернёмся к #139")
· **Owner:** Sonnet (mechanic; spec + acceptance Fable per docs/RESEARCH_LOOP.md — Sonnet fills the
tables, does NOT write verdicts) · **Blocked by:** nothing · **Blocks:** #139 (its L2).

## 1. Why (context in two paragraphs, no reading required)

#139 established by count: the v2 synthetic chart carries a dredged channel (~700 m long, 80 m wide,
flat bed at 12 m), but (a) the production per-face classifier `classifyFace` labels **0 of its 63
faces** as Channel while putting all 13 of its "Channel" labels on a bank/escarpment 58–375 m away,
and (b) the author confirmed in /view: the channel is recognized at the side of the map, not where it
is. Before #139 can continue (insert bed points along a *recognized* axis), we must be able to
recognize the channel's 2D centerline from chart features alone and PROVE the recognition correct.

The author fixed the acceptance criterion exactly: take the fixture's own analytic centerline of the
channel; intersect it with the TIN; intersect our *recovered* centerline with the TIN the same way;
**the two face sets must coincide** (equivalently: the analytic line crosses ALL faces we claim as
channel-axis faces, and none are missed). This face-set identity is the промер of this task.

## 2. Glossary (self-contained; links are for code, not prerequisites)

- **v2 scene** — the synthetic verification world: an analytic seabed (truth) plus the chart
  fabricated from it. Get both with `buildLabScene("v2")`
  ([src/validate/lab_scene.h](../../src/validate/lab_scene.h)). Its parameters live in
  `VerifSeabedParams` ([src/seabed_verif.h](../../src/seabed_verif.h)).
- **product TIN** — the triangulation of the chart the pipeline actually uses:
  `sc.mesh` from `buildLabScene`. Its triangles are "faces"; face index = position in
  `sc.mesh.tin.ct.mesh.triangles`.
- **analytic centerline** — the fixture's own channel axis, a function x(y):
  `verifChannelAxisX(p, y)` ([src/seabed_verif.h](../../src/seabed_verif.h)). This is ORACLE data:
  allowed ONLY in the промер/report side of the tool, NEVER inside the recognizer.
- **recovered axis** — the chart-only centerline: `thalwegFromChart(chart)`
  ([src/geomorph/skeleton.h](../../src/geomorph/skeleton.h)) builds a support triangulation from the
  chart's depth contours alone (soundings removed → "scaffold"), takes the medial axis of the
  corridors between contours (cited: Thibault–Gold 2000, Prasad 1997 — see docs/ALGO_WIKI.md
  "Contour medial-axis skeleton"), and keeps only the parts lying on deep flat pockets. Returns
  segments; `pruneSkeletonComponents` + `skeletonPolylines` (same header) turn them into clean
  polylines. All coordinates are integer grid units of the chart's quantizer (`sc.mesh.quant`
  converts to world meters).
- **face set of a polyline** — all product-TIN faces the polyline passes through, computed by
  sampling: walk the polyline in ~1 m world steps, map each sample to a face with
  `locateFace(sc.mesh.dcel, gridPoint, hint)` ([src/dcel.h](../../src/dcel.h) area; see
  `pickAtWorld` in [src/validate/point_probe.cpp](../../src/validate/point_probe.cpp) for the
  quantize-then-locate pattern), collect distinct face indices in first-seen order.
- **corridor operator** — the local-shape classifier the production `classifyFace` uses:
  `classifyCorridorProbe` ([src/geomorph/corridor.h](../../src/geomorph/corridor.h)) returns the raw
  numbers behind the label: plan curvature `kc`, probe step, 8 directional closure drops, and the
  label. #139 measured that its Channel label never fires on the dredged cut; this task prints WHY.
- **промер** — the task's verification instrument: a deterministic number the result is judged by.

## 2a. Thalweg vs dredged channel — same axis core, different selection and depth (author steer 2026-07-18)

The author's caution, recorded so this task does not conflate two problems: the THALWEG lineage
(Thibault–Gold 2000) turns flat near-shore triangles into drainage lines; OUR object is a man-made
dredged channel whose corridor on the product TIN is flats ALTERNATING with sounding-anchored deep
faces. The literature does reduce both to ONE axis algorithm — the medial axis of the bounding lines
(drainage skeleton: Thibault–Gold 2000 / Dakowicz–Gold 2002; corridor/polygon collapse to
centerline: Gold–Snoeyink 2001, Haunert–Sester 2008; TIN-native form: Prasad 1997 CAT — our
`contourSkeleton`). The alternation problem is exactly why the axis is built on the soundings-free
scaffold (#120, measured: fairway soundings cut CAT coverage to 4/20 bins on the product mesh), so
Block S inherits the reduction correctly. What does NOT reduce: (1) the pocket SELECTION —
`thalwegOnFlats` was designed for the drainage case ("deep flat pocket") and accepts our dredged
pocket by a load-bearing coincidence, which kill criterion (b) exists to check; the man-made
signature (same-level rim pair + interior soundings deeper than the rim) is the fallback design if it
fails, and that redesign is NOT this task's to make; (2) the DEPTH rule along the axis (maintained
depth from fairway soundings, tolerant of slope-lying soundings) — #139's territory, out of scope
here.

## 3. Deliverable

One new tool `tools/dredged_axis_gate.cpp` (+ its CMakeLists.txt entry, pattern: any `# --- lab:`
block there) printing three blocks, NUMBERS ONLY — no "better/worse/ok" words in the output; the
verdict is written by a stronger model into §6 (canon #100). Everything deterministic: same inputs →
byte-identical stdout (no wall-clock, no randomness, no hash-order iteration).

### Block W — corridor-operator internals (author's item 1)

For each face of the v2 product TIN in THREE populations:
  (a) analytic channel family — `categorizeV2Node` of the face centroid ∈ {Channel, ThalwegAxis,
      Flat} ([src/validate/scoreboard.h](../../src/validate/scoreboard.h); analytic = oracle side,
      legal here because W is diagnosis, not recognition);
  (b) faces the production classifier labels Channel (`classifyAll`,
      [src/geomorph/feature_support.h](../../src/geomorph/feature_support.h));
  (c) analytic escarpment faces (`categorizeV2Node` == Escarpment).
print one line: `W <pop> <face> <cx> <cy> kc=<kc> step=<step> drops=<8 values> label=<featureName>`
using `classifyCorridorProbe` at the face centroid with default `CorridorParams`, and `classifyFace`
for the final label. End each population with its count.
*Self-check of the block:* population (b) count must equal the census `bridge_audit v2` prints
(Channel=13) — two eyes, one number. If it does not, stop and report; do not proceed to A/B.

### Block S — the recovered axis (chart-only side)

Run `thalwegFromChart(sc.mesh.chart)` → `pruneSkeletonComponents(segs, minLenM * scale)` →
`skeletonPolylines(pruned, tolM * scale)` (scale = `sc.mesh.chart.scaleX`). Print per polyline: index,
vertex count, world length, endpoints; then every vertex as `S <i> <wx> <wy>`.
CLI knobs with defaults: `--minlen 150` (meters), `--tol 15` (meters). No other knobs.
**Oracle fence:** this block's code path may not call any `verifSeabed*`/`verifChannel*`/
`categorizeV2Node` function — recognition must read the chart only. (The fence is the whole point of
the task; see kill criterion (d).)

### Block G — the face-set промер (author's item 2, the criterion)

- Set **A**: face set of the analytic centerline `{(verifChannelAxisX(p,y), y)}` sampled at 1 m steps
  of y from `p.coastY` to `yEnd`, where `yEnd` = the largest y ≤ 900 with
  `verifSeabedDepth(p, x_axis, y) <= verifChannelCutDepth(p, x_axis, y)` (the fixture's own
  "cut exists here" predicate — oracle side, legal in the промер).
- Set **B**: union of face sets of ALL polylines from Block S, sampled by the SAME sampling function
  (one function, two callers — the two lines must not get different intersection code).
- Print: `G |A|=<n> |B|=<n> |A∩B|=<n> |A\B|=<n> |B\A|=<n>`, then every face of A\B and B\A as
  `G MISS <which> <face> <cx> <cy>` (centroid in world meters), sorted by cy.

Then a parameter table (Sonnet lane per RESEARCH_LOOP: sweeps and table filling): rerun Block G for
minlen ∈ {50, 100, 150, 200, 300} × tol ∈ {5, 10, 15, 20, 30} and print one line per pair:
`G SWEEP minlen=<> tol=<> |A|=<> |B|=<> |A\B|=<> |B\A|=<>`. No verdict — just the table.

## 4. DoD (quantifier intact — set identity, not "mostly")

1. Tool builds in `build/debug`, runs on `v2`, output byte-identical across two consecutive runs.
2. Block W printed for all three populations; population (b) count == bridge_audit's Channel census.
3. Block G printed with the full A\B / B\A listings and the 25-cell sweep table.
4. **The target criterion the task exists for: some swept (minlen, tol) achieves A == B
   (|A\B| = |B\A| = 0).** If no cell achieves it, the task is still COMPLETE when the table + MISS
   listings + kill-criterion reports below are delivered — a measured negative with the WHY trace is
   an accepted outcome (RESEARCH_LOOP: a recorded negative is a step, not an exit); the VERDICT on
   the negative belongs to Fable, not to the tool and not to Sonnet.
5. No production file modified: the whole change = the new tool + CMake entry. `classifyFace`,
   `skeleton.cpp`, `scoreboard.*` untouched. Session table (§6) filled with invocations + numbers.

## 5. Kill criteria — STOP and report (do not hand-tune past these)

- (a) Any Block-S polyline vertex inside y ∈ [70, yEnd] lying farther than 40 m (the fixture's
  `bedHalfWidth`) from the analytic centerline (this check runs on the промер side, where the oracle
  is legal): the recovered geometry is wrong — report the worst offsets and stop. Inherited from
  #139 §5(b).
- (b) `thalwegFromChart` returns ZERO segments on the v2 chart, or all components die in pruning at
  every swept minlen: report the raw segment count before/after pruning per component and stop.
  Per §2a this means the drainage-designed pocket-selection filter (`thalwegOnFlats`) rejected the
  dredged pocket — a SELECTION defect, not an axis-algorithm defect; its redesign (same-level rim
  pair + deeper interior soundings) is Fable/author territory, not a tweak to make here.
- (c) A\B concentrated at the offshore tail: report the y-histogram of A\B (bins of 50 m) explicitly.
  Beyond the last y where two 10 m contours still flank the cut, the chart's rim-pair evidence ends
  and only fairway soundings continue — whether the recognizer must chain soundings there is a
  DESIGN decision for #139's resumption, not something to bolt on inside this tool.
- (d) Oracle leak: if achieving A == B required calling any analytic-seabed function in Block S's
  code path, the result is invalid regardless of the numbers. The fence is checkable by reading the
  tool's includes and call sites — acceptance will check exactly this first.

## 6. Session table (Sonnet fills rows; verdicts column stays empty for Fable)

| # | block | invocation | result | verdict (Fable) |
|---|---|---|---|---|
| 1 | build | `cmake --build build/debug --target dredged_axis_gate` | clean build; full-project `cmake --build build/debug` (53 targets) and `ctest` (leadline_tests 72.7s, gallery_profile_parity) both pass unaffected | ACCEPT |
| 2 | determinism | `dredged_axis_gate v2` run twice, `diff` on stdout | byte-identical (DoD 1) | ACCEPT |
| 3 | Block W self-check | `dredged_axis_gate v2` — `W selfCheck classifierChannelCount=`; cross-checked against `bridge_audit v2`'s `K classifierChannelFaces=` | both = 13 (match) | ACCEPT — two eyes, one number, per spec |
| 4 | Block W pop (a) `analyticChannelFamily` | same run — 63 faces on the TRUE dredged channel/thalweg/flat, probed directly with `classifyCorridorProbe`+`classifyFace` | label distribution: Channel=38, Slope=22, Ridge=2, Flat=1 (members=63, printed=63, skipped=0) | ACCEPT — and this is the task's key W finding: the corridor operator ITSELF hits Channel on 38/63 (60%); #139's "0 of 63" is NOT the operator's failure. See row 11 for who erases those 38 |
| 5 | Block W pop (b) `classifierChannel` | same run — 13 faces where `classifyAll(mesh)==Channel`; hull/frame guard (mirrors `feature_label.cpp`'s private `isClassifiableFace`) applied before probing | members=13, printed=4, skipped=9 (skipped = hull/frame-touching, corridor operator not evaluated by production there either); of the 4 printed, per-face `classifyFace` label = Slope on all 4 (0/4 agree with the production Channel label) | ACCEPT — confirms all 13 census "Channel" labels are `networkFaceMarks` artifacts (9 sit on hull/frame faces `classifyFace` won't even judge); the network's own false positives on the bank/escarpment |
| 6 | Block W pop (c) `analyticEscarpment` | same run — 38 analytic-escarpment faces, same guard | members=38, printed=7, skipped=31; all 7 printed = Slope | ACCEPT — escarpment reads Slope per-face (correct behaviour, no Channel confusion from the operator there) |
| 7 | Block W — mechanism note | code read: `classifyAll` (`src/geomorph/feature_support.cpp:172`) checks `networkFaceMarks(mesh)` FIRST and uses that mark directly when non-Unknown, bypassing `classifyFace`/`classifyCorridor` entirely | consistent with row 5: none of the 13 census "Channel" faces get that label from the per-face corridor decision — it comes from the separate persistence-network path (#108) | ACCEPT but INCOMPLETE as stated — netMark-first is only half the mechanism; the demotion branch (row 11) is the half that owns the 0/63. Verified by промер, not just code read |
| 8 | kill criterion (b) | `dredged_axis_gate v2` (default `--minlen 150 --tol 15`) and repeat with `--minlen 20 --tol 2` | `thalwegFromChart(sc.mesh.chart)` (the standard `buildLabScene("v2")` chart) does not return — confirmed via a self-imposed `RLIMIT_AS` guard (own code, not caller ulimit): `std::bad_alloc` at both a 1 GiB and a 3 GiB ceiling, ~15-20s wall time in each case regardless of ceiling. Reproduced with two different (minlen, tol) pairs — not a parameter artifact. `viewer_data.cpp`/`verif_gate.cpp` call the same function successfully on differently-built charts; `bridge_audit`/`bed_densify_lab` never call it at all, so this is UNDISCOVERED by prior #139 work | CONFIRMED and localized further (row 12): the blow-up is INSIDE the scaffold CDT build (`delaunayConstrained`), NOT in the skeleton/pocket stages — `LL_LOG=SKELETON` shows the scaffold log line (skeleton.cpp:413) is never reached. Note this is NOT the failure mode §5(b) anticipated (zero segments / pruned away): the selection filter never got any input to select from |
| 9 | Blocks S / G | blocked by row 8 (kill criterion (b) fires before Block S can produce any polylines) | per DoD 4, a measured negative with the WHY-trace is an accepted, complete outcome; the target A==B criterion could not even be attempted — Block G's 25-cell sweep code exists and was exercised at the unit level (`runOneCell`) but never reached in the v2 run | ACCEPT as a measured negative. The A==B промер itself stays UNANSWERED (not failed) — it must be re-run after #141 unblocks `thalwegFromChart`; the tool needs no changes for that re-run |
| 10 | scope check | `git diff` | full diff = `tools/dredged_axis_gate.cpp` (new) + 5-line CMakeLists.txt entry; `classifyFace`, `skeleton.cpp`, `scoreboard.*` untouched (DoD 5) | ACCEPT — fence (d) also verified independently: grep over the tool shows oracle calls only at lines 197 (Block W), 302/344-345 (Block G sampling/yEnd), 462 (KILLA) — all промер-side; the Block S path (`recoveredAxis`/`runBlockS`) is clean |
| 11 | Fable промер: who erases the 38 direct Channels | scratchpad probe (linked against leadline_core): per family face, `classifyFace` direct vs `classifyAll` final | family=63: classifyFace Channel=38, classifyAll Channel=0, mismatch=44; overrides: Channel→Slope=31, Channel→Flat=4, Channel→Ridge=3, Slope→Ridge=4, Ridge→Slope=2 | ROOT CAUSE #1 (recognition): `classifyAll`'s demotion branch (`feature_support.cpp:189-191`) discards every per-face Channel/Ridge the #108 persistence network did not confirm ("scatter → areal background"). On v2 the network does not fire through the dredged cut (MEASURED FACT of current behaviour/thresholds — the earlier "cannot in principle" wording is RETRACTED, author 2026-07-18), so all 38 correct detections are demoted while the network's 13 own false positives survive as the census. The #139 working theory "classifier doesn't see the channel" is WRONG — it sees it and is overruled. Author verdict: two independent authorities contradicting each other = ARCHITECTURE ERROR; fix = one recognizer (#142, cross-profile rim-pair + chaining), not an arbitration layer |
| 12 | Fable промер: kill-(b) minimal repro | same probe: `scaffold=chart; soundings.clear(); cdtInputFromChart` → prefix-scan `delaunayConstrained` under 2 GiB RLIMIT_AS | scaffold input = 102 nodes / 94 constraints (product mesh: 231 nodes, builds fine). Plain Delaunay of the 102 nodes: OK (156 faces). Constraint #10 (grid u=(527500,67959) v=(635000,69975), world (527.50,67.96)→(635.00,69.97) — a ~107 m contour chord at the CHANNEL MOUTH, hull's low-y rim) diverges with bad_alloc; **it diverges ALONE on the pristine Delaunay** (no prior insertions needed). Mesh invariants before insertion: clean (no edge with >2 incident faces, no zero-area faces, k=1..9 all audited clean); zero nodes exactly collinear with the segment | ROOT CAUSE #2 (kill (b)): a robustness defect in `delaunayConstrained`'s constraint insertion — the only unbounded allocation on the path is `walkStrip`'s `while(true)` chain growth (cdt.cpp:517), i.e. the strip walk cycles instead of reaching v. Crossing constraints are NOT the cause (they throw, cdt.cpp:441, and the product build of the same chart proves none exist). The sounding nodes' presence in the product input masks the defect by changing the walked triangulation. Filed as #141 with this repro |

## 6a. Fable acceptance verdict (2026-07-18)

**Status: tool ACCEPTED; промер = measured negative, correctly attributed; two root causes named and промер-verified.**

1. The deliverable (Blocks W/S/G + kill guards) is sound: deterministic, census-consistent, oracle
   fence intact, production untouched. The Block-W hull/frame skip guard is a legitimate local
   mirror of production's own gate (production never runs the corridor operator on those faces
   either) — not a data-hiding hack.
2. **Recognition defect (feeds #139):** the corridor operator detects the dredged cut per-face
   (38/63 Channel), but `classifyAll` demotes every network-unconfirmed Channel/Ridge to
   Slope/Flat (`feature_support.cpp:189-191`), and on v2 the #108 persistence network does not
   fire through the cut (measured behaviour; "cannot in principle" retracted — author
   2026-07-18). The 13 census "Channel" faces are the network's own false positives. Author
   verdict on the mechanism: two authorities contradicting each other is an ARCHITECTURE error —
   fixed by ONE recognizer, not by arbitration. Successor task: **#142** (cross-profile rim-pair
   recognition + orientation from bounding isobath edges + greedy chaining; the author's design).
3. **Kill-(b) defect:** `delaunayConstrained` strip-walk divergence on the soundings-free
   scaffold — single-constraint minimal repro on a pristine 102-node Delaunay (task #141,
   PARKED by author decision 2026-07-18: "не просили менять сетку"). The A==B face-set criterion
   is UNANSWERED, not failed — and #142's chained centerline makes it answerable WITHOUT #141
   (the gate's Block G sampler re-points to the chain; `thalwegFromChart` drops out of the path).
4. Sonnet's row-7/row-8 attributions were directionally right but incomplete; rows 11-12 carry the
   промер-verified mechanisms. No wall-time was wasted hand-tuning past kill criteria — correct
   per §5.

## 7. Relations

- **#139** (wip, paused) — waits for this gate; resumes on its result ("когда будет сделана —
  вернёмся к этой", author 2026-07-18). Its §7c″ holds the classifier confusion this task's Block W
  explains.
- **#083 / #120** — built the machinery Block S consumes (`thalwegFromChart` is #120's scaffold
  approach); this task does not modify them.
- **verif_gate** (tools/verif_gate.cpp) — the existing axis-offset/coverage промер on a
  SELF-FABRICATED chart with CLI-varied options; this task differs in (1) running on THE standard
  `buildLabScene("v2")` scene all #131/#139 numbers use, and (2) the face-set identity criterion on
  the product TIN, which verif_gate does not measure. Do not merge them.
- **#131** — the scoreboard that localized the error this whole lane serves.
- **#141** (new, filed by this task's acceptance) — `delaunayConstrained` strip-walk divergence on
  the soundings-free scaffold; BLOCKS this task's A==B промер re-run (Block S/G).

## Backlog hygiene disposition (2026-12-09)

Closed in `completed/` under the agent-applied #168 triage delegated in DECISIONS 2026-12-09. Verdict: the gate was built and the author accepted the tool; the Fable промер was a measured negative, and successor recognizer work #142 is already completed.
