# Research brief for the next #195 session

Investigate which chart-visible conditions predict the loss of a contour branch after insertion.
Read BRIEF.md, AGENTS.md, docs/RESEARCH_LOOP.md and the 14 December audit first.
Work in the lab. Leave product behavior, scoring definitions and existing experiments intact.
A reproducible counterexample that changes the next decision is a successful result.

1. State one surprising observation. Write down two competing explanations and an instrument
   failure. For each, predict a different observable at the same location before running anything.
   Choose the cheapest intervention that separates them. Do not start with a list of algorithms.
2. Freeze chart bytes, hidden level, reference stations, mask, reach, solver check, code and commands.
   Separate retrospective diagnosis with REF from prediction using only the remaining chart.
   Test the instrument with identical undirected segments in a different order, an empty response,
   a missing branch and an extra loop. Demand stable decisions, explicit absence and both distances.
   Version any repaired instrument and replay the controls before comparing candidates.
3. Start with JP44MONC at 10 m. At A (11136.1504,11839.2716) the lower-depth neighbor disappears
   with the smaller first pass. At B (1472.7947,27164.4734) the higher-depth neighbor disappears
   during the second pass. Check each ring of incident faces, including tie handling and wall sides.
   Test whether changes in incident depth signs predict loss of two nondegenerate arms at the fixed
   observation scale. Count false alarms and misses over all 20 equal-depth soundings. A sounding
   need not lie on a charted line. Never force a branch merely to pass this test.
4. Distinguish geometry, solved heights and slicing by varying one at a time. Keep the originals
   pinned. Compare both directions, worst fixed locations, runs with shape AND position, and
   missing coverage. Inspect the chart and a cross-section. Show one new failure alongside any gain.
5. Treat A and B as discovery sites. Freeze the prediction before testing another eligible chart.
   If data are insufficient, report the denominator. If the test cannot distinguish the rivals,
   improve the observation. If the idea loses, report which prediction failed and test the next one.
   No product promotion, commits, external actions or unrelated cleanup.

Return the observation, predicted outcomes, one decisive comparison, the strongest counterexample,
the exact replay and the narrowest supported claim. State what would change your mind.

Method references: [rival hypotheses](https://github.com/K-Dense-AI/scientific-agent-skills/blob/main/skills/hypothesis-generation/SKILL.md),
[critical appraisal](https://github.com/K-Dense-AI/scientific-agent-skills/blob/main/skills/scientific-critical-thinking/SKILL.md),
[fixed evaluation](https://github.com/karpathy/autoresearch/blob/master/program.md),
[metamorphic testing](https://i.cs.hku.hk/~tse/Papers/2010s/hlmtCSUR.html).
