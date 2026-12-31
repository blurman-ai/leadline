# Geomorphological Chart-Reading Principles — Status, Code Map & Measured Evidence

A living registry of the marine & fluvial geomorphological principles hydrographers use to read depth contours, soundings, coastlines, and structures on nautical charts — mapped to how each principle controls **surface normals / curvature / isobath position**, whether it is **implemented in `src/`**, where its **docs & public sources** live, and **how well it actually works** in real-ENC benchmarks.

> **Clean-room & advisory notice:** Every principle below is grounded in publicly published hydrographic standards and geomorphology literature. Synthetic outputs remain advisory only (`BRIEF.md §0.5`).

---

## Master Status Table (Task `#159` Final Verdicts)

| ID | Principle | Normal / Curvature Effect | Verdict / Status | Where in `src/` | Docs & Literature | Measured Effectiveness (`#158` + `#159` 5-Chart Probe & 5-Pair Cross-Band) |
|---|---|---|---|---|---|---|
| **P1** | **Monotone cross-contour normal slopes** (shelf-break / slope-change guard) | Bounds contour normal to harmonic mean $S_{\text{FC}} = \frac{2 S_- S_+}{S_- + S_+}$ with Navier $\Delta z = 0$ on contour vertices; prevents Gibbs overshoot across shelf breaks | **PROMOTED** (`navierContours = true`, `fcNormalWeight = 4.0`) | `src/interpolate/tension_surface.cpp` (`buildFcPenalty`, `constrainedVertexMask`), `src/interpolate/hormann_profile.cpp` | [HORMANN_2003_PROFILE_DIGEST.md](refs/HORMANN_2003_PROFILE_DIGEST.md); Fritsch & Carlson 1980 (*SIAM JNA* 17(2)); Hormann et al. 2003 | **Strong win:** `GR3CFQQK` `ref 98.7 → 87.1 m` (−11.8%), `p95 306.4 → 252.7 m` (−17.5%); `AU439145` `recon 79.0 → 65.1 m` (−17.6%); `JP34NC8G` `ref 102.1 → 98.7 m`; removes 140 m fake trough on `GR4APP12 rc=22` |
| **P2** | **Concave-down equilibrium coastal shelf profile** ($z \propto x^{2/3}$) | Steeper normal near shallow contour $l_1$, gentler toward deep $l_2$ (solves PDE in $w = z^p$) | **PROMOTED** (via **P10** adaptive `depthPower`, or explicit `depthPower != 1.0`) | `src/interpolate/tension_surface.cpp` (`transformPowerSpace`, `estimateAdaptiveDepthPower`) | [REPORT.md](../backlog/glm/tension_study/REPORT.md); Dean 1991 (*J. Coastal Res.* 7(1):53–84) | **Strong win:** cuts `GR3CFQQK` `ref 87.1 → 83.9 m` (`p=1.5`) / `85.8 m` (`padapt`), `AU439145` `ref 96.2 → 94.7 m`, `GR4APP12` `ref 48.8 → 46.9 m`; Band-5 `p95_over` improved across 4/5 pairs |
| **P3** | **Headland erosion vs. bay deposition** (signed contour plan curvature $\kappa_{\text{2D}}$) | Steeper normal off convex headlands/shoals ($c < 0$, wave-energy focus); gentler in concave bays ($c > 0$, sediment deposition) | **PROMOTED** (`planCurvGain = -0.5`) | `src/interpolate/tension_surface.cpp` (`planCurvGain`, `bendToDeep`), `src/interpolate/line_bend.cpp` | [REPORT.md](../backlog/glm/tension_study/REPORT.md); wave-refraction coastal geomorphology | **Consistent win (4/5 charts):** `GR4APP12 46.9 → 46.2 m`, `GR3CFQQK 83.9 → 83.0 m`, `AU439145 94.8 → 94.6 m`, `JP34NC8G 99.4 → 98.3 m`, neutral on `US3EC08M` (+0.1 m). Since #316 the bend is read over the width of the strip: hold-out shape 0.9976 of the reading at one vertex, 0.9964 of no rule |
| **P4** | **Quay walls, berths & dredged discontinuities** (`WALL` / `DRGARE`) | Hard $C^0$ break-edge; deep water approaches directly to the wall even with sparse soundings; zero slope bleed across wall | **PROMOTED** (CDT + `tension_surface` `!seg.wall` + `DRGARE` clamp) | `src/cdt.h`, `src/geomorph/wall_zdouble.h`, `src/contour_tin.h`, `src/interpolate/tension_surface.cpp` | [BRIEF.md](../BRIEF.md) (§6 Stage 2–3), [GLOSSARY.md](../GLOSSARY.md); IHO S-4 / S-57 | **Verified (`#159` Phase 5):** unit test `tension_surface_p4_harbour_quay_wall_berth` confirms berth keeps `z ≥ 10 m` right to quay wall (`DRGARE 12 m`) with zero slope bleed across `0 m` back and legal CDT |
| **P5** | **Banks, shoals & radial domes** (`shoal-bias`) | Closed / deep-bulging isobath wraps around shallowest sounding; normals radiate outward from crest; safe-side shallow bias | **OPT-IN** (`bankWeight = 0.0` default; `--tension-bank W`) | `src/geomorph/bank_pit.h`, `src/interpolate/tension_surface.cpp` (`addBankPitGuidance`) | [GLOSSARY.md](../GLOSSARY.md), [ALGO_WIKI.md](ALGO_WIKI.md); Wood 1996; IHO S-4 | **Mixed (`#159` Phase 4):** `bankWeight = 1.0` helps `JP34NC8G` (`recon 589.1 → 586.8 m`, `ref 98.2 → 97.9 m`) & `AU439145` (`94.2 → 94.1 m`), but slightly hurts `GR3CFQQK` (`84.7 → 85.9 m`) & `US3EC08M` (`255.3 → 256.4 m`) because biharmonic `SOUNDG` pinning already models domes |
| **P6** | **Channels, thalwegs & fairways** (`deep-bias`, medial axis) | Parallel deep isobaths or shallow-pointing V-bends; normals converge toward channel axis; axis pulled toward deepest sounding | **OPT-IN** (`thalwegWeight = 0.0` default; `--tension-thalweg W`) | `src/geomorph/skeleton.h`, `src/geomorph/thalweg.h`, `src/interpolate/tension_surface.cpp` (`applySkeletonAxisBoost`, `addBankPitGuidance`) | [ALGO_WIKI.md](ALGO_WIKI.md), [CONTOUR_SKELETON_MEDIAL_AXIS_DIGEST.md](refs/CONTOUR_SKELETON_MEDIAL_AXIS_DIGEST.md); Thibault & Gold 2000; Prasad 1997 | **Mixed (`#159` Phase 4):** `thalwegWeight = 1.0` helps `JP34NC8G` (`ref 98.2 → 97.6 m`) & `GR3CFQQK recon` (`99.0 → 98.7 m`), but over-deepens flat bays on `US3EC08M` (`recon 170.8 → 177.3 m`, `ref 255.3 → 259.2 m`); `P8` already handles open-coast strike smoothly |
| **P7** | **Rule of V's** (submarine valleys/canyons vs. ridges/spits) | V pointing shallow = valley/canyon (normals converge); V pointing deep = ridge/spit (normals diverge) | **OPT-IN** (coupled with `thalwegWeight` typed `floodFlatClass` skeleton) | `src/geomorph/skeleton.h` (`contourSkeleton`, `floodFlatClass`), `src/interpolate/tension_surface.cpp` (`applySkeletonAxisBoost`) | [CONTOUR_SKELETON_MEDIAL_AXIS_DIGEST.md](refs/CONTOUR_SKELETON_MEDIAL_AXIS_DIGEST.md); Dakowicz & Gold 2002/2003 | **Coupled with P6 (`#159` Phase 4):** kept opt-in behind `--tension-thalweg W` |
| **P8** | **Feature-aligned / anisotropic smoothness** (along-strike vs. cross-strike) | Stronger smoothing along contour/channel strike (`l1`/`l2` diffused double-angle tangent) than across slope; prevents cross-channel bleeding | **PROMOTED** (`anisoGain = 1.0`) | `src/interpolate/tension_surface.cpp` (`applyStrikeAnisotropy`, `diffuseOrientation`, `scaleGraphByOrientation`) | [GLOSSARY.md](../GLOSSARY.md), [GEOMORPHOLOGY_METHODS.md](GEOMORPHOLOGY_METHODS.md) (§7); Merwade et al. 2006 | **Unanimous win (`#159` Phase 3):** improves 4/5 probe charts (`US3EC08M 174.0 → 171.3 / 258.0 → 255.3 m`, `JP34NC8G p95 231.8 → 228.9 m`, `GR4APP12`, `AU439145`) AND 4/5 cross-band pairs (`GR3CFQQK recon 291.3 → 279.4 m`, `JP34NC8G ref 369.0 → 359.8 m`, `US3EC08M b5_p95_over 1.234 → 1.173 m`) |
| **P9** | **River-bend asymmetry** (`cut bank` vs. `point bar`) | Outer (concave) river bank = erosional steep drop-off right at bank; inner (convex) bank = depositional gentle point-bar shoal (opposite sign to open-coast **P3**!) | **OPT-IN** (`planCurvGain = +0.5` for fluvial/river mode) | `src/interpolate/tension_surface.cpp` (`planCurvGain`), `src/geomorph/corridor.h` (`Corridor::Channel`) | IHO C-13 (*Manual on Hydrography*); fluvial meander geomorphology | **Verified (`#159` Phase 5):** unit test `tension_surface_p9_river_bend_opposite_sign_to_p3` confirms `planCurvGain = +0.5` produces steeper/deeper outer cut-bank vs. open-coast `P3` (`-0.5`). Kept opt-in until an explicit river-corridor detector distinguishes narrow fluvial bends from open wave coasts |
| **P10** | **Adaptive shelf-profile exponent** (concave nearshore vs. flat shelf) | Estimates $p \in [1.0, 1.7]$ per chart from contour slope ratios $S_-/S_+$ across depth levels (immune to cartographic `SOUNDG` shoal-bias) | **PROMOTED** (`adaptiveDepthPower = true`) | `src/interpolate/tension_surface.cpp` (`estimateAdaptiveDepthPower`) | Dean 1991; marine shelf-break morphology | **Strong win (`#159` Phase 1):** automatically identifies shelf concavity (`GR4APP12 p=1.475`, `AU439145 p=1.569`, `GR3CFQQK p=1.251`, flat `US3EC08M p=1.032`, `JP34NC8G p=1.000`); improves `US3EC08M`, `AU439145`, `JP34NC8G` over fixed `p=1.5` and matches `naive` Band-5 `p95_over = 7.700` on `GR3CFQQK` |
| **P11** | **Sounding-anchored zero-curvature / FC slope cap at `SOUNDG`** | Attempting to cap curvature ($\Delta z = 0$) or FC slope at isolated `SOUNDG` vertices | **REJECTED** (removed from `tension_surface`; keep full biharmonic point capacity at `SOUNDG`) | — (ablated in `#159` Phase 2; profile gate `gates/159_p11_rc10_profile.png`) | [REPORT.md](../backlog/glm/tension_study/REPORT.md) | **Rejected (`#159` Phase 2):** hinged-pin ($\Delta z = 0$ at `SOUNDG`) cut `GR3CFQQK rc=10` profile RMSE (`11.02 → 8.66 m`) but destroyed 2D biharmonic point capacity, hurting 4/5 charts (`JP34NC8G xb ref 369 → 505 m`, `US3EC08M b5_p95_over 1.23 → 1.70 m`). FC-only at `SOUNDG` also tripped Band-5 guard (`US3EC08M p95_over → 1.76 m`, `GR4APP12 xb recon 99.8 → 117.1 m`) |
| **P12** | **Non-linear / maximum-principle PDE** (AMLE / $\infty$-Laplacian) | Eliminates overshoot strictly while preserving point capacity ($p > 2$) | **REJECTED** (kept opt-in `amleIters = 0`) | `src/interpolate/tension_surface.cpp` (`solveAmle`) | Almansa et al. 2002 (*IEEE TGRS* 40(2)); Oberman 2005 (*SIAM JNA* 42(5)) | **Negative standalone (`#158`):** pure AMLE (`amle400`) is worse than `naive` and `s2.5` (`GR4 50.0 m`, `GR3 103.4 m`, rougher `turn° 19.4–22.1°`) |
| **P13** | **Fed-strip corridor**: a normal is bounded by the strip it acts in (#227) | Slope toward a neighbour ≤ 3 × secant of that strip (rung gap ÷ local strip width); one-sided at a ladder end | **OPT-IN** (`--tension-corridor-cap`, `--sched-slope-corridor-cap`); lab-confirmed; tension path near-neutral; QP one smoke run only → #235 | `src/interpolate/tension_surface.cpp` (`contourCorridorCaps`, `addFcEdgePenalty`), `src/interpolate/local_relax_qp.cpp` (`buildSlopeCorridorCaps`, `cappedProjection`), `rungDistanceM` in `hormann_profile.cpp` | Fritsch & Carlson 1980, SIAM J. Numer. Anal. 17(2):238–246 | Lab (cross-strip Hermite, TIN-proxy evidence, GR4APP12 + JP34NC8G): 6.5–7.0 % (harmonic of max edges) and 29–52 % (steeper side) of vertex-strips leave the strip → 0 %. With answer: GR4APP12 hidden 100 m +1.7 %, JP44MONC hidden 10 m −1.9 % (tension); QP GR4APP12 clamp events −26 %, mean +0.9 % (one run). [REPORT](../backlog/glm/227/REPORT.md) |
| **P14** | **An empty closed ring is a plateau** (#227) | Inward normal 0 where no sounding and no contour lie inside; interior at the ring level instead of a continued derivative (reverses project:191 on the pit side) | **OPT-IN** (`--tension-empty-pocket-flat`) | `src/interpolate/closed_contour_guide.cpp` (`applyFlatRingTargets`, `ringAccepted`), `applyClosedContourTargets` in `tension_surface.cpp` | IHO S-4 (shoal bias does not license an uncharted floor); chart reading | Fixture: invented 1.31 m pit floor removed. Product: engaged on 1–8 pockets per chart, hidden-isobath numbers and x-ray headline unmoved — measured on the final rule for the JP44MONC bench and the AU439145 x-ray; the GR4APP12 x-ray row predates dropping the slope-vote gate (0 pockets there). [REPORT](../backlog/glm/227/REPORT.md) |
| **P15** | **One normal per side at a strip break** (#227) | Each side keeps its own strip's secant (crease across the source isobath) | **LAB ONLY** → #229 | — | DECISIONS 2026-12-18 (crease); Fritsch & Carlson per strip | Lab: 0 % excursion, slope fully retained (1.00 × secant); not ported |

Note on P3 (#227): its ×2.5 ceiling on the harmonic mean stays inside the strip in the lab but adds 0.5–0.9 m p95 of in-strip relief; it should be bounded by the P13 corridor. Untested at product level.

---

## Promoted `#159` Candidate Default Summary (`P1 + P2/P10 + P3 + P8`)

Default `TensionSurfaceParams` now enables:
- `navierContours = true`, `fcNormalWeight = 4.0` (**P1**)
- `adaptiveDepthPower = true` (**P2 + P10**, explicit `depthPower != 1.0` overrides)
- `planCurvGain = -0.5` (**P3** open-coast default; `+0.5` opt-in for **P9** river bends)
- `anisoGain = 1.0` (**P8** along-contour-strike cotangent conductance)

### Final 5-Chart Probe & 5-Pair Cross-Band Comparison (`naive` → old `s2.5` → `#159` promoted)

| Chart / Pair | `naive` (recon / ref) | Old `s2.5` (recon / ref) | `#159` Promoted (recon / ref) | `p_used` (P10) | Band-5 `b5_rmse` (old → `#159`) | Band-5 `p95_over` (`naive` / old → `#159`) |
|---|---:|---:|---:|---:|---:|---:|
| **GR4APP12** (probe) | 42.6 / 48.3 m | 41.1 / 43.5 m | **40.7 / 46.1 m** | 1.475 | — | — |
| **GR3CFQQK** (probe) | 99.5 / 90.9 m | 111.8 / 98.7 m | **99.0 / 84.7 m** | 1.251 | — | — |
| **US3EC08M** (probe) | 180.6 / 252.5 m | 170.9 / 252.7 m | **170.8 / 255.3 m** | 1.032 | — | — |
| **AU439145** (probe) | 78.3 / 95.7 m | 79.0 / 101.4 m | **64.3 / 94.2 m** | 1.569 | — | — |
| **JP34NC8G** (probe) | 609.2 / 99.8 m | 594.4 / 102.1 m | **589.1 / 98.2 m** | 1.000 | — | — |
| `GR4APP12__GR5V6K02` | 141.4 / 130.4 m | 109.7 / 104.5 m | **98.2 / 109.5 m** | 1.475 | 3.842 → **3.830** | 5.962 / 6.834 → **5.400** |
| `GR3CFQQK__GR5QQK01` | 263.9 / 119.1 m | 283.1 / 124.8 m | **279.4 / 119.6 m** | 1.251 | 5.955 → **5.783** | 7.700 / 8.328 → **7.700** |
| `US3EC08M__US5BALAD` | 199.8 / 265.5 m | 187.6 / 259.6 m | **187.9 / 266.2 m** | 1.032 | 1.136 → 1.208 | 1.500 / 1.337 → **1.173** |
| `AU439145__AU5CPT01` | 150.8 / 78.7 m | 155.4 / 74.0 m | **155.2 / 75.2 m** | 1.569 | 1.063 → 1.081 | 1.185 / 1.300 → 1.391 |
| `JP34NC8G__JP54NC8H` | 358.2 / 374.0 m | 336.7 / 392.0 m | **323.2 / 359.8 m** | 1.000 | 8.477 → **8.416** | 8.600 / 9.100 → **8.800** |

Visual gates:
- Vertical cross-section (Phase 2 / P11 ablation): [159_p11_rc10_profile.png](../gates/159_p11_rc10_profile.png)
- Plan-view zoom crops (before `s2.5` vs. after `#159` promoted): [159_geomorph_zoom_compare.png](../gates/159_geomorph_zoom_compare.png)

---

## Landform Class Definitions for Region Classification

Working definitions for the four chart-region classes (channel, pit, bank, wall) used by the
region-classification probe (2026-12-18, [RESEARCH_LOOP.md](RESEARCH_LOOP.md)). Sources: IHO S-32
Hydrographic Dictionary (5th ed. 1994), IHO/IOC B-6 *Standardization of Undersea Feature Names*
(3rd ed. 2007), SCUFN *Cookbook for Generic Terms of Undersea Feature Names* (v1.2, 2022), IHO
S-57 Object Catalogue / ENC Product Specification (App. B.1 Annex A, ed. 4.4.0) and the NOAA
nautical chart glossary. Full URLs: [LANDFORM_REGION_SEGMENTATION_DIGEST.md](refs/LANDFORM_REGION_SEGMENTATION_DIGEST.md#5-hydrographic-vocabulary-and-class-naming).

**Naming caveat.** "pit" is not an S-32 term; it is the project's name for a closed seabed
depression, closest to S-32 *deep* / B-6 *basin*. "bank" follows S-32 *bank* / B-6 *shoal*.

| Class | Measurable properties | Not a member |
|---|---|---|
| **channel** | P-ch1 elongated corridor, planform L:W > ~3. P-ch2 deepest on its axis relative to BOTH flanks (a one-sided deepening is a slope or break). P-ch3 continuous connected path, not unrelated patches. P-ch4 depth margin meaningful at the chart depth scale, relative to surroundings (not an absolute metre value) | broad deep plateau or shelf break (P-ch2/P-ch1 fail); closed deep hole (P-ch1/P-ch3 fail) |
| **pit** | P-pi1 depression that an isobath goes round at least partly, with a sounding deeper than it inside; a closed isobath is a special case (rule S3 of [SURFACE_RULES.md](SURFACE_RULES.md)). P-pi2 bounded local extent, not the regional slope or channel itself. P-pi3 submerged; depth relative to surroundings, no absolute floor | a hollow whose bottom goes on deeper on the open side (channel head, slope hollow): open question for the author, SURFACE_RULES.md; an elongated trench is still a depression for this vocabulary |
| **bank** | P-ba1 elevation that an isobath goes round at least partly, with a sounding shallower than it inside; a closed isobath is a special case (rule S3 of [SURFACE_RULES.md](SURFACE_RULES.md)). P-ba2 submerged but distinctly shallower than adjacent seabed; "sufficient for navigation" is chart-relative (some water retained, shore threshold = chart vertical resolution/datum, NOT a fraction of median chart depth). P-ba3 bounded, roughly equidimensional to mildly elongate planform (L:W up to ~3:1), may sit inside a channel corridor. P-ba4 local feature, not a slope shoulder or plateau edge | flat shallow plateau inside a shallow DEPARE without a local elevation (P-ba1 fails); drying-line cell |
| **wall** | P-wa1 coincides with a charted break line (`WALL` record; S-57 distinguishes natural `COALNE` coastline from artificial `SLCONS` quay/canal/dock walls; this chart format stores both as typed `WALL` with dry height). P-wa2 borders land: water-side strip of the land/water boundary, a wall with no adjacent land is not a wall. P-wa3 shallow margin at/near the shallowest depths in the vicinity. P-wa4 finite strip with chart-scale width, not an area class | bare `WALL` polyline without land adjacency or shoreline depth; deep water along a wall line |

**Evidence rules.**

- DEPARE is not evidence of a bank: S-57 defines a Depth Area as a water area whose depth is
  within a defined range bounded by isobaths, a charting construct, not a landform. Using DEPARE
  to build a mask and DEPARE-consistency to score it is circular. DEPARE may propose; the TIN
  morphology and sounding direction dispose.
- Wall checks must be failable: a test that requires 50 % of cells within 3 h of `WALL` segments
  cannot fail when the classifier emits a 2.5 h buffer. Test P-wa2/P-wa3 instead.
- Partition: only the physically contradictory pair is resolved, `bank > pit` (`bank &= ~pit`).
  The channel envelope legitimately contains banks and pits (truth masks overlap by design), so
  full precedence `wall > pit > bank > channel` is not applied.
- Independence ledger (what verifies what):

| Class | Built from | Independent check | Circular? |
|---|---|---|---|
| channel | depth anomaly + corridor form + flank contrast on the TIN | sounding depths inside vs ring; flank cross-sections | no (mask is not point-fitted) |
| pit | local depth maximum + closure on the TIN | ring-shallower closure on detrended TIN; soundings | no |
| bank | DEPARE-shallow attribution intersected with morphological shallowness, or plain TIN morphology | sounding direction on the TIN; morphological closure | attribution only (proposes, does not dispose) |
| wall | `WALL`/`COALNE`/`SLCONS` polylines (chart feature = definition) | land adjacency; shallow-toward-shore depth | definitional, not circular |
