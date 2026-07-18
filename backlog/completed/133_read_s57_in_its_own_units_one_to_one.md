# 133 — Read S-57 in its own units, shifted to zero: a one-to-one ingest

**Status:** DONE (2026-07-18) · **Depends on:** #135 (landed) · **Author steer:** 2026-07-17 ("нельзя ничего
упрощать при чтении s57 карт!!! один в один надо переносить!!!" / "почему бы нам не читать в единицах s57,
только сдвинув их к нулю — там же уже целые есть") · **Supersedes:** DECISIONS 2026-07-17 (cm grid, #129 stopgap)

## 0. DONE — what landed (2026-07-18)

Two commits: **9b548b9** (chart format carries per-axis scaleX/scaleY; readChart backward-compatible with
legacy 3-token META; every chart.scale consumer updated) and **4a97600** (enc_to_chart.py native one-to-one
read + the collapsed промер).

**The ingest now carries the source's own S-57 integers** (`round(lon*1e7)`), shifted to zero, exact-integer
rescaled by `rx/ry ≈ cos(lat0)` (near-isotropic for Delaunay, still injective). No re-projection, no
re-rounding of the geometry.

**Acceptance — all met, measured on all 602 cells:**
- `collapsed=0` on every cell (the injectivity invariant; the ingest reports it and exits non-zero on n>0).
- worst residual anisotropy **5.07%** (one large low-latitude sheet; all others ≤2%); **0 cells** short of
  kGridMax budget.
