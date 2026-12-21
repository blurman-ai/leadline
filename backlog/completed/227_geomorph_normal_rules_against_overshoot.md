# 227 — Geomorphological rules for normals at source data that prevent overshoot

> **Closed 2026-12-21 as consolidated into #235 (`36d1583`, `1e7df87`; `backlog/glm/227/REPORT.md`).**

- Stage: 4 product surface (research)
- Module: GEOMORPH / INTERPOLATE
- Depends on: DECISIONS 2026-12-18 (smooth surface; overshoot governed by normals)
- Complexity: hard (open research, idle-run sized)

## Question

On a smooth surface an overshoot — a deepening or shoaling the chart does not show — comes from the normals
(gradients) given at the source data: contour vertices and soundings. Which **geomorphological** rules,
readable from the chart alone, choose those normals so that the surface between two source isobaths never
leaves the strip and never invents a feature, while keeping the slopes the chart implies?

Example of the kind of rule sought: a steep descent that ends on a flat floor must not carry its slope past
the deeper contour into a fake pit. Others may concern shelf breaks and rollovers, banks and crests, channel
flanks and thalwegs, closed contours, soundings on a flat, walls and coasts.

## Why it matters

It decides how the normals of the smooth path (#229) and of the present solver are set. The present rules
(`docs/GEOMORPH_PRINCIPLES.md` P1–P12) are penalty weights inside the solve and were judged on depth and
hidden-isobath numbers, not on overshoot.

## Useful answer

A list of rules, each with: the chart situation it reads, the normal it sets (direction and magnitude or a
bound), its public source or the measured evidence, where it fails, and its effect on overshoot and on the
shape of hidden isobaths at real sites (≤ 50 m). A rule that does not hold is a result. Update the registry
in `docs/GEOMORPH_PRINCIPLES.md` with the verdicts.
