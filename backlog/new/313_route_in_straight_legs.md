# 313 — A route in straight legs, as ships sail

- Stage: 5
- Module: `src/routing/route.cpp`, `leadline route`.
- Depends on: none.
- Complexity: medium.
- Filed: 2026-12-31. The author on the film frames of #259: the route is crooked, ships do not sail like that.

## What is wrong

`planRoute` runs Dijkstra from face centroid to face centroid of the TIN. A turn costs nothing, there is no straight leg
and no least distance to refused water. The zigzag also adds length, so the cheapest path of the graph is not the
cheapest path on the water.

Measured on the advisory faces of the two #312 runs with the draft [`legs.py`](../../tools/film/legs.py) (10 m raster,
refused faces drawn last):

| Place | Program: points, length, least margin | Straight legs | Length | Margin to refused | Caution |
| --- | --- | --- | --- | --- | --- |
| Favorite Channel | 488, 24.6 km, 10 m | 3; courses 342, 326, 348 | 20.3 km | 230 m | 2.4 % |
| Rudyerd Bay | 141, 6.7 km, 20 m | 5; courses 96, 90, 63, 45, 58 | 5.4 km | 58 m | 1.0 % |

With only the program's own confidence cost, Favorite is one leg of 20.0 km on 331, but 15.7 % of it is Caution and the
least confidence is 0.02. So the price of Caution decides the shape, and the least confidence on a leg must be shown:
the two routes in the table touch 0.34 and 0.004.

## Done when

- [ ] `leadline route` gives turn points and straight legs: course, length, least depth, least confidence and least
      distance to refused water for each leg.
- [ ] The least distance to refused water is an input. No leg crosses a refused face, checked exactly on the TIN.
- [ ] The price of a turn and of Caution water are named parameters with a stated default.
- [ ] Tests that can fail: an open basin gives one leg; an obstacle gives a turn; a gap narrower than the margin gives
      no route.
- [ ] The film frames of #259 take the legs from the program and `legs.py` is removed.
