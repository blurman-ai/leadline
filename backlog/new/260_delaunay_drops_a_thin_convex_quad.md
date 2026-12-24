# 260 — `delaunay` returns no triangles for a thin convex quadrilateral

- Stage: 1
- Module: CDT
- Complexity: medium
- Filed: 2026-12-25 (found by the review of #258)
- Relates: #258

```cpp
delaunay({{2, 16}, {7, 8}, {13, 0}, {0, 19}}) // 0 triangles, expected 2
```

The four points are in convex position and no three are on a line. The result is the same at `75f8720`, so it is older than #258. Not analysed yet; the super triangle or the
removal of its faces is the first suspect.

It matters where a small ring is triangulated by itself: `triangulateRing` of the channel bed would find no middle line and leave the channel as it is, without a message. Whether real charts
hit it is not known: count the calls that lose points or area over the corpus first.

**Done when** the case above gives two triangles, a random test on a small grid compares the covered area with that of the convex hull, and the product output of the corpus is compared before and after.
