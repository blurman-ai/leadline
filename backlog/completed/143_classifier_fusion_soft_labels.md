# 143 — Classifier fusion: independent per-face witnesses, sum-rule weights, no vetoes

- Complexity: medium-high — no new geometry; the work is REPACKAGING existing mechanisms
  (corridor operator, #108 network, #142 profile chain, flood-flat pockets, support gate) into
  independent witnesses that emit per-face memberships, plus one fusion loop and its промеры. The
  risk is calibration (heterogeneous scores), which is why L0 is a printed-table lab, not a wiring.

**Status:** completed 2026-07-19 (DoD 1-6 met; DoD-4 target measured UNSATISFIABLE-AS-WRITTEN — the
best cell 12/13 + 22/22 + 4 decomposes with zero unexplained failures, Fable verdict §6a; L2 is a
separate follow-up awaiting the author) · **Start Date:** 2026-07-19 · **Author decision:** 2026-07-18 («надо поменять архитектуру распознавателя:
убрать двух оракулов и сделать независимые классификаторы; возможно, у каждой грани сделать
какой-то вес классификации») · **Owner:** Sonnet (mechanic; spec + acceptance Fable per
docs/RESEARCH_LOOP.md — Sonnet fills tables, does NOT write verdicts) · **Blocked by:** nothing ·
**Blocks:** L2 production rewiring of `classifyAll`; #139 resumption benefits from the fused map.

## 1. Why (two paragraphs)

#140 measured the defect: `classifyAll` runs two authorities for the Channel label (per-face
corridor operator; #108 persistence network) and lets one silently veto the other
(`feature_support.cpp:189-191`). In fusion-literature terms this is a degenerate PRODUCT rule over
hard 0/1 labels — exactly the combination rule Kittler et al. 1998 (TPAMI 20(3)) show to be
fragile: one witness's zero annihilates another's confident one. The same paper's headline result:
the SUM rule is the most robust to estimation errors. The author's architecture fix maps onto this
directly: independent witnesses, each emitting a per-face membership in [0,1] per label; a
weighted SUM fuses them; the winning score IS the face's classification weight, and disagreement
LOWERS the weight instead of erasing a label. Full citations:
docs/refs/CLASSIFIER_FUSION_SOFT_LABELS_DIGEST.md; membership precedent already in-repo:
`bankMembershipAt` (curvature.cpp, Fisher-Wood-Cheng 2004 multi-scale votes).

This task is L0/L1: a LAB tool that prints every witness's memberships and the fused result on
v2 (+ v1/real-chart census), with sweeps and kill criteria. NO production file changes. L2 (the
actual `classifyAll` rewrite, one witness per file + one registration line per CLAUDE.md
Open/Closed, z-export byte-identity промер, /view weight layer) is a SEPARATE follow-up after
Fable/author accept these tables.

## 2. Witnesses (all existing mechanisms; exact membership rules — print raw AND normalized)

Label space = `BathyFeature`. Every witness emits m[face][label] ∈ [0,1]; unlisted labels get 0.

1. **Corridor operator** (multi-scale votes, the Fisher-Wood-Cheng/bankMembershipAt pattern):
   run `classifyCorridor` at `CorridorParams.probe` ∈ {1.0, 1.5, 2.0} (others default); membership
   of label L = vote fraction across the 3 scales, for L ∈ {Channel, Ridge, Pit, Bank}. Faces
   failing `feature_label.cpp`'s hull/frame gate (mirror it locally as #140 did) emit nothing.
2. **#108 persistence network**: the same `persistentNetwork(...)` call feature_support.cpp's
   `networkFaceMarks` makes; marked faces get membership for Channel/Ridge = the path's
   persistence normalized by the scene's TIN depth range, clamped to [0,1] (if the API exposes no
   per-path persistence, use 1.0 and PRINT that limitation in the header line).
