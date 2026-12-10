# Flat Floors & Sunken Depths — Overnight Report (backlog/glm/flat_floors)

Autonomous idle run of 2026-12-09/10 (branch `glm/night-flat-floors`, base `origin/master` `0d83efb`).
Mandate: `IDLE_TASK.md` in this directory. The author opened the deployed viewer
`http://<viewer-host>/leadline-6826254c/viewer.html`, saw a flat channel bottom and sunken depths,
and ruled: **no flat floors between isobaths**. This report answers with measurements: what the
author saw, what the product actually computes, what was fixed, and what remains.

## 1. What the author actually saw (root cause of the complaint)

The deployed scene (`leadline viewer-export`, commit `6826254c`) contains only four lab surfaces:
`surface/naive`, `surface/strip-tin`, `surface/geomorph`, `surface/thalweg`. **The registry product
surfaces (`canonical`, `tension`) are absent.** The viewer shows the FIRST surface in the list by
default — `surface/naive`, the raw P1 reference — which holds a flat 10.00 m across the whole
channel mouth (truth 9.2–9.6) and terraces at exactly 15.00/20.00 m. The sunken-depth landmarks
(`thalweg #2` truth 6.77 vs surface 13.86) are the old lab `thalweg` estimator field, not the
product. The complaint is about the *display*, and the display did not carry the product at all —
the already recorded SURFACE_IDENTITY_AUDIT finding (slice 2), now fixed (§4).

## 2. Product on the viewer scene (D1, commit `298325a`)

`scene_product_probe.cpp` builds `naive | canonical | strip | tension` through the #161 registry on
the same analytic chart (`buildStage4Mesh(truth, 3125)`), samples the author's transects against
truth, and runs a water-only census (analytic land excluded like a masked face).

Transect `y = 347` (the author's channel cut), canonical vs truth:

| x, m | truth | naive | canonical | tension |
|---|---:|---:|---:|---:|
| 250 | 9.26 | 10.00 | 10.00 | 9.95 |
| 350 | 9.26 | 9.99 | 9.84 | 9.87 |
| 450 | 9.16 | 10.00 | 9.59 | 9.47 |
| 550 | 10.04 | 10.00 | 10.00 | 9.90 |

- naive holds a 350 m flat run at exactly 10.00; canonical's longest interior flat runs are 65 m
  (240–305) and 100 m at 9.67; typical deviation in the strip is +0.4–0.5 m (P1/tension smoothing
  toward rungs), max +1.25 m at the channel entry.
- Sunken-depth landmark `thalweg #2` (451.7,147.0): truth 6.77 → naive 10.00, **canonical 8.58**,
  tension 8.31. `thalweg #4`: truth 14.24 → naive 15.00, **canonical 14.80**.
- Whole-scene lattice census (36 887 water samples, step 5 m): artificial shelves (flat at a rung
  while truth is >0.5 m away) **naive 3489 → canonical 1018 → tension 1159**; pits (>1 m deeper than
  truth) naive 6874 → canonical 6561 → **tension 5126**.

## 3. Where the remaining canonical shelves come from (D4 evidence)

Evidence dumps (`scene_product_probe <x0> <y0> <x1> <y1>`) and the census clusters leave two classes,
both already recorded in the project as open frontiers — no mechanical product bug found on this
scene:

1. **Deep-bowl allocation starvation.** The 20 m shelf in the deep bowl (truth 22.5–25.5): canonical
   inserts **7** vertices in the 170×150 m bowl (Dean strip-profile heights 18.6–19.1) despite
   charted soundings 22.8–24.79 inside it. This is exactly the GR3CFQQK causal class recorded in
   #191 ("the next architecture question is the evidence-bearing depression class").
2. **Sparse-evidence interpolation bias.** The 15 m channel terrace (truth 17.3–18.0, canonical
   15.5–15.9) and the +0.4–0.5 m strip bias: the chart carries no rung above 15 there and no nearby
   soundings; the bracket [15,25] is honest but unexercised. AGENTS.md §5: depth accuracy at sparse
   soundings is structurally insertion-hostile.
3. **DEPARE coding vs chart evidence.** The scene's single DEPARE [10,20] contradicts its own
   soundings (6.77–24.79). `depareClamped=0` on this scene — the clamp never fired, the DEPARE
   bracket is NOT the binding constraint; 959 overdeep census samples near the bowl trace to the
   surface following the chart's own deeper soundings (census separates them as
   `depareSoundingConflict=65` with its own line).

