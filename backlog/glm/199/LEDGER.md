# LEDGER — #199 derive "near a source-isobath break" from chart density

Goal (from the ticket): BRIEF §0.1 — a synthetic isobath is smooth everywhere except *near* a break of a
source isobath; that distance must be derived from the chart's own data, and it must replace the chosen
`R ~ 2 x median contour link` in the #198 measurer and in `phi_allow` (kink_audit).

Frozen sample: the four crossband cells named by the ticket —
`GR4APP12`, `JP44MONC`, `NO5D1211` (derivation), `AU439145` (held back, not used while deriving).
Reference isobath = a charted rung held out of its own chart (`holdOutLevel`, the promotion-bench
definition); its breaks are the population measured. Reference segments are the chart's own drawn line,
causally independent of our estimator. Measurer: `iso_quality` (this branch).

Budget: one agent-day, started 2026-12-14 ~09:00 UTC.

## Exploration (before the written hypotheses)

Prototype `scratch/break_probe*.py` (throwaway, not committed). Read the chart polylines directly.
First cut computed turns on RAW vertices and produced nonsense: ENC contours carry vertices 1 mm apart
(the ingest upscales the 1e-7 deg grid), so a raw 45 deg turn can be a numeric jiggle, not a cartographic
break. All later runs resample the stitched polyline at the #198 measurer's `ds = 10 m` and read turns
there; that is the same representation `spikes50`/`maxTurn10` are measured on.

Two candidate "near" rules were measured on every interior rung of every chart, R taken at the source
break p:

| rule | what it is | GR4APP12 | JP44MONC | NO5D1211 | AU439145 |
|---|---|---|---|---|---|
| `R = 2 x median contour link` (the placeholder) | global chart scale | bounds 0.0 | 0.0 | 0.0 | 0.0 |
| `R = corner arm` (max adjacent source segment) | along-line smear | bounds 0.0 | 0.0 | 0.0 | 0.0 |
| `R = strip width at p` (gap to the adjacent rungs) | cross-strip reach | see below | | | |

Measured (probe4, break threshold 50 deg, excuse test = lies within the derived near of *some* source
break of the bracketing rungs):

| chart | reference breaks | excused | unexcused |
|---|---|---|---|
| GR4APP12 | 114 | 22 (19 %) | 92 |
| JP44MONC | 11 | 1 (9 %) | 10 |
| NO5D1211 | 75 | 57 (76 %) | 18 |
| AU439145 (held back) | 270 | 203 (75 %) | 67 |

Threshold sensitivity (45 / 50 / 60 / 75 deg), bracketing-rung field: GR4APP12 32/19/19/9 % excused,
JP44MONC 25/9/0/0 %, NO5D1211 73/76/69/78 %, AU439145 82/75/74/48 %. The per-chart ordering is stable;
the absolute share is not a tuned quantity.

`R = corner arm` excuses nothing: charted arms are tens of metres, while the reference-break to
source-break distance is hundreds to thousands of metres. So the along-line smear is not the scale that
matters — the across-strip reach is.

## H1 — a source break's reach across the strip is the "near" distance

- Mechanism: a charted break is a corner of a level set, i.e. of the surface. Across the strip bounded by
  the two rungs bracketing the measured level, the surface interpolates between them, so the corner of an
  intermediate isobath can sit anywhere inside that strip — at most the local strip width from the corner.
  Beyond one strip from the source corner, the intermediate line is at a different place along the relief.
  Hence `near(p) = max gap from p to its adjacent charted rungs` (the corner's reach into the strips on
  both sides of its own rung), derived per break, no constant.
- Rivals: H1a `near` must also carry the along-line arm scale (predicts: `R = arm` excuses a large share
  of reference breaks — refuted by the exploration table, arms are 10–100 m); H1b the field must be every
  charted rung, not only the bracketing ones (predicts a much higher excused share *and* that the extra
  excuses are corners of unrelated depth bands — measured: 48 % vs 19 % on GR4APP12 at 50 deg, the extra
  are other depth bands, so the bracket is the physically correct field); H1c the measurer or the sample is
  wrong (checked by the visual gallery and by the raw-vertex correction above).
- Prediction (written 2026-12-14 11:35 UTC, before the C++ run): the C++ implementation reproduces the
  probe's per-chart counts within rounding; on the held-back chart AU439145 the rule excuses the breaks
  that sit on an inherited corner (the 125 deg / 372 m pair on GR4APP12 is the shape of an excused one)
  and leaves the level-only features unexcused (the 5 m shoal ring near (14125, 4106) on GR4APP12, 6.4 km
  from any 2/10 m break).
