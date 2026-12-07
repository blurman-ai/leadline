# 160 — Interactive Geomorphology Knobs & Live Isobath Recompute in `tools/viewer/`

- Stage: 4 / Viewer (diagnostics & interactive exploration)
- Module: VIEWER / INTERPOLATE
- Complexity: small–medium
- Depends on: `#159` (`backlog/completed/159_geomorph_principles_into_tension_surface.md`)

---

## Goal

Add live interactive controls for the `tension_surface` geomorphology knobs to `tools/viewer/` so the author can adjust any knob (`depthPower`, `fcNormalWeight` / `navierContours`, `anisoGain`, `planCurvGain`, `tensionScale`, plus optional `bankWeight` / `thalwegWeight`) and watch the 3D seabed surface and synthetic isobaths recompute in real time (~0.1–0.5 s on a real chart patch), with the **held-out truth isobath overlaid** for immediate visual comparison.

---

## Non-Negotiable Architecture Rules

1. **All geometry & PDE math in C++ (`build_rel`), zero math in Python/JS.** `tools/viewer/serve.py` only forwards HTTP requests to a C++ binary (or persistent C++ stdin/stdout worker) and returns the exported JSON scene; `viewer.js` only renders it.
2. **Fast turnaround (~0.1–0.5 s per knob change):**
   - Provide a small preset selector of real chart patches (e.g. `GR3CFQQK rc=22` wide bay holdout `50 m`, `GR4APP12 rc=22` shoal + shelf break holdout `50 m`, `enc_us5ny1cm_sub.chart` harbour with walls/soundings) — or cache the ODT-relaxed CDT in a persistent C++ worker so tweaking knobs only re-runs `solveAndClampDepths` + `densifyAdaptive` without rebuilding the CDT.
3. **Advisory notice preserved** (`advisory reconstruction — NOT navigational depth`).
4. **No stale browser cache** (`Cache-Control: no-store` already set in `serve.py`).

---

## Scope & Deliverables

### 1. C++ Recompute Endpoint / Tool (`tools/tension_viewer_recompute.cpp` or `leadline` subcommand)
- Accepts chart path, optional crop bbox `(x0, y0, x1, y1)`, optional `--holdout H`, and all `TensionSurfaceParams` knobs:
  - `--tension-power P` / `--tension-adaptive-power` (`P2` / `P10`)
  - `--tension-navier-contours`, `--tension-fc-normal W` (`P1`)
  - `--tension-aniso G` (`P8`)
  - `--tension-curv-gain C` (`P3` / `P9`)
  - `--tension-scale S`
  - `--tension-bank W` (`P5`), `--tension-thalweg W` (`P6+P7`)
- Outputs a compact JSON payload containing:
  - Updated surface vertex depths (or full scene mesh when switching chart/patch)
  - Extracted synthetic isobaths (`densifyAdaptive`)
  - Held-out truth isobath polyline (when `--holdout H` is active) + baseline `naive` isobath for side-by-side comparison
  - Live scalar stats: `usedDepthPower`, `recon_mean_m`, `ref_mean_m`, `p95_m`, `wall_ms`

### 2. Local Server Bridge (`tools/viewer/serve.py`)
- Add `POST /recompute` accepting JSON `{ preset, params }` and invoking the Release C++ binary (with `ulimit -v` safety cap and timeout), returning the JSON response.
- Optional: keep a persistent C++ worker process per preset so CDT/ODT is built once and slider updates take < 200 ms.

### 3. Viewer UI (`tools/viewer/viewer.html` + `tools/viewer/viewer.js`)
- Add a collapsible **"Geomorph Knobs (`#159`)"** panel with:
  - **Scene preset dropdown:** `GR3CFQQK bay (H=50m)`, `GR4APP12 shoal/shelf (H=50m)`, `US5NY1CM harbour`
  - **5 primary sliders** (ranked by impact on moving the synthetic isobath toward truth):
    1. `depthPower` (`0.8 .. 2.0`, step `0.05`) + checkbox `adaptive (P10)` (displays auto-estimated `p`)
    2. `fcNormalWeight` (`0 .. 8`, step `0.5`) + checkbox `navierContours (P1)`
    3. `anisoGain` (`0 .. 3`, step `0.25`, `P8`)
    4. `planCurvGain` (`-1.0 .. +1.0`, step `0.1`, `P3` coast vs. `P9` river)
    5. `tensionScale` (`0.5 .. 10.0`, step `0.5`)
  - **Optional sliders:** `bankWeight` (`0 .. 2`, `P5`), `thalwegWeight` (`0 .. 2`, `P6+P7`)
  - **Quick preset buttons:** `Old s2.5 (baseline)`, `#159 Default`, `Reset`
  - **Layer toggles:** `Held-out truth (50m)` (high-contrast bright line), `Naive P1`, `Synthetic (live)`
  - **Live metrics badge:** shows `ref_mean`, `recon_mean`, `p95`, `p_used`, and recompute time in ms.

---

## Definition of Done

- [x] C++ recompute tool builds cleanly in `build_rel` (0 `lizard`/`cppcheck`/`clang-format-18` warnings).
- [x] `tools/viewer/serve.py` serves `POST /recompute` with memory/timeout guards.
- [x] `tools/viewer/viewer.html` + `viewer.js` render live-updating surface + synthetic isobaths + held-out truth isobath when any slider changes (< 0.5 s on patch presets).
- [x] Visual verification screenshot in `gates/160_interactive_viewer.png` showing the knob panel + live comparison against held-out truth.
- [x] Unit test verifying the C++ recompute helper produces exact originals and deterministic output.
