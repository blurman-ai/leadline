# Landform classification scenes (#289)

Small sparse chart scenes with known expected answers for soundings, banks, pits and ordinary seabed geometry.
Rules referenced here are defined in [`docs/SURFACE_RULES.md`](../../../../docs/SURFACE_RULES.md).

## Scene table

| File | Picture | Expected answer per sounding | Rules |
|---|---|---|---|
| `closed_bank_7m.chart` | Closed 10 m octagonal ring inside a 15 m outer square, with one sounding at the center and four 15 m context soundings outside. | `(500, 500, 7)`: **bank**. Surrounding `15 m` soundings: ordinary (nothing stands out). | S1, S2, S3, S4 |
| `closed_pit_13m.chart` | Closed 10 m octagonal ring inside a 5 m outer square, with one sounding at the center and four 5 m context soundings outside. | `(500, 500, 13)`: **pit**. Surrounding `5 m` soundings: ordinary (nothing stands out). | S1, S2, S3, S4 |
| `horseshoe_bank_open_deeper.chart` | 10 m horseshoe spanning 270 deg around `(500, 500)`, open south toward a 15 m contour and 14 m soundings; outer 15 m soundings flank west, north and east. | `(500, 500, 7)`: **bank**. Context soundings (`14 m`, `15 m`): ordinary (nothing stands out). | S1, S2, S3, S4 |
| `horseshoe_spur_open_shallower.chart` | 10 m horseshoe spanning 270 deg around `(500, 500)`, open south toward shallower 5 m and 3 m contours and soundings; 15 m contour north and 14 m soundings flank west/east/north. | `(500, 500, 7)`: **spur, nothing stands out**. Context soundings: ordinary (nothing stands out). | S2, S3 |
| `horseshoe_bank_open_edge.chart` | 10 m horseshoe spanning 270 deg around `(500, 500)` with both open ends reaching the bottom edge (`y = 0`) and no data south of the opening; 15 m soundings flank west, north and east. | `(500, 500, 7)`: **bank (low confidence)**. Context soundings (`15 m`): ordinary (nothing stands out). | S1, S2, S3, S4 |
| `horseshoe_pit_open_shallower.chart` | 10 m horseshoe spanning 270 deg around `(500, 500)`, open south toward a 5 m contour and 6 m soundings; outer 5 m soundings flank west, north and east. | `(500, 500, 13)`: **pit**. Context soundings (`5 m`, `6 m`): ordinary (nothing stands out). | S1, S2, S3, S4 |
| `horseshoe_channel_head_open_deeper.chart` | 10 m horseshoe spanning 270 deg around `(500, 500)`, open south toward deeper 15 m and 18 m contours and soundings; 5 m contour north and 6 m soundings flank west/east/north. | `(500, 500, 13)`: **channel head, nothing stands out**. Context soundings: ordinary (nothing stands out). | S2, S3 |
| `horseshoe_pit_open_edge.chart` | 10 m horseshoe spanning 270 deg around `(500, 500)` with both open ends reaching the bottom edge (`y = 0`) and no data south of the opening; 5 m soundings flank west, north and east. | `(500, 500, 13)`: **pit (low confidence)**. Context soundings (`5 m`): ordinary (nothing stands out). | S1, S2, S3, S4 |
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
