# Geomorph handoff — state as of 2026-07-06 (post-#117)

Entry point for follow-up sessions (Opus/Sonnet class). Written at the end of the #117
investigation session, while full context was still loaded. Everything here is either a
MEASURED fact (tool-printed, see `backlog/completed/117_steiner_by_geomorph_wrinkle_gate.md`),
a BINDING contract from the author, or an explicitly-labeled design proposal awaiting
the author's pick. Read #117 (Findings + Parts 2-3) and `backlog/new/092_*.md`
(Execution protocol section) before touching code.

## 1. Measured facts (do not re-derive; #117 has the tables)

- The estimator's single-point closure on channel-slope flanks plateaus at **~49.5%**
  of the naive→truth gap (k-ring 2, hScale 0.35). Bank 22.0, slope 27.3. That plateau
  is the ceiling of the CURRENT model (window-average quadratic), not of the idea.
- Four mechanisms measured behind "geomorph barely beats naive":
  1. **k-ring clamp starvation**: raw fits want 55-60% of the gap but get clamped to ~0
     where the k-ring depth range excludes truth (sparse isobaths).
  2. **bandwidth ≈ feature width**: on a sparse chart the mean incident edge ≈ flank
     width, so the quadratic's window-average curvature smears the trough onto the
     flanks (56-70% wrong-direction at coherence 1.0). hScale < 1 localizes the fit.
  3. **case-1/case-2 mixing**: spline estimator only makes sense on SLOPES; on flats
     it has nothing to fit. Flats are the thalweg/channel stage's territory.
  4. **degenerate wall amplitude**: |posZ − negZ| ~ 0 at some walls made the wall
     "resolution" look broken when it was just a flat pocket.
- **Stencil poisoning on densified meshes**: nodes carrying interpolated z (Steiner
  from refine) make every fit self-referential — closure drops to ~0. Fits must use
  ORIGINAL chart provenance only. This is the measured justification for **#115**.
- **Wrinkle gauge works**: mean free-edge dihedral tracks RMSE direction across all
  experiments — a truth-free proxy usable on real ENC (real seabeds have no wrinkles;
  only quay walls fold). `SurfaceDiag.measuredEdges` shows the gauge's scope (the
  sliver skip once made it 92% blind — always print scope with the gauge).
