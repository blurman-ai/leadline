# 199 — Derive "near a source-isobath break" from chart density

- Stage: 4 instruments / objective
- Module: VALIDATE / GEOMORPH
- Size: at most one agent-day
- Depends on: #198
- Blocks: the smoothness axis of every shape verdict, #201
- Touches: the #198 measurer, `kink_audit` (`phi_allow`), GLOSSARY, DECISIONS, tests/
- Filed: 2026-12-14, split from #195
- Method: `docs/RESEARCH_LOOP.md` "The iteration"; ledger in `backlog/glm/199/LEDGER.md`

## Goal
BRIEF §0.1: a synthetic isobath is smooth everywhere except near a break of a source isobath, and *near*
depends on the chart density. Derive that distance as a rule of the chart's own data and use it in the
measurer and in `phi_allow`, replacing the chosen `R ~ 2 x median contour link`.

## Evidence the rule may draw on (not prescribed)
Contour-vertex spacing around the break, distance to the neighbouring isobaths (strip width), soundings
nearby, the break angle. Real charts are one source of evidence: where do charted intermediate isobaths
break relative to the breaks of their neighbours?

## Промер
On GR4APP12, JP44MONC, NO5D1211 and one crossband chart not used while deriving, print per chart: breaks of
the hidden reference isobath, how many fall within the derived *near* of a source break (excused) and how
many outside. Gallery: the 5 worst excused and the 5 worst unexcused breaks, to show the rule excuses the
breaks a hydrographer would keep and no others.

## Done when
The rule and its derivation are recorded in DECISIONS (public source, or stated as the project's own
derivation with its evidence); `phi_allow` and the #198 measurer use it; a test pins it on a fixture.
If reference isobaths often break far from any source break, record that — the rule needs another input;
do not tune a constant. Stop at one agent-day.
