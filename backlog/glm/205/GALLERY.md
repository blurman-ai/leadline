# #205 GALLERY — one figure, three panels

`gates/205/205_sensitivity_and_local_scale.png` (gitignored; regenerate with
`python3 backlog/glm/205/scripts/plot_205.py`). Inputs: `data-local/205/{base,ts1,ts5,ts10}/` records and
`backlog/glm/205/tables/{sites,jp44_10m}.tsv`. Numbers behind every curve are also in
`backlog/glm/205/tables/tune.md`.

**A. Longer tension: whole-chart mean position.** Direction-1 (hidden rung → reconstruction) mean
deviation as a percentage of the `tensionScale = 2.5` value, per tune chart. Longer tension improves the
mean on every chart — GR4APP12 −5.9 %, JP34NC8G −20.2 %, AU439145 −1.3 %, US3EC08M −1.0 %, GR3CFQQK 0.0 %
at `ts = 10` — and the curves differ by chart, so no single `ts` is "the" optimum. What the panel does
*not* show (and the table does) is the worst-case price of the same move: GR4APP12's direction-0 worst
deviation rises 799 → 1208 m (+51 %) between 2.5 and 10, because biharmonic overshoot spawns loops in the
wide strip.

**B. The lever acts where the local strip is wide.** Mean |Δdev| between `ts = 2.5` and `ts = 10` per
*local* bracket-strip-width bin (the distance from the sample to its two bracketing source contours,
log x). Every chart's curve rises with local width; JP34NC8G goes 2.0 m in the 0–250 m bin to 218 m above
5 km. This is the evidence for the ticket's spatial-scale answer: the scale that governs how much a
tension-length change does is local, not the chart average — 65 % (GR4APP12) and 77 % (JP34NC8G) of the
total change sits in samples wider than the chart's own p50.

**C. #201 sites: a narrow window vs no window.** Worst *unexcused* break (≥ 50° at 10 m resample, outside
the #199 derived near of a bracketing-rung break) at the two frozen #201 crop centres over the same `ts`
grid. GR4APP12's 100 m bend site: 52.4° at ts 1, **0° at 2.5** (the only passing value), 157.2° at 5,
89.0° at 10. JP44MONC's 10 m shelf site (`--holdout 10`): 115.9° at 2.5, 133.1° at 5, 102.4° at 10 — the
site never passes, and longer tension is what reduces it. The same two charts' *representative* crops
(sections H1/H3 in the ledger) pass or fail independently of `ts`. The panel is the picture of why one
global `tensionScale` cannot serve both: the conflict is per-place, not per-chart.
