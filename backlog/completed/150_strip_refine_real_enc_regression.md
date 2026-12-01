# 150 — Fix `strip_refine` real-ENC regression: sounding-blind override, confetti loops, and O(N) slowdown

**Status:** new  
**Area:** `src/interpolate/strip_refine.{h,cpp}`, `src/interpolate/hormann_profile.{h,cpp}`, `src/interpolate/strip_relax.{h,cpp}`  
**Severity:** P0 (blocks real-world ENC deployment)  
**Reproducer:** `JP44MONC.chart` (Kanmon Strait, Band 4, 20 330 source vertices, levels `[0, 2, 5, 10, 20, 30]`), holdout `5 m` between `2 m` and `10 m`:
```bash
./build_rel/strip_lab --chart data/enc/crossband/JP44MONC.chart --holdout 5
./build_rel/strip_lab --chart data/enc/crossband/JP44MONC.chart --holdout 5 --strip-refine --strip-relax
```

---

## Measured Failure (2026-12-01)

| Metric on `JP44MONC` (holdout `5 m`) | Naive P1 | `#146` + `#147` Strip + Relax | Delta |
|---|---:|---:|---|
| `recon_bracketed mean` | `124.75 m` | **`427.94 m`** | **3.4× WORSE** |
| `recon_bracketed p95` | `462.21 m` | **`1441.23 m`** | **3.1× WORSE** |
| `ref_bracketed mean` | `93.62 m` | **`160.00 m`** | **1.7× WORSE** |
| `ISO components` (5 m contour) | **`15`** | **`254`** | **17× confetti explosion** |
| `ISO length` | `184.3 km` | `247.6 km` | +34% spurious loops |
| Inserted Steiner vertices | `0` | **`57 096`** (on 14 043 originals!) | 4× mesh blow-up |
| Release wall time | **`1.07 s`** | **`69.19 s`** | **65× slower** |

Meanwhile on sounding-sparse real EMODnet terrain (`trench_80`, 7 levels, holdout `220 m`), the same code achieved **`146.2 m → 94.7 m` (−35.2%)**, `components 1 → 1`.

---

## Root Causes to Investigate & Fix

1. **Sounding-blind Hormann profile overrides real `SOUNDG` soundings (confetti loops `15 → 254`):**
   - `strip_refine` subdivides spanning triangles that already contain or sit right next to charted `SOUNDG` soundings and assigns them sounding-blind `hormannAt(p, L1, L2)`.
   - When real `SOUNDG` depths disagree with the geometric distance ratio `d1/(d1+d2)` (which is normal on shoals, channels, banks, and irregular seabed), stamping Hormann heights around pinned `SOUNDG` vertices creates hundreds of fake closed contour bullseyes around individual soundings.
   - Relaxation (`#147`) cannot undo 57k wrong prior points with `alphaNear = 0.30` and 24 sweeps.
   - **Direction:** do NOT overwrite faces that already have sounding support / narrow spacing, or weight/skip insertion near `Cartographic` soundings (or initialize inserted heights from a sounding-respecting blend rather than pure sounding-blind Hormann).

2. **Vertex explosion (`57 096` inserted on a `14 043`-vertex chart):**
   - `maxSpanM = 0.25 * medianLinkM` and `minSpacingM` scale from `medianLinkM`, which is tiny on detailed ENC coastlines/harbours (a few metres), causing `strip_refine` to carpet wide open `[2, 10]` strips with tens of thousands of Steiner points.
   - **Direction:** refine only where the TIN actually bridges flat bend ears (`L1-L1-L1`) or genuinely coarse spanning chords relative to local strip width (not `0.25 * dense_harbour_linkM`), with a sane insertion budget / spacing tied to strip width.

3. **Cross-coastline / cross-island `nearestPointOnLines` jump & O(N) slowdown (`69 s`):**
   - `hormannAt` calls `nearestPointOnLines` (linear scan over every contour segment in the cell) for every candidate face × 2 passes, ignoring coastlines (`COALNE` / `LNDARE`) and walls (`SLCONS`).
   - On an archipelago / strait (`JP44MONC`, `GR4APP12`), the nearest segment on `L2` can lie on the *other side of an island or peninsula*, assigning a completely wrong depth and blowing up runtime to 69 s in Release.
   - **Direction:** add a spatial index (e.g. grid/BVH over contour segments) for `nearestPointOnLines` AND restrict/guard contour queries so they don't jump across land/wall barriers (or derive strip correspondence along TIN connectivity / barrier-respecting flood).

---

## Acceptance

- On `JP44MONC` (holdout `5 m`) and `GR4APP12` (holdout `30 m`):
  - `#146` + `#147` must **not** regress against Naive P1 on `recon_bracketed mean` or `ref_bracketed mean` (target: clear improvement, no confetti explosion: `ISO components` stays close to Naive, not 17×).
  - Release runtime on 20k–50k vertex ENC cells stays within **a few seconds** (not 69 s).
- Keep existing wins and invariants:
  - `trench_80` (holdout `220 m`) keeps its ~−35% gain.
  - `curvy` keeps its bend-recovery gain.
  - `originals-exact == 0`, `bracket_violations == 0`, deterministic, `ctest` + `scripts/lint.sh` green.
- Record the text diagnostic summary from `strip_lab` (`POP`, `ISO`, `STRIPREFINE`, `RELAX`, wall time) on `JP44MONC` and `GR4APP12` before/after (human visual check in `/view` is separate; agent iterates from text diagnostics, not PNGs).
