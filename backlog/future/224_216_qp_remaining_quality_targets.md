# 224 — Close remaining #216 QP target gaps (JP44 x-ray level_mark, GR3 opt-in regression)

> **Parked 2026-12-21 (product push): opt-in QP relaxer R&D paused while shipping v1 product.**

- Stage: 4 product surface
- Source: follow-up of `#216` (`backlog/glm/216/LEDGER.md`, committed `9a7ce68`)
- Size: one agent-day
- Files: `src/interpolate/local_relax_qp.*`, `src/interpolate/local_relax.*`, `tests/local_relax_test.cpp`

## Measured gaps from #216 (opt-in `--sched-local-relax-qp`, product default unchanged #161)
1. **JP44MONC product `#207` x-ray b4096**: `level_mark = 18` vs target `<= 7` (`29 -> <=7`, -75%);
   default `tension` is `29`, `#215` opt-in b4096 was not lower. Repro:
   `leadline densify JP44MONC.chart out.iso 1.0 50 --surface canonical --sched-budget 4096
   --sched-local-relax --sched-local-relax-chart-bracket --sched-local-relax-qp`
   + `iso_quality --iso out.iso --chart JP44MONC.chart --worst 5`.
2. **GR3CFQQK opt-in x-ray** (`unexcused 10822` vs default `6360`, unsupported `47` vs `42`,
   `level_mark 3` vs `5`): check whether the opt-in QP increase is a real defect or expected noise from
   canonical scheduling; do not accept a regression without measuring direction at the frozen sites.
3. **In-band hidden-level guard** (replaces the retired 100 m target): levels above 50 m are outside
   the product depth band (`AGENTS.md`, 2026-12-15), so the `#216` GR4APP12 hidden-100 m `unexc50=2`
   target is retired. Measure GR4APP12 hidden 30 m (bracket 20/50) before/after instead: `#216` QP
   `recon_br_mean 130.6 / p95 628.7` vs canonical without QP `130.5 / 625.3` (dispatcher, 2026-12-15);
   treat it as a no-regression check only.

## Check sounding
- JP44MONC b4096 x-ray: `level_mark <= 7`, `dangling_interior_ends == 0`, `isobath_on_land == 0`,
  no regression in `unexcused`/`loops` beyond #216's recorded values.
- GR4APP12 hidden 30 m (in-band, ≤50 m): no regression vs the recorded baseline (`130.6 / 628.7`);
  no gate above 50 m depth (`AGENTS.md` depth band).
- `tests/local_relax_test.cpp` affine/KKT/strip/flat tests stay green; `scripts/check.sh` gating steps green.
Record result in `backlog/glm/224/LEDGER.md` + `DECISIONS.md`; close the ticket with the measured state.
