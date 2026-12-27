# Landform classification scenes (#289)

Small sparse chart scenes with known expected answers for soundings, banks, pits and ordinary seabed geometry.
Rules referenced here are defined in [`docs/SURFACE_RULES.md`](../../../../docs/SURFACE_RULES.md).

## Scene table

| File | Picture | Expected answer per sounding | Rules |
|---|---|---|---|
| `closed_bank_7m.chart` | Closed 10 m octagonal ring inside a 15 m outer square, with one sounding at the center and four 15 m context soundings outside. | `(500, 500, 7)`: **bank**. Surrounding `15 m` soundings: ordinary (nothing stands out). | S1, S2, S3, S4 |
| `closed_pit_13m.chart` | Closed 10 m octagonal ring inside a 5 m outer square, with one sounding at the center and four 5 m context soundings outside. | `(500, 500, 13)`: **pit**. Surrounding `5 m` soundings: ordinary (nothing stands out). | S1, S2, S3, S4 |
| `closed_equal_level_10m.chart` | Closed 10 m octagonal ring inside a 15 m outer square, with a sounding equal to the ring level at `(500, 500, 10)` and four 15 m context soundings outside. | `(500, 500, 10)`: **nothing stands out**. Surrounding `15 m` soundings: ordinary (nothing stands out). | S2, S4, I2 |
| `horseshoe_bank_open_deeper.chart` | 10 m horseshoe spanning 270 deg around `(500, 500)` (**line broken off on the chart** in open water), open south toward a 15 m contour and 14 m soundings; outer 15 m soundings flank west, north and east. | `(500, 500, 7)`: **bank**. Context soundings (`14 m`, `15 m`): ordinary (nothing stands out). | S1, S2, S3, S4 |
| `horseshoe_spur_open_shallower.chart` | One continuous 10 m isobath with a northward tongue around `(500, 500)`: arms turn outward along `y = 360` to `x = 0` and `x = 1000`, parallel to shallower 5 m (`y = 200`) and 3 m (`y = 0`) contours; 15 m contour north and 14 m soundings flank west/east/north. | `(500, 500, 7)`: **spur, nothing stands out**. Context soundings: ordinary (nothing stands out). | S2, S3 |
| `horseshoe_bank_open_edge.chart` | 10 m horseshoe around `(500, 500)` whose arms run straight on to the bottom chart edge (`y = 0`) with no data south of the opening; from `(500, 500)` the 10 m line covers **328.7 deg** (computed). 15 m soundings flank west, north and east. | `(500, 500, 7)`: **bank (low confidence)**. Context soundings (`15 m`): ordinary (nothing stands out). | S1, S2, S3, S4 |
| `horseshoe_pit_open_shallower.chart` | 10 m horseshoe spanning 270 deg around `(500, 500)` (**line broken off on the chart** in open water), open south toward a 5 m contour and 6 m soundings; outer 5 m soundings flank west, north and east. | `(500, 500, 13)`: **pit**. Context soundings (`5 m`, `6 m`): ordinary (nothing stands out). | S1, S2, S3, S4 |
| `horseshoe_channel_head_open_deeper.chart` | One continuous 10 m isobath with a northward tongue around `(500, 500)`: arms turn outward along `y = 360` to `x = 0` and `x = 1000`, parallel to deeper 15 m (`y = 200`) and 18 m (`y = 0`) contours; 5 m contour north and 6 m soundings flank west/east/north. | `(500, 500, 13)`: **channel head, nothing stands out**. Context soundings: ordinary (nothing stands out). | S2, S3 |
| `horseshoe_pit_open_edge.chart` | 10 m horseshoe around `(500, 500)` whose arms run straight on to the bottom chart edge (`y = 0`) with no data south of the opening; from `(500, 500)` the 10 m line covers **328.7 deg** (computed). 5 m soundings flank west, north and east. | `(500, 500, 13)`: **pit (low confidence)**. Context soundings (`5 m`): ordinary (nothing stands out). | S1, S2, S3, S4 |
| `channel_u_continuous.chart` | One continuous U-shaped 10 m isobath running up one side of a channel (`x = 300`), round its closed end (`y = 820`) and down the other side (`x = 700`), inside a 5 m U-shaped outer contour, with 14 m soundings along the middle. | All soundings (including `14 m` along the middle): **channel, nothing stands out**. | S2, S3 |
| `channel_floor_deepest_no_ring.chart` | Two parallel 10 m contours (`y = 200`, `y = 800`) flanked by 5 m contours (`y = 0`, `y = 1000`), with three floor soundings `(400, 500, 14)`, `(800, 500, 14.6)` and `(1200, 500, 14.2)` and no ring. | All three soundings (including deepest `14.6 m`): **no pit**. | S2, S3 |
| `ordinary_even_slope.chart` | Parallel 5 m, 10 m, 15 m and 20 m straight contours forming a uniform slope, with three rows of soundings at exact linear depths (`7.5`, `12.5`, `17.5 m`). | All nine soundings: **nothing stands out**. | S1, S2 |
| `ordinary_slope_foot.chart` | Steep slope from 5 m (`y = 0`) through 10 m (`y = 200`) to 15 m (`y = 400`), meeting a flat 16 m floor with nine soundings. | All nine soundings (including the foot row at `y = 550`): **nothing stands out**. | S1, S2 |
| `ordinary_flat_floor.chart` | Outer 10 m square contour enclosing five 10 m soundings, including a center sounding strictly inside the hull. | All five soundings: **nothing stands out**. | S1, S2, S5 |
| `ordinary_channel_middle.chart` | Two parallel 10 m contours (`y = 200`, `y = 800`) flanked by 5 m contours (`y = 0`, `y = 1000`), with three 14 m soundings along the centerline (`y = 500`). | All three soundings: **nothing stands out**. | S1, S2 |
| `ordinary_winding_isobath.chart` | Even slope from 5 m (`y = 0`) to 15 m (`y = 1000`) with a gently winding 10 m contour (amplitude 100 m over 2000 m), and six soundings beside the bends on both shallow and deep sides. | All six soundings: **nothing stands out**. | S1, S2, S3 |

## Related existing fixtures

These existing charts remain untouched because other tests assert on them:

- `bank_ring.chart`: closed 10 m square ring with a 4 m sounding (no surrounding contour context).
- `pit_ring.chart`: closed 10 m square ring with a 16 m sounding (no surrounding contour context).
- `flat_shelf.chart`: three 10 m soundings in a DEPARE polygon (no interior sounding).
- `partial_bend_with_sounding.chart`: open two-segment 10 m bend with a 12 m sounding inside it (`S3` contradiction noted in `docs/SURFACE_RULES.md`).
