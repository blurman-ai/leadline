# 143 — Classifier fusion: independent per-face witnesses, sum-rule weights, no vetoes

- Complexity: medium-high — no new geometry; the work is REPACKAGING existing mechanisms
  (corridor operator, #108 network, #142 profile chain, flood-flat pockets, support gate) into
  independent witnesses that emit per-face memberships, plus one fusion loop and its промеры. The
  risk is calibration (heterogeneous scores), which is why L0 is a printed-table lab, not a wiring.

**Status:** new · **Author decision:** 2026-07-18 («надо поменять архитектуру распознавателя:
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
