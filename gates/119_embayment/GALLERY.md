# #119 water compartments — gate renders

Blue = bay, green = isobath corridor, purple fill = flat pocket, orange = reach between two shores with one bank red and the
other blue. Grey with a dashed closure = weak. Magenta = mouth, open end or side mouth. Yellow = junction, the water
where reaches meet. Red dots = base points, cyan =
heads. Brown hatching = land inside, thick purple line = pier or other barrier. Fills are transparent, so nested
compartments look darker. PNGs are not committed. The author has not reviewed these renders yet.

| Render | What to look at |
|---|---|
| `evidence_empty_bay.png` | One bay without soundings; mouth on both corners, head in the middle of the back |
| `bay_island_pier.png` | The same bay with an island, attached land and a pier: one bay, all three drawn inside |
| `forked_inlet_geometry.png` | Outer bay, upper basin, two arms that meet at the spur |
| `contour_corridor_geometry.png` | Corridor between two equal isobaths, two open ends |
| `river_island_fork.png` | River with an island, two equal passages beside it, two arms; yellow junctions at both island ends and at the fork |
| `US5BALAD_all.png` | Ship channel found twice, between the 9.1 m and between the 10.9 m banks |
| `AU5HIN01_reaches.png` | The river ends between its two capes; junctions join it to its arms and creeks |
| `AU5HIN01_all.png` | Bays: the nearly straight north-east coast is grey except for real notches; the inlet and the basin are blue |
| `GR4APP12_reaches.png` | Strait between the two southern islands |
| `GR4APP12_all.png` | Bays on closed island coasts; many small coves |

Regenerate (real charts are in the ignored `data/enc/crossband/`; add `--only bays|corridors|reaches` for one mechanism):

```sh
cmake -B build/rel119 -S . -G Ninja -DCMAKE_BUILD_TYPE=Release -DLEADLINE_BUILD_LABS=ON
cmake --build build/rel119 --target embayment_probe
build/rel119/embayment_probe --chart <file.chart> --out <file.compartments.txt>
python3 tools/plot_embayment.py <file.chart> <file.compartments.txt> <file.png> --title <name>
```
