# 159 — Integrate and Test Geomorphological Chart-Reading Principles in `tension_surface`

- Stage: 4 (interpolation & surface reconstruction)
- Module: INTERPOLATE / GEOMORPH / VALIDATE
- Complexity: medium–large (phased, one principle per measurable ablation + visual gate)
- Depends on: `#158` (`backlog/new/158_tension_surface_reach_study.md`), `docs/GEOMORPH_PRINCIPLES.md`
- Blocks: promoting `tension_surface` to default Stage-4 surface

---

## Goal

Turn the registry in `docs/GEOMORPH_PRINCIPLES.md` (`P1`–`P12`) into **verified, leak-free, individually-ablated surface behavior** inside `src/interpolate/tension_surface.{h,cpp}` (and its unit/cross-band tests), so synthetic isobaths follow real hydrographic geomorphology rather than isotropic PDE artifacts.

Every phase must:
1. Keep all invariants intact (`originals == 0` deviation, `bracket_viol == 0`, `danglingInteriorEnds == 0`, `isobathOnLand == 0`, deterministic).
2. Pass the **2-axis cross-band corpus** (`GR4APP12`, `GR3CFQQK`, `US3EC08M`, `AU439145`, `JP34NC8G` + Band-5 `SOUNDG` over-depth guard) with zero regression on Band-5 `p95_over`.
3. Update `docs/GEOMORPH_PRINCIPLES.md` with exact before/after numbers, code links, and verdict (`PROMOTED` / `OPT-IN` / `REJECTED`).
4. Include visual verification (perpendicular vertical profiles via `tools/section_profile --compare-holdout` + plan-view zoom crops in `gates/`).

---

## Phased Scope (One Principle / Group at a Time)

### Phase 1 — Promote Proven Normal & Shelf-Profile Trio (`P1` + `P2` + `P3`) + Adaptive `P10`
- **P1 (`fcNormalWeight` + `navierContours`)** — Fritsch & Carlson (1980) monotone harmonic-mean normal slopes on non-wall contours (already prototyped in `#158`).
- **P2 (`depthPower`) + P10 (adaptive per-strip `depthPower`)** — replace global fixed `p = 1.5` (Dean 1991) with a **leak-free per-strip / per-chart estimator** calibrated strictly from visible interior `SOUNDG`s and adjacent strip widths ($p \in [1.0, 1.7]$), so concave shelves (`GR3CFQQK`, `GR4APP12`, `JP34NC8G`, `AU439145`) keep their −10..−35% gains while flat/wide shelves (`US3EC08M`) stay near $p \approx 1.0$ without over-pulling.
- **P3 (`planCurvGain`)** — headland-erosion vs. bay-deposition signed plan-curvature modulation (`cg ≈ -0.5` on open coasts), verified in combination with `P1 + P2/P10`.

### Phase 2 — Sounding Overshoot Guard (`P11`)
- Extend the Fritsch–Carlson monotone slope bound to **isolated interior `SOUNDG` vertices** (or cap local curvature at `SOUNDG`) so steep neighboring strips cannot launch biharmonic overshoot past a sounding (directly targets the +15 m shallow overshoot past the 54 m sounding on `GR3CFQQK rc=10` seen in `#158` vertical profiles).
- Verify on `GR3CFQQK rc=10` vertical profile + full 5-chart probe & Band-5 guard.

### Phase 3 — Clean-Room Contour-Strike Anisotropy (`P8`)
- Implement `l1`/`l2`-derived (100% leak-free, zero target peeking) anisotropic cotangent weights (Merwade et al. 2006) inside `tension_surface` behind a flag: stronger conductance along visible contour/channel strike, weaker across slope.
- Ablate on the 5-chart probe + Q1 bay/channel far reaches (`GR4APP12 rc=53`, `GR3CFQQK rc=22`) + Band-5 guard.

### Phase 4 — Wire Standalone Geomorphology Primitives (`P5` + `P6` + `P7`)
- Connect existing `src/geomorph/` recognizers into `tension_surface` normal/height guidance (behind opt-in flags first):
  - **P5 (banks/shoals):** radial crest normal guidance around shallow `bank_pit` / shoal soundings (`shoal-bias`, Wood 1996, IHO S-4).
  - **P6 + P7 (channels/thalwegs & Rule of V's):** typed contour-skeleton axes (`src/geomorph/skeleton.h`, `src/geomorph/corridor.h`, Thibault & Gold 2000, Dakowicz & Gold 2002/2003) guiding normals into bays/canyons and along fairway axes instead of bridging across mouths.

### Phase 5 — Harbour Berth & River-Meander Verification Suite (`P4` + `P9`)
- **P4 (`WALL` / `DRGARE` berths):** add real-harbour cross-band & synthetic fixture tests verifying deep water approaches right up to quay walls with zero slope leakage across walls.
- **P9 (river bends — `cut bank` vs. `point bar`):** test fluvial bend asymmetry separately from open-coast `P3` wave refraction (opposite curvature sign!), and define an explicit geometric detector distinguishing river/channel corridors from open rocky coasts before enabling `P9`.

---

## Non-Negotiable Rules

1. **Clean-room only:** cite a public source in `GLOSSARY.md` / `DECISIONS.md` / `docs/GEOMORPH_PRINCIPLES.md` for every non-trivial operator.
2. **TIN only, exact integer predicates, originals exact:** no rasterization, no moving chart vertices.
3. **One ablation per principle:** never bundle untested principles together; keep a clear kill-criterion if a principle hurts the 2-axis corpus or Band-5 guard.
4. **Keep `docs/GEOMORPH_PRINCIPLES.md` authoritative:** update status, code links, and measured numbers after every phase.

---

## Definition of Done

- [ ] Phase 1 (`P1 + P2/P10 + P3`) implemented, ablated on 5 ENC charts + 5 Band-5 cross-band pairs, and promoted to candidate defaults if corpus-positive and Band-5 clean.
- [ ] Phase 2 (`P11` sounding overshoot guard) implemented and verified on vertical profiles + corpus.
- [ ] Phase 3 (`P8` leak-free `l1`/`l2` anisotropy) tested and given a clear `PROMOTED` / `REJECTED` verdict.
- [ ] Phase 4 (`P5`, `P6`, `P7`) integration tested on bay, channel, and shoal reaches with before/after zoom crops in `gates/`.
- [ ] Phase 5 (`P4`, `P9`) dedicated berth & river-bend test cases added.
- [ ] `docs/GEOMORPH_PRINCIPLES.md` updated with final status and exact numbers for all 12 principles.
- [ ] Unit tests added for every promoted principle; `ctest` 100% green, `clang-format-18`, `cppcheck`, `lizard` clean.
