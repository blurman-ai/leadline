# ENC usage bands, the ladder rule, and cross-scale transfer — digest

Added 2026-07-17 (#127b, author steer: "веса и нормали я хочу получить из крупномасштабных известных
построенных сплайнов и применить для апскейла"). Topic: **is a prior learned on a detailed chart
transferable to a coarser one?** — the premise behind harvesting spline normals/weights from
large-scale charts to upscale small-scale ones.

**REFERENCE ONLY — not ground truth.** Per-entry confidence flags follow `docs/refs/README.md`:
`[verified from document]` = the quote/table was read out of the local PDF **in this session by the
author of this digest**; `[agent-reported]` = a research agent retrieved and quoted it, **not
independently spot-checked** — verify before citing externally.

Complements `CHART_STANDARDS_GENERALIZATION_DIGEST.md` §E (sounding-selection rules — the *forward
model*); this file covers the **scale hierarchy** and what survives across it.

---

## A. The band hierarchy and the contour intervals (the killer table)

**NOAA (2024). *NOAA ENC Design Handbook*, June 1 2024, Office of Coast Survey.**

- Nesting, verbatim: "The new ENC layout consists of nested rectangular cells… **Sixteen larger scale
  ENC cells fit inside one cell of the next smaller scale band.**" `[verified from document]`
- **Table 3, Standard Metric Depth Contour Intervals** `[verified from document]`:

| Band | Purpose | Scale | Depth contours (m) |
|---|---|---|---|
| 2 | General | 1:700,000 | 20, 50, 100, 150, 200, 300… |
| 3 | Coastal | 1:350,000 | **20**, 30, 50, 100, 150, 200… |
| 3 | Coastal | 1:180,000 | **10**, 20, 30, 50, 100… |
| 4 | Approach | 1:90,000 | 5, 10, 15, 20, 30, 50… |
| 4 | Approach | 1:45,000 | 2, 5, 10, 15, 20, 30, 50… |
| 5 | Harbor | 1:22,000 | 2, 5, 10, 15, 20, 30, 50… |
| 5 | Harbor | 1:12,000 | **2, 3, 4, 5, 6, 7, 8**, 10, 15, 20, 30, 50… |
| 6 | Berthing | 1:2,000–1:4,000 | 2, 3, 4, 5, 6, 7, 8, 10, 15, 20… |

- Caveat in the same section, verbatim: "For larger scale ENCs, depth contours for **3, 4, 6, 7, and
  8 meters will only be compiled in areas with a gently sloping bottom**. In areas with extremely
  steep bathymetry, the 2 and 5 meter contours may also be omitted." `[verified from document]`
  → the fine rungs are **themselves conditional on morphology**: they exist where the bottom is
  gentle and vanish where it is steep. A prior harvested from them is sampled on gentle bottoms.

**Consequence for the transfer idea:** band 5's shallow morphology (3/4/6/7/8 m) has **no contour
representation at all** on band 3. Shared rungs across the 3↔5 gap are only 10/20/30/50. Whatever is
learned from the fine rungs has no coarse-chart rung to be applied to.

## B. The ladder rule — the premise, stated normatively

**Skopeliti, A., Stamou, L., Tsoulos, L., Pe'eri, S. (2020). "Generalization of Soundings across
Scales: From DTM to Harbour and Approach Nautical Charts." *ISPRS Int. J. Geo-Inf.* 9(11), 693.**
DOI 10.3390/ijgi9110693. CC-BY. Local PDF retrieved 2026-07-17 (session-scoped).

- Ladder, verbatim: "The sounding generalization procedure follows the **'ladder approach'** … i.e.,
  **any sounding portrayed on a smaller scale chart should also be depicted on larger scale charts**"
  and "compiling from the original source data into the largest scale chart and then compiling the
  next smaller scale using the largest scale chart as source." `[verified from document]`
- Safety/shoal rule as they quote S-4: shoals retained, "**sufficient numbers of deep soundings
  should be retained to show the full range of depths**." `[verified from document]`
  → the chart is shoal-**biased**, NOT shoal-**minimal**. Do not model it as a clean shallow envelope.
- **Table 3 — rhombus (fishnet) cell size** `[verified from document]`:

| Scale | Rhombus cell (m) | R (m) |
|---|---|---|
| 1:10K | 125 | 62.5 |
| 1:20K | 250 | 125 |
| 1:40K | 500 | 250 |
| 1:80K | 1000 | 500 |

  → the selection window is fixed in CHART units, so its **ground** size scales linearly with the
  scale denominator. Band 5 @1:12K ≈ 150 m vs band 3 @1:180K ≈ 2.2 km ⇒ **~15× linear / ~225× areal**
  density drop. *(That band-3 extrapolation is ours, not the paper's — Table 3 stops at 1:80K.)*
- Selection classes (their §3): **Prime** = shallowest per cell (+ deepest if ≥20% deeper);
  **Background** = deepest per cell where no Prime; **Fill** = shallowest and deepest;
  **Morphology** = added to support relief portrayal. `[agent-reported]`
- Table 2 — sounding separation at chart scale: 0–10 m → 1.00–1.25 cm; 11–25 m → 1.25–1.50;
  26–75 m → 1.50–2.00; >75 m → 2.00–2.50. `[agent-reported]`

**IHO S-67, *Mariners' Guide to Accuracy of Depth Information in ENCs*, Ed. 1.0.0** — defines
"**vertical consistency**" across usage bands and restates the ladder ("any sounding on the smallest
scale chart will also be present on the largest scale"). Also CATZOC/ZOC depth accuracy bands
(A1/A2: 20 m position, ≥0.5–1 m; B: 50 m, ≥1 m; C/D/U: 500 m, ≥2 m), and notes inadequate surveys
"may not be 'shoal-biased' in their selection of recorded depths." `[agent-reported — no local PDF,
verify before external citation]`

## C. Contours do NOT nest — they are displaced, one-sidedly

**Skopeliti, A., Tsoulos, L., Pe'eri, S. (2021). "Depth Contours and Coastline Generalization for
Harbour and Approach Nautical Charts." *ISPRS Int. J. Geo-Inf.* 10(4), 197.** DOI 10.3390/ijgi10040197.
CC-BY. Local PDF retrieved 2026-07-17.

- Verbatim: "soundings with depth value greater than 4 m e.g., 4.04, 4.06, 4.07 … are rounded to 4 m
  according to the rounding specifications [S-4]. Thus, these soundings appear as missed by the
  generalized 4 m depth contour. In order to ensure consistency, the 4 m depth contour should be
  shifted and forced to pass through all 4 m soundings. Consequently, **the proposed procedure in
  this study is to shift the contours towards the deeper side**." `[verified from document]`
- **Precision matters here:** this is *the paper's proposed procedure*, not a blanket statement that
  every real chart's contours were displaced this way. The one-sided *direction* (deeper = safe side)
  is the shared principle; the *magnitude* on any given real cell is unmeasured.
- Also reported: "displacement of the generalized depth contours seaward to the deep areas"; and that
  Zhang & Guilbert's multi-agent output is "over-smoothed" in seafloor morphology. `[agent-reported]`

**Why this specifically poisons a normals/weights prior:** in leadline the contours are the
**constrained, immutable edges** of the TIN (CLAUDE.md §2). A prior tied to contour geometry
therefore transfers a *systematically displaced skeleton*, not just noisier values. The band-3 10 m
contour is not the band-5 10 m contour.

## D. The legacy corpus caveat — the ladder may not hold in `data/enc/`

**NOAA. *National Charting Plan: A Strategy to Transform Nautical Charting*, Office of Coast Survey.**
Reports that ENC limits were "inherited directly from [the] corresponding paper chart", yielding
"**1,226 irregularly shaped cells compiled at 131 different scales**", now being reschemed to ≤20
standardized scales explicitly to improve consistency and edge matching. `[agent-reported — verify]`

→ **The ladder is normative for NEW compilation, not a property retroactively true of the legacy
cells we download.** S-67/S-4 describe how charts *should* be made; the corpus in `data/enc/` was
compiled independently across decades from different surveys. **This must be measured, not assumed.**

## E. Cross-LoD consistency in general cartography (the field's own verdict: it's hard)

- **Mustière, S., Devogele, T. (2008). "Matching Networks with Different Levels of Detail."
  *GeoInformatica* 12, 435–453.** DOI 10.1007/s10707-007-0040-1. Cross-LoD matching needs geometric +
  attributive + topological evidence; differences across LoD are **structural, not just resolution**.
- **Sheeren, D., Mustière, S., Zucker, J.-D.** — consistency assessment between multiple
  representations; cross-LoD inconsistency is a recognized, *measured* problem.
- **Hampe, M., Sester, M. (2004); Anders, K.-H., Bobrich, J. (2004)** (ICA Workshop on Generalisation
  and Multiple Representation, Leicester) — MRDB: one database, multiple LoDs, objects **explicitly
  linked**.
- **Zhang, X., Ai, T., et al. (2016). "Propagating Updates of Residential Areas in
  Multi-Representation Databases Using Constrained Delaunay Triangulations." *ISPRS IJGI* 5(6), 80.**
  DOI 10.3390/ijgi5060080. **CDT-based cross-scale propagation, no raster** — structurally the closest
  published match to leadline's machinery. Their own framing: large→small propagation "remains
  challenging, because the same entity is often portrayed differently in maps at different scales."

All `[agent-reported]`.

## F. Exemplar-based super-resolution of terrain — the two transferable lessons

**Hu, G., Jiang, Y., Li, S., Xiong, L., Tang, G., Mariethoz, G. (2024). "Super-resolution of digital
elevation models by using multiple-point statistics and training image selection." *Computers &
Geosciences* 191, 105688.** DOI 10.1016/j.cageo.2024.105688. `[agent-reported]`

- Super-resolves a coarse DEM from a **training image** (exemplar) — the closest published analogue
  of the "harvest from the detailed chart" premise. **Grid: REQUIRED (raster) → not adoptable here.**
- Two contributions are exactly our risk surface, and both are worth stealing as *lessons*:
  1. **Training-image SELECTION is a first-class problem**, not a detail — which exemplar you pick
     dominates the result.
  2. **Detrend before transferring:** "raw terrain data are often non-stationary and characterized by
     trends, while terrain residuals are generally stationary" → transfer the **residual**, never the
     raw surface or its raw gradients.
- Related raster-only DEM-SR work (listed, not adoptable): DEM SR Transformer (*IJAEOG* 2023,
  doi:10.1016/j.jag.2023.103496); trend/residual decomposition SR (*Int. J. Digital Earth* 2024,
  doi:10.1080/17538947.2024.2356121); internal+external learning SR (*Remote Sensing* 14(9):2181,
  2022). Consistent published finding: **cross-terrain generalization degrades**, and test regions
  near training regions give "**overly optimistic**" results via spatial autocorrelation.
- **Mariethoz, G., Caers, J. (2014). *Multiple-Point Geostatistics: Stochastic Modeling with Training
  Images*. Wiley** — the textbook for the exemplar/training-image paradigm.

## G. Verdict on the premise (what the literature actually supports)

**The premise is half-true in a way that guts the framing, and the decisive fact is unmeasured.**

1. **If the ladder holds, band 3 ⊂ band 5 where they overlap** — so inside the band-5 footprint the
   coarse chart contributes **zero** information; you would simply use band 5. The idea is therefore
   not "upscale the sparse chart" but **extrapolate a prior beyond the fine chart's footprint** —
   a covariate-shift problem, and it must be named as one.
2. **The covariate shift is structural.** Band 5 exists where harbours are: dredged channels,
   engineered basins, quay walls, maintained flat beds. Band 3 is open coastal shelf. The exemplar is
   a sample of *engineered* bathymetry. And per §A the fine rungs are compiled preferentially on
   *gently sloping* bottoms — a second, independent selection toward the benign.
3. **Three documented one-sided distortions hit a gradient/normal prior specifically:** contour
   displacement toward deep (§C); shoal-prioritized selection over a window that scales with the chart
   (§B — an extreme-order statistic over 150 m and over 2.2 km are *different operators*, and the bias
   grows with local relief, i.e. it is correlated with the very morphology being reconstructed);
   downward rounding (§C).
4. **No published study measures band-to-band bathymetric agreement on real ENCs** (searched
   2026-07-17). Combined with §D, the ladder cannot be assumed for our corpus.

**Therefore the go/no-go промер, before any prior is built** — one number:

> **(a) Subset rate.** Take a band-3 cell and the band-5 cells nested inside it (16:1, §A). What
> fraction of band-3 soundings appear verbatim (position + depth) in band 5? The ladder predicts
> ~100%. **If it is low, the premise collapses and nothing downstream is worth building.**

### G.1 (a) RUN on our corpus, 2026-07-17 — the transfer geometry does not exist here

Промер `tools/scale_band_subset.py` (reads RAW ENC lon/lat, not our per-chart-localized `.chart` —
see §D and backlog #134). Result on **every** cross-band overlap our corpus actually has:

| coarse (band-3) | fine (band-4/5) | coarse pts | inside fine footprint | subset rate |
|---|---|---|---|---|
| US3CA14M | US5CA13M (SF Bay) | 2804 | **1** | 0% |
| US3CA52M | US5CA13M | 2563 | **0** | — |
| US3NY01M | US5NY1CM (NY) | 901 | **0** | — |
| US3NY1AE | US5NY1CM | 427 | **0** | — |

**The ladder test is not runnable here — not a null result, a data wall — and the reason is itself
the answer.** The only cross-band overlaps in the whole corpus (585 cells with SOUNDG) are
coastal(band-3) ⊃ harbour(band-4/5); we have **no adjacent-band cells sounding the same water**, and
**zero band-4-approach cell overlaps either band-5 harbour cell**. Worse, where a coastal cell
geometrically *contains* a harbour cell, its soundings are over **disjoint water**: US3CA14M has 2801
of 2804 points in the open Pacific *west* of the Golden Gate (lon < −122.5) and **none inside** SF Bay
(lon > −122.48) where US5CA13M's 3038 points live. Coastal charts do not sound the harbour interior.

**Consequence for the transfer idea:** there is no shared seabed on which a harbour-learned prior
could be applied to a coastal chart — the premise's *geometry* is absent from the data, before any
question of whether the ladder's *values* agree. To even pose the subset test you would need a harbour
cell and the approach cell whose soundings extend into that same harbour; our download has no such
pair. The cross-band branch is therefore **closed for this corpus** (to reopen it, fetch an
approach+harbour pair over one estuary, e.g. a US4 approach cell that overlaps a US5 harbour cell).

Then, only if (a) passes:
> **(b) Contour displacement sign test** — for shared rungs only (10/20/30/50), signed distance from
> the band-3 contour to the band-5 contour. Theory (§C) predicts overwhelmingly one-signed (deeper).
> If it is not, the published generalization model does not describe our data.
>
> **(c) Envelope violation** — build the TIN from band-3 data, evaluate at band-5 sounding positions,
> count where the band-3 TIN is *deeper* than the band-5 sounding. This is Masetti et al. 2018's
> tilted-triangle test retargeted chart-vs-chart (see `CHART_STANDARDS_GENERALIZATION_DIGEST.md` §E).

**And if anything transfers at all**, the literature says it is **detrended residual morphology**,
selected by geomorphic similarity rather than by availability (§F), bounded by the one-sided safety
constraint rather than fitted to a mean — not a surface and not its raw gradients.

## Where this feeds the project

Task **#127b** (normals/weights transfer from large-scale charts — the premise this digest tests);
`backlog/wip/127_*` (the предшествующий negative: the between-contour *shape* is not transferable —
and note that its failure mode, a prior learned with a quantity the query will not have, is the same
family of trap as (a) above). `tools/normal_gap.cpp` is the feasibility eye on the *within*-chart
version of the question (thin one chart, dense original = truth) — it needs no cross-band premise and
is therefore the cheaper path. Sounding-selection *rules* live in
`CHART_STANDARDS_GENERALIZATION_DIGEST.md` §E, not duplicated here.
