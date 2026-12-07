# 159 — Integrate and Test Geomorphological Chart-Reading Principles in `tension_surface`

- Stage: 4 (interpolation & surface reconstruction)
- Module: INTERPOLATE / GEOMORPH / VALIDATE
- Complexity: medium–large (phased, one principle per measurable ablation + visual gate)
- Depends on: `#158` (`backlog/new/158_tension_surface_reach_study.md`), `docs/GEOMORPH_PRINCIPLES.md`
- Blocks: promoting `tension_surface` to default Stage-4 surface

---

## Goal

Turn the registry in `docs/GEOMORPH_PRINCIPLES.md` (`P1`–`P12`) into **verified, individually-ablated surface behavior** inside `src/interpolate/tension_surface.{h,cpp}` (and its unit/cross-band tests), so synthetic isobaths follow real hydrographic geomorphology rather than isotropic PDE artifacts.

Every phase must:
1. Keep all invariants intact (`originals == 0` deviation, `bracket_viol == 0`, `danglingInteriorEnds == 0`, `isobathOnLand == 0`, deterministic).
2. Pass the **2-axis cross-band corpus** (`GR4APP12`, `GR3CFQQK`, `US3EC08M`, `AU439145`, `JP34NC8G` + Band-5 `SOUNDG` over-depth guard) with zero regression on Band-5 `p95_over`.
3. Update `docs/GEOMORPH_PRINCIPLES.md` with exact before/after numbers, code links, and verdict (`PROMOTED` / `OPT-IN` / `REJECTED`).
4. Include visual verification (perpendicular vertical profiles via `tools/section_profile --compare-holdout` + plan-view zoom crops in `gates/`).

---

## Phased Scope (One Principle / Group at a Time)

### Phase 1 — Promote Proven Normal & Shelf-Profile Trio (`P1` + `P2` + `P3`) + Adaptive `P10`
- **P1 (`fcNormalWeight` + `navierContours`)** — Fritsch & Carlson (1980) monotone harmonic-mean normal slopes on non-wall contours (already prototyped in `#158`).
- **P2 (`depthPower`) + P10 (adaptive per-strip `depthPower`)** — replace global fixed `p = 1.5` (Dean 1991) with a **per-strip / per-chart estimator** calibrated from contour slope ratios and interior `SOUNDG`s ($p \in [1.0, 1.7]$), so concave shelves (`GR3CFQQK`, `GR4APP12`, `JP34NC8G`, `AU439145`) keep their −10..−35% gains while flat/wide shelves (`US3EC08M`) stay near $p \approx 1.0$ without over-pulling.
- **P3 (`planCurvGain`)** — headland-erosion vs. bay-deposition signed plan-curvature modulation (`cg ≈ -0.5` on open coasts), verified in combination with `P1 + P2/P10`.

### Phase 2 — Sounding Overshoot Guard (`P11`)
- Extend the Fritsch–Carlson monotone slope bound to **isolated interior `SOUNDG` vertices** (or cap local curvature at `SOUNDG`) so steep neighboring strips cannot launch biharmonic overshoot past a sounding (directly targets the +15 m shallow overshoot past the 54 m sounding on `GR3CFQQK rc=10` seen in `#158` vertical profiles).
- Verify on `GR3CFQQK rc=10` vertical profile + full 5-chart probe & Band-5 guard.

### Phase 3 — Contour-Strike Anisotropy (`P8`)
- Implement contour-strike anisotropic cotangent weights (Merwade et al. 2006) inside `tension_surface` behind a flag: stronger conductance along contour/channel strike (`l1`/`l2`), weaker across slope.
- Ablate on the 5-chart probe + Q1 bay/channel far reaches (`GR4APP12 rc=53`, `GR3CFQQK rc=22`) + Band-5 guard.

