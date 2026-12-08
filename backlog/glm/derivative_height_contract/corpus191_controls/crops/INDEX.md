# #191 corpus visual gate — review index

Audience: the author reviewing the #191 corpus evidence before any #170/#161 promotion question.
Each pair has two images: `.plan.png` (map crop, all six variants in one fixed window) and
`.section.png` (vertical sections across the hidden-rung strip).

**How to read the plan panels.** Green = the charted hidden rung (truth, removed from the coarse input).
Light/dark blue = the two bracketing charted rungs. Panel-coloured line = the variant's reconstruction of the
hidden rung through its own surface. Black dots = charted soundings. The dotted line is the section trace.
A good variant: the coloured line tracks the green rung. All six panels share one fixed window centred on the
naive variant's worst reconstruction point — the place where the baseline fails hardest (the bench default
centres each crop on the variant's own worst point, which makes panels incomparable; the rows in `render/`
were re-exported with `--plot-center` specifically for this review, surfaces are deterministic and identical).

Numbers referenced below are in `../summary_holdout.md` (axis tables), `../ANALYSIS.md` (labels, worst cases),
and the verdict lines quoted in `../../REPORT.md`.

## Region-separated holdout (the independent evidence)

### NO3B1208__NO5D1311 — [plan](NO3B1208__NO5D1311.plan.png) · [section](NO3B1208__NO5D1311.section.png)
Shape ratios to naive: canonicalres 0.9860, canonical 0.9776, tension 0.9717 (Axis-1 ratio table, NO3B1208 row).
The guard story of the corpus is here: canonicalres regresses +1.98% on this pair's soundings (just under the
+2% tripwire) while final canonical is clean at 1.0000 — the strip-profile allocation difference. Look at
whether the canonical panel tracks the green rung at least as well as canonicalres, and at the sections:
the reconstruction should sit between the bracketing levels without shelf artefacts.

### JP44MONC__JP54MONC — [plan](JP44MONC__JP54MONC.plan.png) · [section](JP44MONC__JP54MONC.section.png)
Shape ratios: canonical 0.9325 vs canonicalres 0.9216 — both better than naive, resolution-only slightly
better here. Note tension is *worse* than naive on this chart (1.0420). Guard is unmeasured for JP44MONC:
the truth cells do not overlap the coarse hull in converted public data (`snd n=0`), so this pair is
shape-only evidence — that is why it cannot confirm or deny depth-guard safety.

## Strongest positive case

### GR4APP12__GR5V6K03 — [plan](GR4APP12__GR5V6K03.plan.png) · [section](GR4APP12__GR5V6K03.section.png)
Shape ratios: canonicalres 0.8301, canonical 0.8663, tension 0.7112 — the largest canonical improvement in
the corpus. The plan shows the mechanism directly: naive's reconstruction swings far west of the green rung
in the northern half; canonical pulls it closer; dense tension nearly coincides with green. The visible gap
between canonical and tension is the residual that budget/density still leaves open. Caveat: tuned-region
overlap chart (GR4APP12 was in the tune file as a coarse chart with a different truth cell).

## Worst final-canonical regressions/risks

### GR3CFQQK__GR5QQK08 — [plan](GR3CFQQK__GR5QQK08.plan.png) · [section](GR3CFQQK__GR5QQK08.section.png)
The worst canonical shape regression: ratio 1.0142 (+1.4%). This is the GR3 development-overlap cell —
the chart whose broad depression drove the #191 design. The crop shows how subtle the regression is at
this scale: all variants reconstruct nearly the same line inside the bracketing band; differences are
small wiggles, not structural divergence. Compare with the exact causal evidence for the same chart:
`../../../gr3_headline/budget_ablation/GR3CFQQK_causal_separation.png` (deep-window deficit recovery
1.8% → 48.0% across the causal controls — the improvement axis this regression ratio does not see).

### AU439145__AU5HAS01 — [plan](AU439145__AU5HAS01.plan.png) · [section](AU439145__AU5HAS01.section.png)
Second canonical regression: ratio 1.0105 (+1.1%); canonicalres is worse here (1.0203), and dense tension
is worst (1.0616 — the per-chart +5% blocker that fails the tension verdict). Look at whether any variant
visually tracks the green rung; if none does, the chart's hidden-rung bench measures a feature none of
the insertion mechanisms capture, consistent with the flat-eye census (AU439145 has the largest flat-face
fraction in the corpus). One representative cell per coarse chart suffices: the hidden-rung bench is a
property of the coarse chart, so AU439145__AU5HIN01 adds no independent shape information.

### JP34NC8G__JP54NC8J — [plan](JP34NC8G__JP54NC8J.plan.png) · [section](JP34NC8G__JP54NC8J.section.png)
Worst final-canonical guard ratio in the holdout file: 1.0002 — i.e. no measurable regression; included
because it is the guard worst case, and because the shape ratio is 0.9832 with canonicalres slightly
worse than naive (1.0049). The guard tripwire is a sounding-RMSE quantity and is not directly visible in
these crops; the soundings (black dots) are the measurement population. What to look at: whether the
reconstruction keeps the same smooth character as the bracketing rungs near the sounding cluster.

## What is deliberately not rendered

The other 11 pairs add no independent visual information: cells sharing a coarse chart measure the same
hidden-rung bench, and the tune-file cells are development overlap by construction. If the author wants
any additional pair rendered, it is one command:
`python3 backlog/glm/derivative_height_contract/render_corpus_crops_191.py <PAIR> --corpus backlog/glm/derivative_height_contract/corpus191_controls`
(note: rows outside `render/` use per-variant worst-site windows, so cross-panel comparison is weaker).
