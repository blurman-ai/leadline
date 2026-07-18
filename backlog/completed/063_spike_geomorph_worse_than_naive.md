# 063 — SPIKE: CT surface SYSTEMATICALLY worse than naive by RMSE on real data

- Type: **SPIKE** (investigate, do NOT fix blindly — this is a fork about headline number BRIEF §7)
- Stage: 4 (surface/validation)
- Opened: night audit of 100 real EMODnet tiles (2026-06-22, JOURNEY 31)
- Related: 055 (smoothness), 043 (Coons vs P1), 033/038 (metrics), TIMELOG ("naive P1 not beaten")
- Status: **wip** · Start date: 2026-06-23

## Fact (on real data)

`audit_grid` audit on 100 UNIQUE EMODnet bathymetric tiles: on **EVERY** tile geomorph
(Clough-Tocher C1 surface) gives RMSE-vs-truth WORSE than naive P1. redPct (= (rmseNaive−rmseGeo)/rmseNaive)
from −1.8% to **−82.2%**, mean **−10.2%**, NEVER positive (geo beats naive: 0/100; geo worse
by >2%: 98/100). Analytic seabed already hinted at this (TIMELOG/055); real data confirmed it hard and
everywhere.

**Important:** "geomorph" here = ONLY CT surface smoothing. Geomorph operators (banks/channels/thalwegs
that ADD detail back) are NOT wired into `geomorphDepthAt`. So what is measured is "smoothing alone vs
naive" — and smoothing expectedly erases high-frequency detail that P1 takes from dense contours/soundings.

## FOUND CAUSE (2026-06-22): tension — main culprit

Experiment (disable `tensionGradients` in `buildAnisoField`, measure redPct on real tiles):
| tile | tension ON | tension OFF |
|---|---|---|
| 1 | −59.1% | **+8.9%** |
| 2 | −4.8% | **+5.0%** |
| 3 | −3.0% | **+4.7%** |
| 4 | −2.0% | **+2.2%** |
| 5 | −5.7% | **+1.8%** |

On ALL 5 tiles: with tension geo is WORSE than naive; without tension geo BEATS naive. The anti-ringing
gradient suppression (055) stifles fidelity so badly that CT loses to naive. This is the mechanism of 063.

**BUT this is a FORK (ringing ↔ fidelity), not a blind fix:** tension was added against VISUAL ringing of CT (055,
gates). Remove tension → fidelity grows but ringing returns. Overshoot with OFF did not increase in the test
(0, within range), but visual ringing is not caught by metrics — author's eye at the 055/ringing gate is needed.
**Recommendation:** make tension configurable (on/off/strength in AnisoParams) and choose at gate — fidelity
mode (OFF) for headline number, smoothed (ON) for appearance; or soften tension (fewer iterations/gentler).
Do not break silently — author decides by picture.

## Fork (why SPIKE, not fix)

This is the fidelity ↔ smoothness conflict stated in the project (055 §9.9). Options are NOT obvious; author choice required:
1. **CT not for RMSE, but for APPEARANCE.** Smoothness is a separate goal (visual realism of geomorphology); headline
   number computed on a DIFFERENT surface (naive P1 + geomorph operators), not pure CT. Then redPct is
   not relevant here, and headline metric to reconsider (033/038).
2. **CT with data-tension** (fidelity-preserving smoothing): pull CT toward nodes, penalise deviation from P1
   where there is no geomorphological reason. Tension already exists (055) — but it is against ringing, not for fidelity.
3. **Geomorph operators first**: CT may start winning ONLY together with banks/channels
   that add detail back. Then the full geomorph should be measured, not bare CT.
4. **Abandon CT in RMSE path**: naive P1 is the accuracy foundation, CT is cosmetic for render only.

## What to do in spike (investigation, not implementation)

- Break redPct down by TILE REGIONS (where exactly does CT lose: on slopes? near contours? on flat?).
- Run naive+banks (when region-lift exists) vs naive — separately from CT smoothing.
- Read about fidelity-preserving C1 from contours (Hutchinson ANUDEM preserves accuracy; compare philosophy).
- Record conclusion in DECISIONS: what CT is for (appearance vs number) and which surface is the headline.

## Do NOT

