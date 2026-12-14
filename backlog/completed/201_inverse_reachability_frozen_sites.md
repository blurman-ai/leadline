# 201 — Inverse experiment: what the model can reach on two frozen sites

- Stage: 4 research
- Module: research (instruments + opt-in flags)
- Size: at most one agent-day
- Depends on: #198, #200 (#199 for the smoothness axis; without it, mark smoothness "unexcused breaks
  not separated")
- Filed: 2026-12-14, split from #195
- Method: `docs/RESEARCH_LOOP.md` "The iteration"; ledger in `backlog/glm/201/LEDGER.md`
- Prior evidence: `backlog/glm/inverse_study/HANDOFF.md` in the archive branch `codex/195-inverse`, commit `c927e09` (history, not a plan;
  gate images there are gitignored and were not archived)

## Goal
With the hidden isobath visible while scoring ("with answer", BRIEF §7), find which settings of the §1.1
controls reproduce it — placement/density, slope targets at contour vertices, relaxation parameters — on two
frozen sites:
- JP44MONC, hidden 10 m, around the sounding (11136.15, 11839.27);
- GR4APP12, hidden 100 m, the bend of `gates/195_inverse_shape.png` (spike at (29874, 37204) m).

## Output per site
Reached or not; the simplest setting that reaches; one-factor sensitivity of each control around it; the
places it cannot reach and why (traces). Gallery with the hidden line, the result and the source isobaths.

## Промер
The #198 measurer on its frozen sample: shape and position together, worst place first.

## Not in scope
Corpus-wide sensitivities, the spatial scale on which settings must vary, and choosing settings without
the answer. File them as tickets from what this one finds. Stop at one agent-day.
