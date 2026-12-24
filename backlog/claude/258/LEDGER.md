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