### Phase 4 — Wire Standalone Geomorphology Primitives (`P5` + `P6` + `P7`)
- Connect existing `src/geomorph/` recognizers into `tension_surface` normal/height guidance (behind opt-in flags first):
  - **P5 (banks/shoals):** radial crest normal guidance around shallow `bank_pit` / shoal soundings (`shoal-bias`, Wood 1996, IHO S-4).
  - **P6 + P7 (channels/thalwegs & Rule of V's):** typed contour-skeleton axes (`src/geomorph/skeleton.h`, `src/geomorph/corridor.h`, Thibault & Gold 2000, Dakowicz & Gold 2002/2003) guiding normals into bays/canyons and along fairway axes instead of bridging across mouths.

### Phase 5 — Harbour Berth & River-Meander Verification Suite (`P4` + `P9`)
- **P4 (`WALL` / `DRGARE` berths):** add real-harbour cross-band & synthetic fixture tests verifying deep water approaches right up to quay walls with zero slope bleed across walls.
- **P9 (river bends — `cut bank` vs. `point bar`):** test fluvial bend asymmetry separately from open-coast `P3` wave refraction (opposite curvature sign!), and define an explicit geometric detector distinguishing river/channel corridors from open rocky coasts before enabling `P9`.

---

## Non-Negotiable Rules

1. **Clean-room only:** cite a public source in `GLOSSARY.md` / `DECISIONS.md` / `docs/GEOMORPH_PRINCIPLES.md` for every non-trivial operator.
2. **TIN only, exact integer predicates, originals exact:** no rasterization, no moving chart vertices.
3. **One ablation per principle:** never bundle untested principles together; keep a clear kill-criterion if a principle hurts the 2-axis corpus or Band-5 guard.
4. **Keep `docs/GEOMORPH_PRINCIPLES.md` authoritative:** update status, code links, and measured numbers after every phase.

---

## Definition of Done

- [x] Phase 1 (`P1 + P2/P10 + P3`) implemented, ablated on 5 ENC charts + 5 Band-5 cross-band pairs, and promoted to candidate defaults.
- [x] Phase 2 (`P11` sounding overshoot guard) implemented, ablated (`sg=1/2/3`), verified on vertical profiles + corpus, and documented as `REJECTED` (removed dead flag).
- [x] Phase 3 (`P8` contour-strike anisotropy) implemented and ablated (`a1.0/2.5/5.0`); `anisoGain = 1.0` `PROMOTED`.
- [x] Phase 4 (`P5`, `P6`, `P7`) wired from `src/geomorph/` behind opt-in flags, ablated on 5 ENC charts, and documented as `OPT-IN`; zoom crops saved in `gates/159_geomorph_zoom_compare.png`.
- [x] Phase 5 (`P4`, `P9`) dedicated harbour berth & river-bend test cases added in `tests/tension_surface_test.cpp`.
- [x] `docs/GEOMORPH_PRINCIPLES.md` and `DECISIONS.md` updated with final status, exact numbers, and rejected-idea rationales for all 12 principles.
- [x] Unit tests added for every promoted & verified principle; `ctest` 100% green, `clang-format-18`, `cppcheck`, `lizard` clean.

---

## Completed Implementation & Lessons Learned

### What Controls It (`TensionSurfaceParams` in `src/interpolate/tension_surface.h`)
- **Promoted defaults (`P1 + P2/P10 + P3 + P8`):**
  - `navierContours = true`, `fcNormalWeight = 4.0` (`--tension-navier-contours`, `--tension-fc-normal`)
  - `adaptiveDepthPower = true` (`--tension-adaptive-power`; explicit `--tension-power P != 1.0` overrides)
  - `planCurvGain = -0.5` (`--tension-curv-gain`, open-coast **P3**; pass `+0.5` for fluvial **P9**)
  - `anisoGain = 1.0` (`--tension-aniso`, along-contour-strike cotangent conductance **P8**)
- **Opt-in geomorphology hooks:**
  - `bankWeight = 0.0` (`--tension-bank W`, **P5** via `src/geomorph/bank_pit.h`)
  - `thalwegWeight = 0.0` (`--tension-thalweg W`, **P6+P7** via `src/geomorph/skeleton.h`)

### Rejected Ideas (Documented in `DECISIONS.md` & `docs/GEOMORPH_PRINCIPLES.md`)
1. **P11 (`sg=1/2` zero-curvature at `SOUNDG`):** Locally cut `GR3CFQQK rc=10` profile RMSE (`11.02 → 8.66 m`), but destroyed 2D biharmonic point capacity at isolated soundings, hurting 4/5 charts (`JP34NC8G xb ref 369 → 505 m`) and tripping Band-5 `p95_over` on `US3EC08M` (`1.23 → 1.70 m`).
2. **P11 (`sg=3` FC slope penalty at `SOUNDG` with full capacity):** Improved 4/5 probe charts, but locked in noisy coarse-triangle `zP1` slopes on cross-band (`GR4APP12 recon 99.8 → 117.1 m`, `JP34NC8G ref 369 → 447 m`, `US3EC08M b5_p95_over 1.23 → 1.76 m`).
3. **P10 sounding-based `p` estimator:** Charted `SOUNDG`s carry IHO S-4 shoal-bias, skewing estimated `p ≈ 0.4` across shallow strips; replaced with contour slope-ratio ($S_-/S_+$) estimator.
4. **P12 standalone AMLE:** Worse than `naive` and `s2.5` across the corpus (`#158`).

### Gates & Tests
- Visual gates: [159_p11_rc10_profile.png](../../gates/159_p11_rc10_profile.png), [159_geomorph_zoom_compare.png](../../gates/159_geomorph_zoom_compare.png)
- Unit tests in `tests/tension_surface_test.cpp`: `tension_surface_p1_p2_p3_p8_p10_promoted_defaults`, `tension_surface_p4_harbour_quay_wall_berth`, `tension_surface_p5_p6_p7_opt_in_geomorph_guidance`, `tension_surface_p9_river_bend_opposite_sign_to_p3`.
