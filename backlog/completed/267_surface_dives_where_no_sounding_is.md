# 267 — The surface dives below every sounding in open water

- Stage: 4
- Module: INTERPOLATE
- Complexity: medium
- Filed: 2026-12-25 (seen in #266)
- Relates: #266, #212

JP54NC8H (12000, 15700): the soundings around are 40, 42, 43 and 38 m, the plain triangulation gives 42 m, the surface 52.9 m. The slope from the shore goes on under the flat water, and below the deepest
contour nothing holds it: the area is 20..200 m and the bracket of the levels is open downwards. Deeper than the chart says is the unsafe side. #266 no longer draws isobaths there, the depths remain.
JP54NC8H (11700, 9950) looks the same. Count such places on the corpus first: free vertices deeper than every sounding of their hollow.

More places, where the bound of the depth area used to hide the dive and #262 moved it to a sounding: US3EC08M (23588, 266918), 14.1 m between 10.9 and 11.2; JP34NC8G (62188, 17258); JP54NC8J (13125, 9394).

**Done when**
- [x] A free vertex below the deepest contour is not deeper than the soundings around it support; the rule has no constant per chart.
- [x] Hidden soundings and the hold-out gate are not worse; entry in `DECISIONS.md`.

Done and in the product by default. Evidence: [ledger](../claude/267/LEDGER.md).