## 4. What was fixed tonight

1. **Viewer shows the product** (D3, commit `c115fa6`): `viewer-export` now emits `surface/canonical`
   (first = default visible) and `surface/tension` through the registry, each with its own isobath
   layer (`map/contours-canonical`, `map/contours-tension`). Lab estimator fields are renamed
   `surface/strip-tin (lab)`, `surface/geomorph (lab)`, `surface/thalweg (lab)`. Test expectations
   updated; Debug `ctest` 3/3 green on the rebuilt binary. Deployed (§7).
2. **Census instrument** (D2, commit `01f1e38`): `flat_floor_census.cpp` — lattice census over water
   with LNDARE masking, shelves split into DEPARE-declared / artificial-vs-truth, pits vs truth,
   overdeep-vs-DEPARE separated from DEPARE-vs-own-soundings, connected shelf clusters ranked by
   artificial count, ROW lines for plotting. Reproduces the known cases:
   - scene: naive 3489 / canonical 1018 / strip 1331 / tension 1159 (matches `scene_product_probe`);
   - blind-pit interior: naive **168/168** shelf samples, canonical **0/168**, strip 168/168,
     tension 2/168 — matches the #191 acceptance direction (probe rerun on this tree: naive 31/31,
     canonical 0/31, frac 0.368).
   Fixture note: the blind-pit chart must carry the probe's ladder `{2,5,10}` — with `{5,10}` the
   DEPARE [2,10] survives `filterRedundantDepare` and its ceiling clamp pins the pocket seeds back
   at the 10 m shelf (`clamps 0/7`, canonical stays flat). Fixture-coding sensitivity, not a product
   defect; recorded here so the next reproduction does not rediscover it.
3. **Typed-input re-baseline** (background): 24 cells reconverted with the current typed converter
   (`data-local/crossband_typed/`), `crossing_audit` 0/7 coarse charts; frozen corpus 17 pairs × 6
   variants rerun on typed inputs (§6).

## 5. Real-chart census (D2b)

Ran on the 7 typed corpus coarse charts (canonical + naive) and the channel charts
(`US5BALAD`, `US5BALAE`, `US5BALAF`, `trench_80`, `enc_us5ny1cm_sub`), step 25 m. Results table in
`census/` (summary below). NOTE: evidence-only mode (no dense truth for real charts) — the
"artificial" count needs truth, so real-chart numbers are shelves split declared/unexplained plus
overdeep-vs-DEPARE.