- **Flats prize** (case-2, untouched): 1.94 m mean / 5.13 m max error in the channel
  flat pockets. That is what the thalweg stage (#029 carve, #108 network) will earn.
- **A single global bandwidth does not transfer across charts**: synthetic/2-large-chart
  optimum (hScale 0.35, confirmed n=608/693 held-out CV) LOST on the fjord chart.
  Adaptive-v1 (BFS distance to differing depth) also lost (33.8% vs 49.5%) — it
  measures band width, not cross-structure spacing. Plumbing kept: `AnisoField.hLocal`.

## 2. Binding contracts (author's rulings; violating these = wrong, not "creative")

- **Case-1/case-2 split**: spline geomorphology lives on SLOPES only. Flats (terraces
  inside/between isobaths, bank tops) belong to the thalweg/channel stage. **No point
  insertion on flats at all.**
- **Depth envelope = chart-interval bracket** (between bracketing isobath levels),
  never the k-ring/face-corner span, never unclamped (raw quadratic once reached
  −38.8 m at truth 0.0).
- **Original-provenance stencils only** (see #115); no improvised flags.
- Exact integer predicates; no epsilon/long-double fixes (CLAUDE.md §3). Constructed
  points (ray-polyline intersections in 092) snap-round ≤1 cell, re-check with orient2d.
- **Check-sounding rule** (memory `task-needs-check-sounding`): a task without a named
  промер (deterministic tool + before/after numbers) is under-specified; промер
  changes must be regression-free.
- Worst-case rule for real-chart CV: each chart NOT worse, not "better on average".

## 3. Work queue (in order; each step names its промер)

1. **092 steps 1-3** (contour adjacency graph → three correspondence methods →
   slope-line tracing). Sonnet-executable; the full protocol with DoD numbers is
   appended to `backlog/new/092_*.md`. Промер: 092's invariant tests + /view gate.
2. **092 step 4 — STOP, author decision** (branch selection at channel/ridge axes).
   The ballot is §5 below; implement DETECTION+marking first, render locus in /view.
3. **091 profile spike** (Hormann profiles over 092 slope-lines). Own kill criterion:
   `upscale_lab --spots` channel-slopes median ≥60% closure, wrongDir <25%, bank/slope
   not worse than 49.5/22.0/27.3; else kill and report.
4. **hLocal v2 — RESOLVED 2026-07-11: KILLED by its own criterion.** Optima span 0.25 (CA13M,
   thinned synthetic) to 1.00 (NY, AK) — no universal fraction. Keep: corr spacing beats the
   mean-edge base on chart-realistic vertex density (mean edge collapses 49.5→4.9 on the thinned
   chart — it was a density artifact, not a scale). Fill fn + lab configs remain as промер
   infrastructure; production hScale stays 1.0. See JOURNEY 2026-07-11.
5. **#115 provenance flags** (unblocks running the estimator on densified meshes).
6. **Case-2 thalweg stage** — executable spec: **#118** (bed-lines: channel centerline +
   thalweg on flats; geometry first, depth deferred; per-point check sounding; lit digest
   in `docs/refs/THALWEG_CHANNEL_ALGO_DIGEST.md`). Built on #029 carve + #108 network —
   collects the flats prize; also gives flanks deep anchors (part of the 60→80 path).
7. Re-run the headline промер (author's original bar): geomorph closes ≥50% of the
   naive→truth gap overall. Path to 80% = 091 + hLocal-v2 + case-2 anchors combined —
   no single knob gets there (the hScale sweep proved the knob ceiling is ~50% on
   flanks and less elsewhere).

Every step: run wrinkle gauge alongside (freeDihedral mean + badFolds + measuredEdges) —
it must not get worse; on real ENC it is the only truth-free eye.

## 4. Design: hLocal v2 (proposal, ready to implement after 092 step 2)

Intent: replace the per-vertex bandwidth base (currently mean incident edge — a noisy
proxy mixing short along-contour edges with long cross-strip edges) with the actual
**cross-structure spacing** from the 092 correspondence layer.

- For vertex v on/near a contour: `s(v) = min over adjacent contours of the
  correspondence distance` (slope-line length; straight-line distance to the
  correspondence point is an acceptable first cut).
- `hLocal[v] = s(v)`; the global `hScale` remains the multiplier. Transfer hypothesis:
  on the synthetic channel the optimum was h = 0.35 × mean edge AND mean edge ≈ flank
  width ≈ correspondence spacing there — so expect the optimum to sit near
  hScale 0.3-0.4 on ALL charts once the base is s(v). That convergence IS the промер.
- Fallbacks (deterministic): no correspondence (flat pocket / ambiguity locus) → leave
  hLocal entry ≤0 → estimator falls back to mean incident edge, and note the vertex is
  case-2 territory where insertion is skipped anyway. Wall nodes: keep wall-barrier
  rules exactly as in `kRingNodes` (054/§59 precedent).
- Do NOT tune per-chart constants; the whole point is one global multiplier over a
  local physical scale.

## 5. Ballot: branch selection at the ambiguity locus (092 step 4 — AUTHOR PICKS)

Where a contour point "looks at" two adjacent contours (channel/ridge axis, saddles),
correspondence is ambiguous. Candidates:

- **(A) Plan-curvature sign + nearest bank** (the 092 text's candidate). Local, cheap.
  Risk: plan curvature on a sparse TIN is noisy exactly where it matters (flat-ish
  axes); misclassification flips channel/ridge.
- **(B) Two-sided convergence test**: trace slope-lines from BOTH banks; if they meet
  near the 083 skeleton within tolerance → channel (thalweg), if they diverge → ridge.
  Costs double tracing; reuses 083 instead of re-deriving; robust to curvature noise.
- **(C) No selection in 092 at all**: mark ambiguity (low confidence, C5), terminate
  slope-lines AT the locus, and leave all depth decisions on axes to the case-2
  thalweg stage, which owns them under the case-1/case-2 contract anyway.

My recommendation (advisory): **C for depth semantics, B as the detection mechanism**
that produces the mark. A alone is the weakest — it decides the most where the signal
is worst. But this is the fenced decision — do not implement a selection rule without
the author's pick; detection + marking + /view render are safe to build first.

## 6. Open author decisions (parked, documented)

- Branch-selection ballot above (§5).
- Production `hScale` default: leave 1.0 until hLocal v2 lands (evidence split:
  2 large charts for 0.35, fjord against). Recommended in #117; not decided.
- Close #063 and #053 (triage verdicts "candidate to close" — see their
  Check sounding / triage blocks).
- Closing the 063/085 gap in production (viewer output change → needs /view gate).

## 7. Where things are

- The lab: `tools/upscale_lab.cpp` (`--spots`, `--tune`, `--real <chart> [budget]`).
  Baselines to not regress: channel-slopes 49.5 / bank 22.0 / slope 27.3 (k2 h0.35);
  real CV charts US5CA13M, US5NY1CM, US4AK3DA.
- Trace introspection: `anisoEstimateTrace` in `src/interpolate/aniso_estimator.h`
  (same code path as the estimate — the numbers ARE the estimate).
- Session log with all tables: `backlog/completed/117_steiner_by_geomorph_wrinkle_gate.md`.
- Nothing from this session is committed (no-commit rule); the working tree carries
  #117's diffs. Commit split is the author's call.

## 8. Addendum 2026-07-10 (verification-fixture session)

- **Chart density is a measured axis now**: `upscale_lab --density` prints the closure-vs-density
  CURVE (same DEM, ladder 5/2.5/1 m × 086 thinning). Slope closure 21.9→89.7/65.6% raw, worse on
  thinned; flats prize ~1.9 m at every density. The ~50% plateau of §1 is chart-information-bound:
  the production regime (sparse+thinned) still needs 092/091 + case-2; on denser charts the current
  estimator already recovers most of the gap.
- **v2 verification scene** (`src/seabed_verif.*`, `tools/verif_gate.cpp`, gallery
  `gates/120_verif_scene_GALLERY.md`): recoverable-by-design fixture — horizontal dredged bed
  (PIANC/USACE/DRGARE), Dean nearshore with a sounding-free strip, fairway soundings on the axis.
  Its промеры are the acceptance bar for the thalweg stage (#118/#120) and a clean 091 target
  (nearshore convexity: naive bias −0.047, geomorph currently worsens rmse there).
- **floodFlatClass reworked** (component verdict from bounding isobaths; interior soundings no
  vote); structural CAT-puncture limit documented → `backlog/completed/120_thalweg_from_pocket_boundary.md`.
- **LL_LOG env-tag diagnostics** (`src/log.h`): LL_LOG=SKELETON etc; add tags freely.
