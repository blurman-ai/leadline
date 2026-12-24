# 258 — ledger

## 2026-12-24 — edges from wall to wall, before and after a middle line

Tool: `tools/channel_midline_lab.cpp`, plan geometry only, no depth. Channels: the outermost pairs of #255 (`efd011a`, not reviewed yet).
Middle line: chordal axis of the channel polygon (Prasad 1997, known here from the project notes): midpoints of the edges that join the walls in the constrained Delaunay
triangulation of the polygon alone, in order, put into the chart TIN as constrained edges.

27 charts, 574 channel parts:

| | chart TIN | with the middle line |
|---|---|---|
| edges from wall to wall | 17321 | 1 (RU5NTL01, cause not looked at) |
| channel parts with such an edge | 370 | 1 |
| AU5HIN01 river | 361 | 0 |
| flat area (all three corners on walls) of channel 0, 4, 8 of AU5HIN01 | 31.8 % | 0.5 % |

Flat area on the other charts: 0 to 2.9 % after (NO3B1208 worst). What is left are triangles with all corners on one wall, in coves and bends: rule 2 of the ticket is not met yet.

Open:
- The line is made of the vertices of the walls, so it is dense and uneven and wiggles with them; needs an even spacing by the local width.
- Links that would cross a charted isobath inside the channel are left out (1800 to 1900 over all charts): the line has gaps there. A node on the isobath is needed.
- Lines of neighbouring channel parts can cross; the later link is left out.
- Depth: nothing done. Literature on cross-sections comes first.

## 2026-12-24 — the product surface has the same edges; the line alone does not make a bed

`scratch/product_with_line.cpp.txt`: product surface (`tension`, defaults) of AU5HIN01, and the same solve after the middle lines are put into its mesh (nodes free, edges constrained).

| AU5HIN01 | chart TIN | product | product + line |
|---|---|---|---|
| edges from wall to wall | 405 | 405 | 0 |
| links of the river middle (782) at 0 m | 340 | 340 | 0 |

So the free nodes of the product do not break these edges. With the line the solver fills the river, but between two soundings the bed still rises to 0.1 to 1 m, and it stands on
the 2 m level where the strip clamp holds it. Edges are solved, the bed is not.

One sounding hidden at a time (`scratch/loo.py`), depth below the wall level, mean absolute error in m. Predictors: neighbours along the line, each read through the section
shape at its own offset u (0 middle, 1 wall), then put back at the offset of the hidden one.

| | n | product | + line | flat section | 1-u^2 | 1-u^4 |
|---|---|---|---|---|---|---|
| AU5HIN01 | 32 | 2.37 | 2.30 | 1.54 | **1.05** | 1.22 |
| US5BALAD | 16 | 0.47 | 0.52 | **0.28** | 0.39 | 0.33 |
| AU5HAS01 | 32 | **1.36** | 1.33 | 2.05 | 1.86 | 1.86 |
| four charts with JP44MONC | 120 | 1.34 | 1.31 | 1.46 | 1.49 | 1.44 |

The product is too shallow in channels (bias -2.24 m on AU5HIN01). Reading depths along the channel halves the error on AU5HIN01 and does harm on AU5HAS01. Suspected, not checked: it helps where
no isobath lies inside the channel, and harms where inner isobaths already say more. Worst predictions are too deep by 6.8 m (AU5HIN01) and 16.8 m (pooled): not usable unguarded.
Small samples, shapes tried on the same charts, detection made with the hidden sounding present: a direction, not evidence for a promotion.

## Way into the product (author: work is done only when it runs by default)

1. #255 reviewed, fixed, merged. 2. Line in `prepareTensionMesh`, spaced by width, joined at isobaths. 3. Depth along the channel as a soft target in the solve, guarded by charted levels.
4. #161 evidence on the hold-out charts, DECISIONS entry, on by default, no flag left.