- `crossing_audit --brief` → **0/602**.
- **US409860** (dead in #129) builds a 45 205-vertex mesh, `chart_audit` `degen=0 nan=0 origBad=0`.
- `case1_cv` runs; numbers ≈ unchanged from the cm grid (naive 8.1322 identical) — same seabed, near-isotropic.
- full suite green; CDT crossing guard untouched.

**One bug found & fixed mid-implementation** (kept honest for the article): my rescale ints were named
`a, b`, which the contour loop's `for a, b in zip(...)` rebound to point tuples — `(li-lon0)*a` then became
tuple-repetition of millions of elements (60s hang on a 28 KB cell). Renamed to `rx, ry`. Lesson: a closure
sharing a scope with a `for` loop is one careless name away from silent catastrophe; the промер (a tiny cell
timing out) is what exposed it.

**Left for the author (their WIP files, not swept into my commits):** DECISIONS 2026-07-17 (cm entry) and
JOURNEY still describe cm as current — they should note #133 landed and cm is superseded. The `data/enc/*.chart`
are re-ingested (gitignored, not committed). Fixture `tests/fixtures/real/enc_us5ny1cm_sub.chart` stays
legacy-3-token on purpose — backward-compat readChart handles it, and regenerating would churn a golden.

**Follow-ups now unblocked:** #134 (projection — the ~0.65% equirectangular error, now cleanly separable),
#137 (rigorous per-axis length/area diagnostics, observable at last). Re-baseline #123/#125/#127 on the new
grid (numbers moved slightly).

---


## 1. Goal

**The ingest must be an injective, order-preserving transfer of the S-57 geometry — no rounding, no
merging, no simplification.** Today it re-projects lon/lat onto a grid *we* invented and re-rounds on top
of a chart that was already quantized. That is the disease behind both #129 symptoms.

The invariant is not "the error is small". It is: **distinct source vertices stay distinct, and every
orientation the source had is the orientation we have.** That is a count, not a tolerance.

## 2. Why the #129 fix is not it

#129 moved the grid from decimetre to centimetre and argued from margin. Measured:

| grid | source-distinct vertices merged (602 cells) |
|---|---|
| dm (before #129) | **472 in US409860 alone** |
| cm (#129 stopgap) | **31**, across 18 cells |
| **native S-57 integers** | **0 — by construction** |

Merging two charted vertices throws no exception, so nothing caught this; the crossing guard only caught
the loud cousin of the same bug.

## 3. Design (measured, not proposed on spec)

**Grid = the source's own grid, shifted to zero, optionally scaled by an exact integer.**

```
X = (lon_int - lon0_int) * a        lon_int = round(lon * COMF)   # recovers the exact source integer
Y = (lat_int - lat0_int) * b        lat_int = round(lat * COMF)
```

- **COMF = 1e7 exactly** on this corpus — verified: every lon/lat is an exact multiple of 1e-7°, to
  double-representation noise. So `round(lon*COMF)` recovers the source integer *exactly*; this is a
  read, not a quantization.
- Integer subtract + integer multiply ⇒ **exact, injective, order-preserving** ⇒ one-to-one, and every
  `orient2d` sign is the source's own.

**Why a, b at all — the anisotropy.** lon/lat is not metric: 1e-7° of latitude is 1.11 cm everywhere, but
1e-7° of longitude is 1.11·cos(lat) cm. `orient2d` sign is invariant under positive diagonal scaling, so
**topology is correct regardless** — but `inCircle` is not, so Delaunay would be computed in stretched
space (triangles elongated at high latitude). Choose integers a/b ≈ cos(lat0) (continued fraction) under
the `kGridMax` budget and the grid becomes near-isotropic **while staying exact**.

**Measured across all 602 cells:**

| | native (a=b=1) | exact integer rescale |
|---|---|---|
| worst anisotropy | **377%** (arctic Alaska) | **5.1%** (one big overview cell); all others ≤2% |
| cells with no `kGridMax` budget | — | **0 / 602** |

It works because the two constraints anti-correlate: badly-anisotropic cells are high-latitude and
*small* (budget is ample — US4AK3QY: 81% → `70/127` → 0.005%), while cells with no budget are the huge
overview sheets, which are low-latitude and barely anisotropic anyway (US3HA04M: 6.8% → 5.1%).

**Range:** native spans fit `kGridMax` (2^29) with margin ×8.5 on the widest cell (US3HA04M, 6.28e7 ×
3.99e7); after rescale, 0 cells overflow.

## 4. The real price — `Quantizer` grows a second scale (split out as #135)

A lon/lat grid is anisotropic by nature, so world conversion needs `scaleX` / `scaleY`, and `META` must
carry both. **That refactor is #135 and must land first** — this task is a one-file change once it has.

Correcting an earlier claim in this file's own history: "25 files / 184 sites" was an unbroken-down grep
count. Measured properly, 164 of those are `toWorldX`/`toWorldY`/`toGrid` (already per-axis, no change)
and only **29** convert metres↔grid through a single scalar. See #135 §2.

The residual a/b anisotropy (≤5%) must NOT leak into reported metres — with two exact scales it only
affects Delaunay *shape*, never a reported number.

## 5. Промер ([[task-needs-check-sounding]])

- **In the ingest itself, not a scratch script** ([[diagnostics-into-base-code]]): `enc_to_chart.py` must
  report `collapsed=<n>` — distinct source vertices vs distinct grid vertices — and **fail loudly on
  n > 0**. That number is the whole task's invariant; it must be impossible to regress silently.
- `tools/crossing_audit --brief data/enc/*.chart` → **0 / 602** (must stay 0).
- **Acceptance:** collapsed = 0 on every cell; crossings 0/602; `chart_audit` `origBad=0`; full suite
  green; the CDT guard still fires on synthetic crossing input.
- **Regression watch:** every real-chart number shifts again (new grid). Re-baseline #123/#125/#127 after.

## 6. Out of scope — but found and must not be forgotten (see #134)

The projection error is **larger than everything above** and is a separate concern: `mx = 111320·cos(lat0)`,
`my = 111320` is a sphere scaled by one mean-latitude parallel — **+0.65% N–S (362 m over 56 km), −0.08%
E–W** vs true WGS84 geodesics on US409860. It is *anisotropically* wrong, so it distorts **shape**. It is
topologically harmless (smooth, monotone ⇒ cannot make crossings), which is exactly why it survived
unexamined. This task removes rounding from the *geometry*; it does not fix the *metric*. Note that a
one-to-one lon/lat grid **decouples** the two cleanly: geometry becomes exact integers, and the metric
becomes a read-only conversion that can be made properly geodetic without ever touching the geometry.

## 8. Why this is safe to hand to Haiku — once #135 is in

- **One file.** `tools/enc_to_chart.py`. The C++ side is #135's job and is done by then.
- **The oracle is a count, not a judgement:** `collapsed == 0`, and the ingest reports it itself and
  **exits non-zero on n > 0** (§5). A wrong answer cannot be mistaken for a right one.
- **No design decision is open:** the formula is written out in §3; `a`/`b` come from a continued-fraction
  approximation of `cos(lat0)` bounded by `kGridMax / span` per axis, which is deterministic arithmetic
  with no taste in it.
- **Verified feasible on real data before being specified** — COMF=1e7, ×8.5 range margin, 0/602 cells
  short of budget, worst anisotropy 5.1%. The executor is implementing a measured result, not exploring.
- **Stop condition:** if any cell reports COMF ≠ 1e7, STOP and ask — the whole design rests on it, and it
  was verified on this corpus, not on the S-57 standard in general.

## 7. Guardrails

- The CDT crossing guard stays up and its test stays ([[question-guards-before-removing]]).
- No snap-rounding (BRIEF §8.2 stays deferred); this *removes* rounding rather than legitimising it.
- Do not "simplify" anything on the way in — no DP, no dedup, no smoothing. Real ENC contours are already
  generalized ([[synthetic-chart-is-fabricated-input]] binds the fabrication side only).
