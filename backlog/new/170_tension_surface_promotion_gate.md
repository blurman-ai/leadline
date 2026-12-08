# 170 — Run tension_surface through the #154 two-axis gate and decide the default

- Stage: 4
- Module: VALIDATE / INTERPOLATE
- Complexity: medium — crossband_bench (tension variant exists from #159), corpus_154.sh, shape_gate summarizer
- Depends on: #161, #162, #167
- Blocks: #172
- Wave: 3 (start when every "Depends on" ticket is merged)
- Touches: tools/crossband_bench.cpp (variant via registry), backlog/glm/tension_gate/ (new), DECISIONS.md (append)
- Executor: agent + author decision
- Filed: 2026-12-08 (audit of the week 2026-11-30 … 2026-12-07)
- Reopened: 2026-12-08 (audit)

## Reopened 2026-12-08 (audit)

Waiting for the author's promote / keep opt-in / reject decision; #172 is blocked on that decision for its final default/closure step. The corpus evidence and registry conversion are merged, but evidence collection is not the decision required by this ticket's DoD.

## Goal
A recorded decision whether the tensioned biharmonic surface (with #159 defaults) becomes the product default, measured on the full corpus and the hold-out split, against `naive`, `canonical` and the `coarseonly` flip control.

## Why (evidence)
#158/#159 report −10…−35% hidden-isobath deviation on concave shelves, but on a 5-chart probe, not on the 15-pair two-axis gate that #154 made binding. It is the strongest candidate the project has for goal 1 (*looks closer to what a hydrographer would draw*), and it is currently opt-in and invisible to the product.

## Scope
- First switch `crossband_bench --variant` to the #161 registry (no private build path).
- Shape axis: hidden-rung deviation, isobath eye (turn, components, tiny islands), flat-face census.
- Guard axis: Band-5 SOUNDG RMSE stratified, p95 over-depth.
- Cost: wall time and peak RSS on the largest chart (AU439145).
- Visual: plan-view crops + sections on the 3 worst and 3 best charts.

## Definition of Done
- [ ] REPORT.md with CIs (#167); DECISIONS entry: promote / keep opt-in / reject, with the reason.
- [ ] Decision only — the default flip itself lands in #172 (keeps src/densify.cpp out of this ticket so it can run beside #171).

## Rules
Work in branch `t/170-*` (own worktree). Stay inside **Touches**; if you must edit another file, say so in the PR. Rebase on `master` before the PR; ctest + lint green. Close per backlog/README.md (move to completed/ with How it works / Diagnostics).
Clean-room, TIN-only, exact predicates, advisory framing — AGENTS.md §1–§6 apply unchanged.


## Agent evidence (implementation merged, post-#192 authoritative input attempt)

- Status: post-#192 typed-wall corpus attempted on 2026-12-09. The evidence package is complete enough to
  identify a blocker, but it is not a complete promotion verdict: all AU439145 cells fail before surface
  construction because typed `SLCONS`/`COALNE` constraints cross. The author promotion decision remains
  pending and cannot be made from this incomplete frozen corpus.
- Branch: `t/170-tension-gate`.
- Current report and evidence: `backlog/glm/tension_gate/REPORT.md`.
- Authoritative input basis: regenerated typed charts in worktree-local `data-local/crossband_typed/`
  (not committed; raw/chart hashes and sizes are in `typed_input_conversion_post192.tsv`).
- Prior corpora: `corpus170/` is pre-#191 superseded context; `corpus170_post191/` is the
  post-#191/pre-#192 intermediate control. Neither is authoritative post-wall evidence.

### How it works
`tools/crossband_bench.cpp` resolves `--variant naive|canonical|strip|tension` through the #161 surface
registry. `backlog/glm/tension_gate/corpus_170.sh` freezes the 17-pair union of `corpus/tune.txt` and
`corpus/holdout.txt` and runs naive, canonical, coarse-only, and the exact #159 tension defaults. `DATA`
selects the input chart directory; the authoritative post-wall run used the regenerated typed corpus.
`OUT` selects the evidence directory. Plot exports use fixed centres from `plot_centers.tsv`, so successful
variants share the same crop and section line.

### What controls it
- Corpus harness: `backlog/glm/tension_gate/corpus_170.sh` (`DATA`, `OUT`, `CENTERS`, `JOBS`, `CAP_MB`, `FORCE`, `ONLY`).
- Frozen corpus order: `backlog/glm/tension_gate/corpus_full.txt`.
- Tension flags: the exact command line recorded in `REPORT.md`; no product default was changed.
- Typed input provenance: `typed_input_conversion_post192.tsv`, `slcons_post192_audit.tsv`,
  `quay_heights_post192.tsv`, `wall_overlap_post192.tsv`.

### What it connects to
Uses the #161 registry/#162 parameter schema, the #191 canonical height/allocation contract, the #192 typed
wall input contract, and the #154/#167 two-axis corpus statistic. Its evidence feeds the author decision
for #172 only after the typed-input crossing blocker is repaired and the frozen corpus is rerun. It does
not flip `src/densify.cpp`.

### Post-#192 diagnostics
- Input regeneration: all 24 raw `.000` files present; 24/24 conversions exit 0 with `collapsed=0`.
  Non-wall content is byte-identical to the frozen legacy charts after stripping only `WALL` blocks.
- Typed-wall semantics: quays are ingested as hard constraints at default 3 m dry-side height where source
  `HEIGHT`/`VERLEN` is absent; coastlines are datum 0. Counts are in `wall_overlap_post192.tsv`.
- Corpus: 68 cells attempted; 56 succeeded; 12 failed. The 12 failures are exactly all four variants for
  the three AU439145 pairs.
- Blocker: typed AU439145 has 27 crossing constraint pairs (24 contour/wall, 3 wall/wall). The first CDT
  exception is a 3 m `QUAY` segment crossing a `COASTLINE` segment. See
  `AU439145_typed_crossing_audit.log` and `typed_crossing_summary.tsv`.
- Frozen full-corpus Markdown summaries are empty because the frozen summarizer crashes on the missing AU
  rows (`ValueError: cannot convert float NaN to integer`). TSV rows exist. No fallback or replacement
  verdict is invented.
- Non-authoritative no-AU diagnostic only: canonical shape geomean 0.9526 CI [0.9137,0.9864], rule `MET`;
  tension shape geomean 0.9219 CI [0.8255,0.9945], rule `MET`. These rows omit the chart where tension
  failed pre-wall and must not be extrapolated.
- Typed-wall impact examples: GR3CFQQK improves all variants by about 2.6–2.8% through coastline ownership
  alone; US3EC08M dense tension worsens by about 3.0% after quays are added; JP44MONC canonical worsens
  about 1.3% while dense tension improves about 2.6%.
- Fixed-window visual crops for the available best/worst charts are under
  `backlog/glm/tension_gate/crops_post192/`; AU439145 cannot be rendered authoritatively.

### Remaining risks / human gate
The author still must decide promote / keep opt-in / reject, but that decision is blocked on repairing or
explicitly disposing of the typed-input crossing problem and rerunning the complete frozen corpus. The
repair is outside #170: exact intersection/splitting or ingest semantics for independently generalized
`SLCONS`/`COALNE` constraints. No agent default flip or promotion conclusion is recorded here.