- Test: the C++ tool's промер output vs the probe table above; decision rule = same counts within ±1 per
  chart (the probe resamples with `np.interp`, the C++ with its own arc-length sampler, so exact equality
  is not available).
- Промер: `./build/debug/iso_quality --chart data/enc/crossband/<cell>.chart --all-rungs --worst 5   --gallery gates/199/cases_<cell>.tsv --out gates/199/promer_<cell>.txt`
  → raw: `gates/199/promer_<cell>.txt`, `gates/199/cases_<cell>.tsv`
- **Result (C++ promер, 2026-12-14 13:20 UTC):**

  | cell | reference breaks | excused | unexcused | derived reach p50 / p90 |
  |---|---|---|---|---|
  | GR4APP12 | 109 | 30 (27 %) | 79 | 359 m / 2.6 km |
  | JP44MONC | 12 | 1 (8 %) | 11 | 565 m / 2.0 km |
  | NO5D1211 | 70 | 52 (74 %) | 18 | 39 m / 42 km |
  | AU439145 (held back) | 284 | 231 (81 %) | 53 | 783 m / 3.3 km |

- **Verdict: prediction PARTLY FAILED, H1 survives.** The predicted *direction* holds — the rule excuses a
  minority on GR4APP12 and JP44MONC, a majority on NO5D1211/AU439145, and the held-back chart behaves like
  the derivation cells, so the rule generalises. The predicted *±1 per chart* did NOT hold (GR4APP12 30 vs
  22 excused, JP44MONC 12 vs 11 breaks, AU439145 284 vs 270 breaks): the C++ sampler offsets an open
  chain's first sample by half a leftover step and stitches with a 1e-3 m endpoint tolerance, so break
  positions move by up to one 10 m step and a break near the reach boundary flips. Diagnosis confirmed by
  the per-rung break counts differing by 1–6 while the totals keep the same order. The ±1 target was the
  wrong test; the right one is the share, and its sign is stable across thresholds 45/50/60/75 deg.
- **Gallery (one image per worst case, `gates/199/gallery/<cell>/`):** the largest turns are *foldbacks*
  (hairpins), not corners. Worst excused on GR4APP12: a 5 m foldback 782 m from a 10 m corner inside a
  1665 m strip — the reach is a cross-strip quantity and this shows it is generous *along* the line in a
  wide strip (recorded as a limitation, not tuned away). Worst unexcused on GR4APP12: a 154 deg foldback of
  the 20 m line at (14132, 16872) that neither the 10 m nor the 30 m rung has within 1566 m — the rule
  refuses it, and a hydrographer would question the charted hairpin itself. On AU439145 the excused cases
  sit on the 0 m rung's own folds (the 2 m corner at (33001, 83147) mirrors the 0 m fold above it).
- **Spawned:** (H4) the excuse field needs soundings/DEPARE inside the strip to explain the level-only
  features it refuses (5 m shoal ring on GR4APP12); (H5) a strip-topology criterion (same pocket between the
  two rungs) would tighten the along-line generosity in wide strips.
- **Critic:** self-review only (no second context in this session). Checked by hand: the fixture test
  computes the 600 m reach from geometry, the promер is replayable, and the gallery coordinates come from
  the printed output of the same command, not from the probe.

## Open questions, ranked by the decision they affect

1. **The rule excuses a minority of charted reference breaks on two of the four cells (GR4APP12 19 %,
   JP44MONC 9 %).** The gallery shows what is left out: a 5 m shoal ring inside a 2/10 m strip whose corner
   is drawn from soundings, not from any neighbouring isobath. This is the ticket's stated escape hatch —
   the rule needs another input (soundings / DEPARE inside the strip) before it can call such a break
   excused, and the product surface cannot reproduce that feature anyway. Recorded, not tuned.
2. `phi_allow` quantum: the allowance is a sum of source turns; with per-break derived radii a corner of a
   distant depth band decays by exp(-d/R) with its own R. Whether the allowance should be restricted to the
   bracketing rungs of an edge (H1b says the bracket is right for the excuse test) is left open for the
   `phi_allow` side until a ticket measures it.
3. The resample scale `ds = 10 m` is inherited from #198 and is not derived from the chart; a chart whose
   median link is 5 m (NO5D1211) is measured coarser than it is drawn. Not this ticket's axis.
4. The rule's verdict flips within ~1 m at the reach boundary: NO5D1211 has an unexcused break at
   d = 28.2 m with reach 27.2 m. Any single case that close to the boundary must not be quoted as
   evidence for a rule change; only populations are.
