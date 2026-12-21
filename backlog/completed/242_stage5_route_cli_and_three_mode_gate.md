# 242 — Stage 5b: `leadline route` CLI and three-mode headline gate figure

> **Closed 2026-12-21: `leadline route` shipped in the product CLI with deterministic `route_summary.json` and `faces_<mode>.csv` exports for all three appraisal modes; `tools/plot_routing.py` renders the three-mode headline. Gate images `gates/stage5_three_modes_synth.png` (synthetic 10–20 m channel) and `gates/stage5_three_modes.png` (real ENC fixture) are generated and registered in `gates/MANIFEST.md` as PENDING author review. `tests/route_cli_test.cpp` covers the mode separation and byte-identical re-runs.**

- Stage: 5
- Module: `src/cli/`, `tools/plot_routing.py`, `gates/`
- Depends on: #173 (Stage 5a `src/routing/` passability & planner), #238 (`channelAxes` on `SurfaceBuild`)
- Blocks: #244 (Stage 6b article package & `regen_gates.sh`)
- Complexity: medium (≤ 1 agent-day)
- Touches: `src/cli/route.{h,cpp}` (new), `src/cli/product_registry.cpp`, `CMakeLists.txt`, `tools/plot_routing.py` (new), `tests/route_cli_test.cpp` (new), `gates/MANIFEST.md`

## Goal

Expose Stage-5 routing in the product CLI (`leadline route`) and generate BRIEF's headline three-mode visual gate (`raw` / `naive` / `advisory` with confidence hatching + #238 channel axes + loud advisory caveat banner) on one synthetic `10–20 m` channel scene and one real ENC chart.

*(Absorbs legacy June gate spec #037.)*

## Scope

1. **Product CLI command (`src/cli/route.{h,cpp}`, registered in `src/cli/product_registry.cpp`).**
   Usage:
   ```
   leadline route <chart> <outdir> --from <x0> <y0> --to <x1> <y1> [--draft 12.5] [--ukc 1.0] [--low-conf 0.55]
   ```
   - Runs all three `AppraisalMode`s (`RawChart`, `Naive`, `Advisory`) in C++ using `#173`.
   - Writes deterministic files into `<outdir>` (fixed precision, no timestamps):
     - `route_summary.json` — advisory disclaimer string, input parameters, chart world bbox, `#238` channel axes polylines, and per-mode `{found, totalCostM, lengthM, minClearanceM, minConfidence, cautionShare, waypoints: [[x, y, depth, clearance, confidence, status], ...]}`;
     - `faces_<mode>.csv` — per-face triangle vertices `(x0,y0,x1,y1,x2,y2)`, `effectiveDepth`, `clearance`, `confidence`, `status` (`0=NoGo, 1=Caution, 2=Go`) so Python plots exact TIN faces without recomputing geometry.
2. **Plotting-only renderer (`tools/plot_routing.py`).**
   - Pure plotting in Python (no geometry, no depth interpolation, no pathfinding).
   - Draws a 3-panel side-by-side figure (`1: Raw Chart (DEPARE bound)`, `2: Naive Triangulation (P1)`, `3: Leadline Advisory Surface + Confidence`):
     - Common axes, scale bar in metres, source contours/walls/soundings overlaid;
     - Passability faces coloured cleanly (`NoGo` muted red/coral, `Caution` hatched amber/alpha, `Go` safe blue-green; low-confidence areas visibly hatched in Panel 3);
     - Planned route polyline (or explicit `"NO ROUTE (DEPARE 10–20 m conservative block)"` badge in Panel 1);
     - `#238` detected channel axes drawn as subtle dashed centreline reference in Panel 3;
     - Prominent banner across the figure: `"ADVISORY RECONSTRUCTION FOR APPRAISAL & SIMULATION — NOT AUTHORITATIVE NAVIGATION DEPTH"`.
3. **Gates & tests.**
   - Produce `gates/stage5_three_modes_synth.png` (analytic seabed / synthetic `10–20 m` channel scene) and `gates/stage5_three_modes.png` (real ENC chart fixture or corpus chart), and register them in `gates/MANIFEST.md` (status `PENDING` author review per `AGENTS.md`).
   - `tests/route_cli_test.cpp`: runs `cmdRoute` on a deterministic fixture, checks output files exist, disclaimer is present, `RawChart` rejects while `Advisory` routes, and re-run is byte-identical.

## Definition of Done

- [ ] `leadline route` works from the product binary and is covered by `tests/route_cli_test.cpp` in `ctest`.
- [ ] `gates/stage5_three_modes_synth.png` and `gates/stage5_three_modes.png` generated cleanly by `tools/plot_routing.py` and recorded in `gates/MANIFEST.md`.
- [ ] Follow [docs/ENGINEERING.md](../../docs/ENGINEERING.md) and [AGENTS.md](../../AGENTS.md); `scripts/check.sh` green.
