# QUEUE — #227 geomorphological rules for normals against overshoot

State 2026-12-19, after the wrap-up of the two idle sessions. The full answer so far is
[REPORT.md](REPORT.md); the remaining work is ticket #233. Ordered by value per hour. "With answer"
labels apply per LEDGER entry.

## Answered (see LEDGER.md)

- Edge-evidence census: is P1 as coded corridor-safe? No: 6.5–7 % of vertex-strips; the per-strip cap
  restores 0 % (iteration 2).
- Per-side normals in the lab: 0 % excursion, slope retained (iteration 2). Port belongs to #229.
- Closed rings without interior data: census and rule R4, opt-in and unit-tested (iterations 3–5).
- Port of R1 to the tension path and of R4; port of R1 to the QP (iterations 4–6).

## Open, by value per hour

1. **QP cap on the frozen #216 sites (with answer).** Case: GR4APP12 hidden 100 m, JP44MONC hidden 10 m;
   the frozen commands in `backlog/glm/216/LEDGER.md` plus `--sched-slope-corridor-cap`; then the product
   x-ray. Prediction: `unexc50` and `maxUnexc10` no worse, fewer bracket-clamp events, closed loops not
   more. Cross-check with #232's `--sched-slope-target-mode 1` (harmonic): the lab predicts it is the
   safer aggregation on its own. This is the first check because the QP is where the bracket does not already do the cap's job
   (iteration 6 fixture: 5.03 m of ringing inside the bracket → 0.11 m).
2. **A meter on the product's own targets.** Count, before any solve, the FC and QP targets that exceed
   the fed strip's corridor on the real TIN; replace the lab's k-nearest proxy. Include a census of the
   sliver shadow (vertices the FC guard skips for want of two-sided evidence). Prediction: the share is
   between the lab's 7 % (harmonic) and 52 % (steeper side), and the skipped vertices cluster at
   near-contact rung pairs.
3. **P3 under the corridor.** The plan-curvature ceiling (×2.5) invents 0.5–0.9 m p95 of in-strip relief
   in the lab; bound it by the same corridor and re-run the census. Prediction: relief p95 falls below
   0.2 m with the hidden-isobath numbers unchanged.
4. **Two-end paired Hermite along real cross-lines** (both end slopes from the rule, not the secant at
   the far end). Prediction: joint violations appear where both ends are capped, rare elsewhere.
5. **Soundings inside strips.** They license relief: extend the meter with a "supported extremum" test
   (a sounding within a chart-derived radius brackets it). Prediction: most real-strip interior extrema
   near soundings are supported; the rule then only caps the unsupported ones.
6. **Reach of the empty-ring plateau.** Re-measure after #228 places points inside small rings: today
   the rule engages on 1–8 pockets per chart (3–21 nodes) and moves no number; small rings hold no
   free node.
7. **Walls and shore, channel flank and thalweg, bank crest** as situations of their own. Not started.
8. **Per-side normals for #229** (lab rule R2).
9. **Hold-out, once, at the end.** At most two rule sets, declared here before the run. Candidates:
   A = corridor cap on both paths; B = A plus P3 bounded by the corridor. No default may change on the
   tune numbers in REPORT.md. Spent for these flags: JP44MONC → JP54MONC (hidden 10 m), measured with
   both flags on 2026-12-18 as the frozen #216 site.