Do not "tweak" CT to make redPct positive without understanding — that is exactly the blind-fix prohibition.
First decomposition, then author decides the role of CT.

## VISUAL CONFIRMATION + lead on culprit (2026-06-23, author saw in /view)

Author opened `/view` and was shocked: **geomorph surface is VISUALLY more wrinkled than naive** — not fit
to look at. This is the same 063, but now it's not just RMSE — smoothing LOOKS worse than flat P1.

**Objectively (analytic seabed, display-mesh refine=4):**
- naive: mean dihedral between facets = **0.006°** (flat faces, smooth visually);
- geomorph **MlsC0** = **1.135°**, **TangentBlend** = 0.991°, **CloughTocher** = 1.273°.
- grid-Laplacian (300×300): naive 0.034 / MlsC0 0.055 / TangentBlend 0.068 / CT 0.084.

**Lead (probable root):** product builds geomorph with default method **`SurfaceMethod::MlsC0`**
(`AnisoParams::method`, [aniso_estimator.h](src/interpolate/aniso_estimator.h)), and its own comment —
"C0 (**wrinkles by slope**)". So the product `buildStage4Mesh` (→ `/view`, headline) uses a
KNOWINGLY wrinkled method; the entire "smoothing saga" (CT/TangentBlend, TIMELOG 2026-06-21) never
reached the production default.

**IMPORTANT metrics trap:** both dihedral and Laplacian penalise ANY curvature → flat P1 always "wins",
and smooth C1 curvature (CT) looks "worse". They DO NOT distinguish smooth curvature from wrinkle-breaks.
So the method must be chosen by EYE at the gate (/view, naive↔method), not by these numbers. A metric that
catches OSCILLATION / sign-changing curvature (wrinkles) is needed, not curvature amplitude.

**Diagnostic layers author requested (add to /view, help find the wrinkle source):**
- geomorph TIN WITHOUT shading (wireframe of display mesh) — see where the breaks are;
- SEPARATE layer of INSERTED geomorph points (Steiner/refine), shown additionally to surface;
- draw soundings as SMALL circles, not huge squares (PointsMaterial → round sprite, smaller).

## Data

Report: `data/audit_report.txt` (gitignored). Harness: `tools/audit_grid.cpp`, `tools/audit_run.sh`.
Tiles: `data/real_tiles/` (EMODnet WCS, public; `tools/fetch_tiles.py`).
Method comparison (today): `tools/` scratch hillshade probe for 4 surfaces (dev-aid, not in repo).

## Check sounding / triage 2026-07-06 (#117 session; rule: task-needs-check-sounding)

VERDICT: SUBSTANTIALLY ANSWERED by #117 — candidate to close after author reads it. Mechanisms
measured: (1) kernel bandwidth ≈ feature width on sparse charts (flank smearing; 0.35x flips
channel flanks −9%→49.5% closure, real-chart CV US5CA13M −15.25%→+4.45% n=608); (2) k-ring clamp
forbids reaching truth between sparse isobaths (37% of channel nodes structurally unreachable);
(3) case-1/case-2 regime mixing (flats belong to the thalweg stage); (4) wall z-double resolved
but amplitude-degenerate (0.62 m of a 5 m fault). Residue if any → 092/091/115, each with its own check sounding.
CHECK SOUNDING for the residue: upscale_lab --spots / --tune / --real (all built in #117).

## SUBSUMED — verdict delivered by the estimator thread (2026-07-18, /status-review)

The SPIKE question — "is the geomorph/CT surface SYSTEMATICALLY worse than naive P1 on the headline
RMSE?" — was answered, not by fixing blindly but by remeasuring the question:
- `#125` (per-cell worst-vs-naive): the whole-field mean *is* worse, but at the per-region WORST node
  geo(mls) beats naive **23/25** — the mean was the wrong question (naive is unbeatable on easy terrain).
- `#131` (scoreboard): per-category fidelity + smoothness; ct-gate ceiling −1.25%.
- `#123`/`#127`: geo/hss regress on the slope stratum where naive is near-exact; case1 is a conservative
  composite that never loses to naive by construction; no transferable between-contour shape exists.

Verdict: the headline was reformulated (BRIEF §7 / STATUS) rather than the surface "fixed". 063 is closed
by that reformulation; live follow-ups are the insertion thread (136/138/139).
