# 263 — Shore of LNDARE without COALNE or SLCONS is not in the triangulation

- Stage: 2
- Module: INGEST / CDT
- Complexity: medium
- Filed: 2026-12-25 (found by #261)
- Relates: #151, #261

The triangulation knows the shore only from the `WALL` lines (COALNE, SLCONS). Where the edge of a land area against a depth area has no such line, triangles run from the water over land. They
are closed for isobaths, rightly, so the isobaths of the water next to them break off.

Shore against a depth area without a line, metres: JP34NC8G 338114, US3EC08M 147791, JP44MONC 118461, GR5QQK08 58217, JP54NC8H 45293, GR3CFQQK 43126, JP54NC8J 37091, RU5NTL01 35812,
JP54MONC 21178, US5BALAF 14421, AU439145 12873, AU5HAS01 6551, US5HPWCM 3906; NO3B1208 none. On US5HPWCM it leaves three gaps in the isobaths of the creek: (6180, 1590), (6130, 1150),
(6460, 850).

**To decide first:** what depth such a shore has. Open piers are left out of the walls on purpose (`is_open_pier_line`), and the water goes on below them; a missing coastline is at 0 m. The edge of the
land area alone does not tell which it is.

Seen on the way: a charted isobath whose segment has both ends on the shore takes the depth of the shore there (`addNode` keeps the shallower value), so other isobaths cross it: US5VA1VG
(3890..3930, 2300..2500).

**Done when** the area of closed faces with their centroid in the water is counted before and after on the corpus, and the isobaths run through at the three places above.
