# 062 — Multi-scale fuzzy membership for bank/pit (research, later)

- Stage: 4 (geomorphology), refined detector for [042](042_closed_contour_extremum_banks_pits.md)
- Module: GEOMORPH (curvature)
- Complexity: — (research; implementation by results)
- Depends on: 025 (plan-curvature), 042 (clues: flat artifact + visible sounding)
- Blocks: — (improves localization; doesn't block evidence-anchored region-lift)

## Why (read first)

Tested on seafloor (JOURNEY 29): **single-scale plan-curvature does NOT localize bank**—strong kc scattered over channel/meander shoulders, centroid far from bank at all thresholds (kc>1.5 → only 46% points at bank). Exactly what Fisher–Wood–Cheng (2004) solve with MULTI-SCALE: real peak convex over RANGE of scales, noise not. This task—build such detector as REFINEMENT (evidence-anchored path works without it, see 042 C/D).

## What to study/do

- Curvature (plan/profile + min/max) on RANGE of window scales (k-ring 1,2,3,… or smoothing with different σ).
- Per-vertex/per-face fuzzy membership to {peak/pit/pass/ridge/channel/plane} by curvature signs over scales (Wood 1996 quadric; Fisher–Wood–Cheng 2004—aggregate boolean memberships into fuzzy).
- Criterion "bank" = high peak membership, STABLE over scales.
- Check on seafloor: membership centroid should reach (300,660) (test analog `bank_membership_*` where single-scale failed)—this is acceptance.

## Sources

- **Fisher, P.F., Wood, J., Cheng, T. (2004).** "Where is Helvellyn? Fuzziness of multi-scale landscape morphometry", *Trans. Inst. British Geographers* 29(1):106–128. (verified-search)
- **Wood, J. (1996).** PhD thesis, Univ. of Leicester—peak/pit/pass/ridge/channel/planar by quadric.
- Lecours et al. (2016)—multi-scale for marine geomorphometry (042 §sources).

## Links

- 042 C/D (region-lift): here—REFINED detector; localization by clues (flat artifact + visible sounding B4). 061 (dome form)—independent.
- JOURNEY 29 (why single-scale insufficient).

## Plan (2026-06-23, agent 062)
First ASSESS src/geomorph/curvature.{h,cpp} + curvature_test (test exists bank_membership_singlescale_does_not_localize—single-scale doesn't localize bank). OPEN: multiscale fuzzy membership—bank/ridge as fuzzy membership over MULTIPLE curvature scales (aggregate sign/magnitude κ at different smoothing radii) to localize where single-scale blurs. Implement in curvature.{h,cpp} (or nearby), with public source (multiscale curvature / fuzzy landform classification—Wood 1996 / Fisher–Wood–Cheng 2004 fuzzy membership; find and cite). Test: multiscale membership localizes bank better than single-scale (on analytic with bank—peak membership at bank, low outside); determinism. Gate tools/membership_gate.cpp (stub, in CMake): membership field on analytic. Skeptic 2–3 points. Any outcome is result (if not better than single-scale—honestly). ALLOWED: src/geomorph/curvature.{h,cpp}, tests/curvature_test.cpp, tools/membership_gate.cpp, tools/plot_membership.py, gates/. FORBIDDEN: CMake/JOURNEY/DECISIONS/core, commit.


## ✅ Completed (2026-06-23)
bankMembershipAt—multiscale fuzzy (k-ring 1/2/3, Wood 1996/Fisher–Wood–Cheng 2004). Localizes better than single-scale (348 vs 413m), but doesn't isolate (shoulders light up)—refinement to 042. Gate 062_membership_multiscale.