| chart | surface | water samples | shelf@rung | DEPARE-declared | overdeep | conflicts |
|---|---|---:|---:|---:|---:|---:|
| AU439145 | canonical | 6,678,694 | 250,280 | 250,276 (99.998%) | 18,988 | 31 |
| AU439145 | naive | 6,678,387 | 264,940 | 264,936 | 18,697 | 31 |
| GR3CFQQK | canonical | 5,543,540 | 102,336 | 87,759 | 206 | 1,074 |
| GR3CFQQK | naive | 5,542,748 | 121,021 | 106,033 | 223 | 1,126 |
| GR4APP12 | canonical | 2,921,068 | 9,845 | 9,503 | 23 | 1,855 |
| GR4APP12 | naive | 2,921,310 | 11,592 | 11,249 | 23 | 2,644 |
| JP34NC8G | canonical | 2,438,966 | 228,689 | 191,188 | 941 | 0 |
| JP34NC8G | naive | 2,440,127 | 255,482 | 217,972 | 717 | 0 |
| US3EC08M | canonical | 11,126,279 | 550,934 | 4,884 (0.9%) | 0 | 78,245 |
| US3EC08M | naive | 10,479,642 | 504,397 | 5,055 (1.0%) | 0 | 77,276 |
| JP44MONC | canonical | 1,764,482 | 144,724 | 128,101 | 2,934 | 0 |
| JP44MONC | naive | 1,746,486 | 140,758 | 127,196 | 2,951 | 0 |
| NO3B1208 | canonical | 25,830,645 | 1,243,452 | 1,116,584 | 2,289 | 44,412 |
| NO3B1208 | naive | 25,810,886 | 1,555,686 | 1,419,984 | 2,386 | 39,998 |
| US5BALAD | canonical | 84,588 | 6,441 | 14 | 0 | 206 |
| US5BALAE | canonical | 82,942 | 2,411 | 177 | 443 | 2,074 |
| US5BALAF | canonical | 37,151 | 1,509 | 0 | 20 | 211 |
| trench_80 | canonical | 70,638 | 0 | 0 | 0 | 0 |
| enc_us5ny1cm (NYC) | canonical | 40,525 | 1,616 | 0 | 0 | 0 |

Completed runs: 19/19, 0 timeouts.

Readings:

- canonical reduces shelves-at-rung vs naive on GR3 (−15.5%), GR4 (−15.1%), JP34 (−10.5%), AU
  (−5.5%). The US3EC08M count goes the other way (canonical 550.9k vs naive 504.4k) — the tension
  height solve sits ON rung levels more often there; without dense truth the flat-at-rung count is
  not a verdict, and the US3-specific finding is its DEPARE-vs-evidence friction below.
- AU's fjord shelves are essentially ALL DEPARE-declared (basin area coding); the US harbour chart
  is the opposite — 99.1% of its flat-at-rung samples sit where the DEPARE coding does NOT declare
  them, and 78,245 samples reproduce charted evidence (soundings/contours) deeper than their area's
  ceiling: the US chart's DEPARE coding and its own evidence disagree massively. That is a
  chart-coding census class, not a product defect (the surface must follow soundings and contours).
- "Conflicts" column: samples the census classified overdeep-vs-DEPARE but reclassified after
  finding deeper charted evidence in the same area bracket; grouping is by bracket, not area id
  (DepareIndex does not expose ids) — approximate, noted for follow-up.
- ALL 19 runs completed (0 timeouts). JP44MONC is the second count-reversal (+2.8% canonical vs
  naive); NO3B1208 is the biggest reduction (−20.1%). The channel charts: trench_80 census-clean at
  the census rung list (its depths live at 160–280 m); NYC harbour carries 1,616 flat-at-rung
  samples with ZERO DEPARE declarations — the dredged harbour's flats are unexplained by coding,
  the clearest real-chart target for a follow-up evidence-quality ticket.

## 6. Typed-input corpus re-baseline + noise floor (D5 guard)

Frozen corpus (`corpus/tune.txt` + `corpus/holdout.txt`, 17 pairs × 6 variants) on typed charts,
harness `corpus_typed.sh`, capped cells (6000 MB, 3600 s): **102/102 cells, 0 failures**.
Summaries: `corpus_typed/summary_{tune,holdout,full}.md`.

