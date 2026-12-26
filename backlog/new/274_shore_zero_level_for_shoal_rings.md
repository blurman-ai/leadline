# 274 — Shore (0 m) as the next shallower level for shoal rings

- Stage: 4
- Module: INTERPOLATE
- Complexity: small
- Filed: 2026-12-25 (from #270)
- Relates: #270, #263

On `NO3B1208`, `chart.contours` starts at `20.0 m` (`[20, 50, ..., 1200]`); the shoreline (`0 m`) is stored in `walls`/`land`, not `chart.contours`. As a result, 30 shoal rings at `20 m` hit `closedRingNoNextLevel` and stay un-ramped. Decide whether `0.0 m` (when the chart has coastline/land) should be included in `mesh.chartLevels` so those shoals ramp safely toward `0.1 m`.

**Done when** the rule for `0.0 m` shore level in `chartLevels` is decided, tested on `NO3B1208`, and recorded in `DECISIONS.md`.