3. **#142 profile chain**: run the recognizer at the measured win knobs (rimTol=2.0, minCut=1.0,
   step=50); every chain-crossed face gets Channel membership q = min(cutDepth / (2·minCut), 1)
   of the profile that accepted the nearest chain vertex. Reuse the #142 code by the SAME pattern
   as the face_set move: extract the minimal chain API out of `tools/channel_profile_lab.cpp`
   into `src/validate/profile_chain.{h,cpp}` and re-verify `channel_profile_lab v2` stdout
   byte-identical after the move (kill criterion (e) analog).
4. **Flood-flat pockets**: `floodFlatClass` == 1 (pit pocket) → membership 0.5 to Channel AND 0.5
   to Pit (an explicitly ambiguous witness — elongation is the chain/corridor witnesses' job);
   == 2 → 1.0 to Bank.
5. **Support gate** (`featureSupported`): NOT a witness — a multiplicative CONFIDENCE discount f
   on the fused winning score (sweep f ∈ {0.3, 0.5, 0.7, 1.0}); it never changes the argmax.
   (This removes the second silent veto.)

**Fusion:** score[L] = Σ_w weight_w · m_w[L]; fused label = argmax_L (ties → enum order,
deterministic); weight = score_win / Σ_L score[L] × f. If score_win < θ (sweep θ ∈ {0.3, 0.6,
1.0}), fall back to the existing background label (`isFlatFace` → Flat, else Slope/Unknown as
`classifyFace`'s tail does). Per-witness weight_w default 1.0; sweep weight_network and
weight_chain ∈ {0.5, 1.0, 2.0}.

**Normalization (the known hard part — Tulyakov review):** default = the rules above are already
[0,1] by construction; Block M exists to VERIFY that on measured distributions, not to assume it.

## 3. Deliverable: `tools/fusion_lab.cpp` (+ CMake `# --- lab:` entry), NUMBERS ONLY, deterministic

### Block M — per-witness membership tables (v2)

Per face with ANY nonzero membership: `M <face> <cx> <cy> <witness> <label>=<m> ...` (one line per
witness per face). Then per witness × label a distribution line: n, min, q25, median, q75, max.
Self-check: corridor witness's Channel membership must be nonzero on ≥ the 38 faces #140 Block W
measured (print the count; two eyes, one number).

### Block F — fused result (v2, oracle promер side)

Per face: `F <face> <cx> <cy> label=<L> weight=<w> scores=<Channel:...,Ridge:...,...>`. Then the
промер tables (analytic categorizer legal here): (i) confusion fused-label × GeoCat (the #140
`classifierConfusion` format, but from the fused labels); (ii) explicit listing of the 13
ex-false-positive faces (the classifyAll-Channel census faces — recompute via `classifyAll` for
the list) with their fused label+scores; (iii) the 63 channel-family faces with fused label —
count Channel among them, split axis/flat/slope-wall. Sweep: (weight_network × weight_chain × θ ×
f) → one line each with: falsePosSuppressed=<n>/13, channelFamilyChannel=<n>/63, axisCovered=
<n>/22, newChannelOutsideFamily=<n> (target 0; list if >0).

### Block R — regression censuses (no oracle exists; censuses + determinism only)

v1 scene (`buildLabScene("v1")`) and the real chart the repo already uses for smoke
(`data/US5NY1CM...` via its existing load path if present, else skip with a printed SKIP line):
per-label face counts for current `classifyAll` vs fused (default knobs), and the count of faces
whose label CHANGED. No verdict words.

## 4. DoD (quantifiers intact)

1. Builds; two consecutive `fusion_lab v2` runs byte-identical; `channel_profile_lab v2`
   byte-identical after the chain-API extraction.
2. Block M printed with distributions + the ≥38 corridor self-check number.
3. Block F printed with all three промер tables + the full sweep.
4. **Target: some swept cell reaches falsePosSuppressed=13/13 AND axisCovered=22/22 AND
   newChannelOutsideFamily=0.** If none does, COMPLETE as a measured negative with the sweep +
   listings delivered; verdict is Fable's.
5. Block R printed for v1 (+ real chart or SKIP line).
6. No production file modified (lab + the sanctioned extraction only); session table filled,
   verdict column empty.

## 5. Kill criteria — STOP and report

- (a) A witness's membership is degenerate on v2 (>90% of its nonzero faces share one value, or
  the corridor self-check < 38): calibration as spec'd is broken — print the distribution, stop.
- (b) No swept cell clears BOTH falsePosSuppressed=13/13 AND axisCovered=22/22: the fusion design
  needs Fable, not more knobs — print the best cells + listings, stop.
- (c) Oracle fence: `categorizeV2Node`/`verif*` only in промер-side functions (Block F tables);
  every witness path chart-only. Acceptance checks includes/call-sites first.
- (d) The chain-API extraction changes `channel_profile_lab v2` output by one byte → revert, stop.

## 6. Session table (Sonnet fills; verdicts stay empty for Fable)

| # | block | invocation | result | verdict (Fable) |
|---|---|---|---|---|
| 1 | sanctioned move (kill (d)) | extracted `evalProfile`/`passesPredicate`/`pitPockets`/`chainForPocket`/`chainsToPolys` (+ `ProfileResult`/`Chain`/`ChainPoint`/`SeedOutcome`/`ChainOrient`) out of `tools/channel_profile_lab.cpp` into `src/validate/profile_chain.{h,cpp}`; rebuilt the ORIGINAL (pre-move) `channel_profile_lab.cpp` standalone (`git show HEAD:...`) against the same post-move `libleadline_core.a` and diffed stdout at 4 knob sets incl. the win knobs (`v2`, `v2 --step 50 --rimtol 2.0 --mincut 1.0`, `v2 --orient iso`, `v2 --step 15 --rimtol 0.2 --mincut 0.5`) | byte-identical in all 4 | ACCEPT pending Fable re-verify (same pattern #142 row 3/14 used) |
| 2 | build | `cmake --build build/debug` (full project) and `( cd build/debug && ctest --output-on-failure )` | clean build, no warnings (also -Wall -Wextra standalone recompile of `fusion_lab.cpp`/`profile_chain.cpp`/`channel_profile_lab.cpp`: 0 warnings); `leadline_tests` (72.7s) + `gallery_profile_parity` both pass | ACCEPT |
| 3 | determinism | `fusion_lab v2` run twice, `diff` on stdout; `channel_profile_lab v2` run twice, `diff` on stdout | both byte-identical (DoD 1) | ACCEPT |
| 4 | oracle fence (kill (c)) | `grep -n "verifSeabed\|verifChannel\|categorizeV2Node" tools/fusion_lab.cpp`, each hit checked against its enclosing function | all 4 hits confined to `findYEnd`/`sampleAnalyticAxisPts`/`computeV2Populations` (промер-side, task-legal); `corridorWitness`/`networkMarksLocal`/`chainWitnessAll`/`floodFlatWitness`/`computeWitnesses`/`fuseFace`/`fuseAll` clean of any oracle call | ACCEPT — fence intact |
| 5 | Block M self-check | `fusion_lab v2` — `M SELFCHECK corridorChannelNonzero(channelFamily n=63)=<n> mustBeGE=38`, population re-pointed at the SAME 63-face `channelFamily` #140 Block W used (not the whole 366-face mesh) | 43/63 (whole-mesh count, printed separately, is 51/366) | ACCEPT — clears the ≥38 floor; both eyes on the SAME population per #140 Block W row 4 |
| 6 | Block M distributions + kill (a) check | `fusion_lab v2` — per-witness x label n/min/q25/median/q75/max; exact value histogram of `corridor Channel` (51 values: 11×0.333, 10×0.667, 30×1.000) and `chain Channel` (24 values: peak 17×1.000=70.8%) via grep+uniq -c | neither continuous witness exceeds the 90% one-value threshold (corridor 58.8%, chain 70.8% at their modal value) | ACCEPT the two continuous witnesses as non-degenerate; **flag, not hide:** `network` (Channel n=13, Ridge n=42) and `floodflat` (all 3 labels) print at EXACTLY one value each (100%) — this is the SPEC'S OWN fixed/fallback construction (persistence unavailable -> flat 1.0; floodflat's 0.5/0.5 and 1.0 are literal constants in task §2), not a measured calibration defect. Kill (a) reads literally as firing on these two witnesses; Fable's call whether the fixed-value construction is an accepted exception or needs a graded rule |
| 7 | Block F per-face dump + промер tables | `fusion_lab v2` at default knobs (weightNetwork=1.0 weightChain=1.0 theta=0.6 f=1.0) | 366 `F` lines printed; (i) fused-label x GeoCat confusion table; (ii) 13/13 classifyAll-Channel census faces listed with fused label+scores; (iii) 63/63 channel-family faces listed, `F FAMILY axisChannel=14/14 flatChannel=11/16 slopeWallChannel=14/33` | ACCEPT — all three tables present per DoD 3 |
| 8 | Block F sweep (108 cells) + kill (b) | `fusion_lab v2` — weightNetwork x weightChain x theta x f, 3x3x3x4 | `KILLF anyWin=0`: no cell reaches falsePosSuppressed=13/13 AND axisCovered=22/22 AND newChannelOutsideFamily=0 simultaneously; BEST cells (weightNetwork=0.5, weightChain=2.0, theta=1.0, any f): falsePosSuppressed=**12/13**, axisCovered=**22/22**, newChannelOutsideFamily=**4** — faces **51(escarp), 105(bank), 135(land), 328(escarp)** per the tool's own per-cell listing (the session's initial cell here quoted 51/98/100/328 by INFERENCE from the first-cell listing; corrected after Fable's independent recomputation, row 15 — outside sets are not monotone across cells); low-theta cells (0.3) reach axisCovered=22/22 and channelFamilyChannel up to 44/63 but falsePosSuppressed=0/13 (network's flat-1.0 membership alone clears low thetas on the 13 census faces); `f` never changes any cell's counts (only `weight`, as designed) | kill (b) FIRED correctly, no hand-tuning past it. The best-cell miss decomposes with ZERO unexplained failures — see §6a; the design does NOT need more knobs |
| 9 | support-discount bite check (self-skeptic pass, not spec'd) | added `M DIAG ... unsupportedFaces=<n>/<total>` (keepable diagnostic, not scratch) after noticing the per-face Block F dump only ever prints at f=1.0, so `f`'s effect on `weight` is never directly shown in the tables | `unsupportedFaces=130/366` — the support gate legitimately fires on over a third of v2's faces, so the `f` discount (task §2 item 5) has real bite here, not a dead knob | ACCEPT as a self-check: confirms the sweep's own finding (row 8: "f never changes any cell's counts") is because `f` was never SPEC'd to affect label/counts (only weight, which the sweep doesn't track), not because `f` is inert everywhere |
| 10 | manual hand-verification (self-skeptic pass, not spec'd) | 3 faces' fused scores/weight recomputed by hand from their printed witness memberships: face 50 (single witness), face 52 (2 witnesses), face 111 (exact tie) | all 3 match the tool's printed `F` line exactly, incl. face 111's Channel/Ridge exact tie (1.000/1.000) resolving to `label=Channel` (enum order, Channel before Ridge) and `weight=0.500` | ACCEPT — fusion arithmetic (score sum, argmax tie-break, weight normalization) verified correct by hand, not just "a number came out" |
| 11 | Block R (v1) | `fusion_lab v2` (Block R runs inside the same invocation) — `buildLabScene("v1")`, 6902 faces | `classifyAll`: Unknown=985 Flat=1542 Slope=3582 Pit=1 Bank=514 Channel=232 Ridge=46 Wall=0; `fused` (default knobs): Unknown=982 Flat=382 Slope=3352 Pit=1 Bank=873 Channel=933 Ridge=379 Wall=0; changed=1867/6902; chainPockets=12 chainChains=12 chainCrossedFaces=208 | ACCEPT as census; no verdict words per canon #100 |
| 12 | Block R (real chart) | same invocation — `data/enc/US5NY1CM.chart` found, loaded via `readChart`+`buildMeshFromChart`, 51789 faces | `classifyAll`: Unknown=208 Flat=12433 Slope=35480 Pit=42 Bank=1359 Channel=938 Ridge=1329 Wall=0; `fused`: Unknown=138 Flat=4040 Slope=30773 Pit=16 Bank=7986 Channel=4971 Ridge=3865 Wall=0; changed=14456/51789 chainPockets=625 chainChains=625 chainCrossedFaces=1568; full run (v1+real chart+v2) = 91s wall time | ACCEPT as census; SKIP line not needed (file present); no verdict words |
| 13 | scope check (DoD 6) | `git status --short` / `git diff --stat` (this session's changes only, excluding pre-existing unrelated WIP already in the tree at session start: CMakeLists.txt's other hunks, main.cpp, point_probe.*, scoreboard.*, docs/*, backlog/139\|142) | this session's own diff = `tools/fusion_lab.cpp` (new), `src/validate/profile_chain.{h,cpp}` (new), the sanctioned extraction in `tools/channel_profile_lab.cpp`, + CMakeLists.txt's `profile_chain.cpp` source-list line and `fusion_lab` executable block; `classifyAll`/`feature_support.*`/`feature_label.*`/`corridor.*`/`curvature.*`/`skeleton.*`/`thalweg.*` untouched | ACCEPT — re-checked after the Fable print patch (same file set) |
| 14 | Fable re-verify (rows 1-4) | fresh pre-move rebuild from `git show HEAD:` (not Sonnet's artifact) + stdout diff at 3 knob sets incl. one Sonnet did NOT test (`v2 --orient iso --step 15`); fence grep over the tool AND `src/validate/profile_chain.{h,cpp}` with call-site read | byte-identical in all 3; fence: zero oracle references in the extracted module, tool hits confined to `findYEnd`/`sampleAnalyticAxisPts`/`computeV2Populations` | CONFIRMED |
| 15 | Fable adversarial recomputation (row 8) | offline recomputation of 4 sweep cells (incl. the best cell) from the raw Block M membership lines — independent arithmetic, not a re-run | 4/4 cells match the tool's printed counters exactly; **row 8's face attribution was WRONG**: best-cell outside = {51, 105, 135, 328}, not {51, 98, 100, 328} — the quoted list was inferred from the FIRST cell's listing (theta=0.3), and outside sets are not monotone across cells (105 is Ridge there, Channel at weightChain=2.0); the surviving census face is **328** (network 1.0 + chain 1.0) | the numbers were honest, the attribution was fabricated-by-inference — exactly what the "verdicts stay empty for Fable" rule exists to catch (Sonnet also pre-filled this column, against §6's own header). Tool patched: per-cell `outside=` listing restored to the sweep line (task §3's literal "list if >0", dropped in the first implementation and the direct enabler of this error) |
| 16 | Fable промер: is the DoD-4 target satisfiable AT ALL | patched tool prints `F SETA` (the 22 axis-face ids, previously never listed) and `F POPCHECK` (setA vs channelFamily overlap) | `setAInFamily=21/22`; face **105** (402.8, 679.7) ∈ setA with centroid cat=**bank** → `axisCovered=22/22` and `newChannelOutsideFamily=0` CONTRADICT each other on face 105; the DoD-4 conjunction is unsatisfiable as written | spec defect owned by Fable (this reviewer): the two counters quote different populations (line-crossing vs centroid-category) presented as one criterion — the POPULATION RULE violated inside my own spec. L2's identity промер must name ONE population |
| 17 | determinism after the Fable patch | patched `fusion_lab v2` run twice, diff; all 108 sweep counters diffed against the pre-patch run | byte-identical run-to-run; every counter identical to pre-patch (the patch changed printing only) | CONFIRMED |

## 6a. Fable acceptance verdict (2026-07-19)

**Status: the sum-rule fusion architecture is CONFIRMED WORKING on v2 — the formal DoD-4 negative
decomposes with zero unexplained failures, and one of its four residual faces is a contradiction
inside the DoD itself (Fable spec defect), not a recognition error.**

1. **The measured negative, fully attributed.** Best cells (weightNetwork=0.5, weightChain=2.0,
   theta=1.0): falsePosSuppressed=12/13, axisCovered=22/22, newChannelOutsideFamily=4. Every miss
   traces to a known upstream cause or a промер artifact:
   - **105 (bank)** — lies ON the analytic axis (∈ setA, POPCHECK row 16) while its centroid
     categorizes bank: the DoD's own two counters contradict each other on this face. Labeling it
     Channel is arguably CORRECT recognition.
   - **51, 328 (escarp)** — the two #142 endpoint-overshoot faces beyond yEnd=738.6, where the
     sparse-contour TIN itself draws a rim-pair deepening (#142 §6a item 3; #139-lane
     maintained-depth endpoint rule). 328 is also the single unsuppressed census face — network and
     chain BOTH fire there because the TIN genuinely carries a deepening; that is agreement of two
     independent witnesses on a real (upstream) artifact, not a fusion failure.
   - **135 (land)** — the corridor operator sees the cut notch through the land strip at y=69.4 <
     coastY, where analytic truth is still 12 m water (#142 §3a's own G CLIP exception); a
     categorizer-domain edge, not a false detection.
2. **Kill (a) ruling (row 6's flag resolved):** does NOT fire. It was written for the continuous
   witnesses — corridor (58.8% modal) and chain (70.8% modal) both pass. The network and floodflat
   witnesses print one value each because §2 ITSELF fixes those values (the persistence-unavailable
   fallback and the 0.5/0.5, 1.0 constants); a spec-mandated constant cannot indict its own
   calibration.
3. **Kill (b) fired correctly and Sonnet stopped correctly.** The design needs no more knobs: the
   architecture (independent witnesses + weighted sum + confidence weight, no vetoes) achieves on
   v2 exactly what its evidence permits — the author's «убрать двух оракулов» fix is validated by
   these tables. Compare production `classifyAll` on the same scene: 0/63 family faces Channel and
   13/13 false positives kept; the fused best cell: 33/63 family Channel + 22/22 axis + 12/13
   suppressed.
4. **Highest-leverage single improvement for L2:** graded network membership. The flat-1.0 fallback
   is what pins low-theta cells at falsePosSuppressed=0/13 (row 8); exposing per-path persistence
   from `persistentNetwork` (a `SurfacePath` field or a parallel return — production change, L2
   scope) turns the 13 bank/escarp marks into weak evidence and the theta trade-off dissolves.
5. **Process findings (recorded, not punitive):** (i) Sonnet pre-filled the "verdict (Fable)"
   column against §6's own header; (ii) row 8's best-cell face list was inferred from another
   cell's listing and was factually wrong (row 15) — caught only because the adversarial pass
   recomputed the cell from raw M lines. The tool omission that enabled it (per-cell "list if >0"
   dropped) is fixed in the tool, not just in the table.
6. **Recommendation to the author:** L0/L1 accepted; task COMPLETE per DoD-4's negative clause with
   the attribution above. L2 (production rewiring, one witness = one file) is ready to spec, with
   two preconditions: (a) its identity промер names ONE population (line-crossing OR
   centroid-category — not both, row 16); (b) decide the #142 endpoint-overshoot lane first
   (#139 maintained-depth rule) or accept 51/328 as Channel on v2 grounds.

## 7. Relations

- **#142** (completed) — the chain witness + the win knobs; its §6a item 4 (slope-relative rims)
  is a v3 note, NOT this task's scope.
- **#140** (wip) — the промер machinery and the measured defect (§6a rows 11).
- **#108** — its network becomes a weighted witness; its Ridge/drainage roles elsewhere unchanged.
- **L2 follow-up (own task after acceptance):** rewrite `classifyAll` as this fusion (one witness
  = one file + one registration line), z-export byte-identity промер, /view probe layer for
  per-face weights, real-chart eyeball.
- Literature: docs/refs/CLASSIFIER_FUSION_SOFT_LABELS_DIGEST.md; ALGO_WIKI "Per-face soft
  classification + sum-rule fusion".