Hold-out-file verdict lines (frozen #154/#167 shape-first rule):

| variant | shape geomean | ci95 | rule |
|---|---:|---|---|
| canonicalres | 0.9597 | [0.9091, 0.9998] | MET |
| canonicaltopores | 0.9822 | [0.9658, 0.9980] | NOT MET |
| canonicaltopo | 0.9903 | [0.9642, 1.0124] | NOT MET |
| **canonical (product)** | **0.9594** | **[0.9218, 0.9932]** | **MET** |
| tension | 0.9395 | [0.8478, 1.0134] | NOT MET |

- The typed-input re-baseline reproduces the legacy #191 corpus verdict essentially unchanged:
  canonical 0.9594 [0.9218, 0.9932] vs the legacy 0.9594 [0.9217, 0.9927] — typed-wall ingest does
  not measurably move the corpus (consistent with the #172 typed-input correction note).
- One control shifts across the threshold: `canonicalres` ci95 upper 1.0008 (legacy, NOT MET) →
  0.9998 (typed, MET). The ordering canonical < canonicalres in interval tightness is unchanged
  (0.9932 vs 0.9998); no promotion consequence follows from this run (the decision belongs to
  #170/#161 with the author).


**Noise floor (D5).** `US3EC08M__US5BALAD`, variant `canonical`, typed charts, current head
`0d83efb`: 5 plain (ASLR on) + 2 `setarch -R` runs of `crossband_bench` are **identical on every
metric** (nodes 183810, snd rmse 1.028, iso recon mean 107729.490, flat 307787); the only byte
difference across the 7 runs is the `wall_s` timing line. The DEFECT_ASLR repro
(`naive_worst_probe --step 25 --no-fused --tension`) was rerun on the typed chart (3+2 runs) and on
the LEGACY chart exactly as recorded in DEFECT_ASLR.md (2+2 runs): **all byte-identical, ASLR on
and off**. The address-dependent wobble (up to ~1.3 m recon mean, documented 2026-12-07 at head
`3055e22`) does NOT reproduce at this head — it was fixed or masked somewhere in the #191/#192 wave
(root cause was never found; the repro command is in DEFECT_ASLR.md). Raw runs:
`noise/` (crossband) and `noise_probe/` (probe, typed + legacy).


## 7. Deploy


**Executed 2026-12-09 22:32 MSK.**

- Backup: `<webroot>/leadline-6826254c.bak-20261209-2232` (full copy of the live dir).
- Staging dir `leadline-96844770` served the new bundle (HTTP 200, scene contains
  `surface/canonical`), then the bundle replaced the live files; staging dir removed afterwards.
- Live verification: `http://<viewer-host>/leadline-6826254c/probe_scene.js` HTTP 200, first surface
  `surface/canonical`, full order `[canonical, tension, naive, strip-tin (lab), geomorph (lab),
  thalweg (lab)]`; `viewer.html` and `viewer.js` HTTP 200. The product surface is now the
  default-visible surface at the author's URL.
- Nothing else on the host was touched. Only the scene changed on the product side (no surface-path
  code change tonight), so no corpus gate was required before deploy; the corpus re-baseline still
  runs to completion (§6) as the promised background evidence.


## 8. Proposed DECISIONS wording

- The static viewer scene is a display surface: the registry product surfaces are emitted first
  (default-visible) and lab estimator fields carry a `(lab)` label (SURFACE_IDENTITY_AUDIT slices
  2–3 for the legacy viewer). Confidence stays a 1.0 placeholder until #171 threads per-segment
  confidence into the scene.
- The flat-floor census joins the measurement canon: shelves-at-rung split into DEPARE-declared and
  artificial-vs-truth, pits vs truth, overdeep vs DEPARE separated from DEPARE-vs-own-soundings.
- Remaining canonical flat-floor classes on the scene are the recorded open frontiers (#191
  evidence-bearing depressions; sparse-evidence bias), not new defects.

## 9. Not done / open

- No product-path (surface) code change was justified by tonight's evidence: the scene's remaining
  shelves are the two recorded classes; the blind-pit gate passes on this tree. The author's rule
  "no flat floors" is satisfied *by the product on this scene to the extent the chart evidence
  allows* — the residual +0.4–0.5 m strip bias and the bowl shelf need the #191 frontier work
  (evidence-bearing depression allocation), not a hot fix.
- The corpus typed re-baseline and noise floor: see §6 status.
- Runaway-memory synthetic ring defect (channel_study DEFECT_RUNAWAY_MEMORY.md): not touched.
- ASLR nondeterminism root cause (DEFECT_ASLR.md): not touched this night; noise floor quantifies it.
