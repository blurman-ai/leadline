# 205 — Corpus-wide §1.1 control sensitivity, spatial scale of variation, and blind (no-answer) selection

- Stage: 4 research
- Module: VALIDATE / INTERPOLATE
- Complexity: hard — corpus sweep over `crossband_typed_194` (7 coarse charts / 17 pairs) with #198+#199 measurer and blind hold-out split (#167)
- Size: at most one agent-day (scope to sensitivity + spatial scale first; split blind rule if needed)
- Depends on: #201, #196
- Blocks: any blind product-default promotion of §1.1 controls (#161)

## Motivation (from #201, `backlog/glm/201/LEDGER.md`)
Ticket #201 ("with answer" on two frozen sites) established that the §1.1 controls do **not** share one global optimum across different strip geometries:
- **GR4APP12 100 m** (3.7 km strip with pronounced bend): `tensionScale` has a narrow PASS window around `2.5` (fails at `0.5, 1.0, 5.0, 10.0`), while `anisoGain = 3.0` + `contourKinkHinges = on` cleanly drops `refMax` `514 → 356 m` at `unexc50 = 0`.
- **JP44MONC 10 m** (15 km flat contourless shelf with `z = 10.00 m` soundings): `tensionScale = 2.5` fails (`unexc50 = 8, 158°`), requiring `tensionScale = 10` and `maxSpacingM <= 100 m`, while contour-vertex controls (`aniso`, `navier`, `fcNormal`, `planCurv`) have zero effect 6–9 km from source contours.

## Goal
1. Measure corpus-wide one-factor sensitivities of the §1.1 controls (`tensionScale`, `anisoGain`, `contourKinkHinges`, `maxSpacingM`, `depthPower`) across the typed #196 tune split using the #198+#199 measurer.
2. Identify the chart-derived spatial scale (e.g. local strip width vs sounding spacing) on which `tensionScale` and `maxSpacingM` must vary so one rule serves both narrow bends (GR4APP12) and wide shelves (JP44MONC).
3. Test candidate blind (no-answer) rules on the #167 held-out split; do **not** flip the product default (#161) in this ticket.

## Промер
Per-chart `#198+#199` smoothness (`unexc50`, `maxUnexc10`, `gate`) + `#198` frozen-sample positional deviations (`ref→rec` / `rec→ref` mean, p95, worst) on all tune charts, then one blind pass on held-out charts. Ledger in `backlog/glm/205/LEDGER.md`.

## Done when
Sensitivity table, spatial-scale finding, and blind-rule verdict recorded in `LEDGER.md` with one blind critic pass. Stop at one agent-day.
