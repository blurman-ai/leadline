# 203 — Replace `1/d` weights in `#200 LocalRelaxer` with linear-precision / tensioned local relaxation

- Stage: 4 product surface
- Module: INTERPOLATE
- Complexity: medium — `src/interpolate/local_relax.*`, `src/cdt.*` (`vertexNeighbours`), `tests/local_relax_test.cpp`
- Size: at most one agent-day
- Depends on: #200, #201
- Blocks: bringing BRIEF §1.1 in-loop local relaxation to parity with global tension

## Problem (evidence from #201, `backlog/glm/201/LEDGER.md`)
On GR4APP12 hidden 100 m (`budget=32768, width=0.025, spacing=0.02, --no-sched-profile`), `#200 --sched-local-relax` inserts the same local density as global `canonical` (`segs=442` vs `496`), yet severely regresses below `naive`:
- `unexc50 = 12..18`, `maxUnexc10 = 102.7°–152.7°`, crop `ref→rec` mean/max = `250–253 / 1021–1025 m` (vs `naive 164.9 / 965.0 m`, global `canonical 105.2 / 400.8 m`, converged `tension 118.3 / 513.9 m`).
- Increasing `localRelaxRadiusM` `250 → 2000 m` and `localRelaxSweeps` `4 → 64` does not fix `refMax` (`1025 → 1021 m`) and worsens `maxUnexc10` (`102.7° → 152.7°`).
- 1D section `(29500, 37209) → (31800, 37209)` (`gates/201/gr4_section_trace.png`) proves why: `LocalRelaxer`'s inverse-distance (`1/d`) harmonic Laplacian violates linear precision on non-uniform CDT meshes and systematically biases interior heights 15–30 m shallower toward the densely digitized 50 m contour, creating spurious 100 m crossings.

## Goal
Replace `1/d` weights in `LocalRelaxer` with a linear-precision stencil (cotangent / mean-value weights, Floater 2003 / Bobenko & Springborn 2007) and investigate adding local biharmonic / contour-slope terms inside the #200 in-loop relaxation, behind opt-in flags (#161 default unchanged).

## Промер
1. Unit test: on an irregular CDT of a linear plane $z = ax + by + c$, `LocalRelaxer` leaves interior heights unchanged to machine precision (fails on current `1/d` weights, passes after).
2. Frozen GR4APP12 100 m site (`crossband_bench` + `iso_quality --chart GR4APP12.chart --holdout 100 --bbox 26807.44,32365.42,34807.44,40365.42`): `--sched-local-relax` beats `naive` on both `unexc50` and crop `refMax`, and removes the 15–30 m shallow bias on the `(29500, 37209) → (31800, 37209)` section.

## Done when
Linear-precision test red before / green after; GR4APP12 frozen site promer recorded; Debug `ctest` and `scripts/check.sh` green. Stop at one agent-day.
