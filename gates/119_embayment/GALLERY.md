# #119 water compartments — gate renders

Blue = bay, green = corridor, purple = flat pocket; darker blue = nested. Magenta = mouth or open end, red = base
points, cyan = heads, black = coast and walls, grey = isobaths and land edges. PNGs are not committed. The author
has not reviewed these renders yet.

| Render | What to look at |
|---|---|
| `evidence_empty_bay.png` | One bay without soundings; mouth on both corners, head in the middle of the back |
| `forked_inlet_geometry.png` | Outer bay, upper basin, two arms that meet at the spur |
| `contour_corridor_geometry.png` | Corridor between two equal isobaths, two open ends |
| `US5BALAD_all.png` | Ship channel found twice, between the 9.1 m and between the 10.9 m banks |
| `AU5HIN01_all.png` | Winding inlet and basin found; river between two coasts missed; shallow bends reported |
| `GR4APP12_all.png` | Bays on closed island coasts found; strait between the two southern islands missed |

Regenerate (real charts are in the ignored `data/enc/crossband/`):

```sh
cmake -B build/rel119 -S . -G Ninja -DCMAKE_BUILD_TYPE=Release -DLEADLINE_BUILD_LABS=ON
cmake --build build/rel119 --target embayment_probe
build/rel119/embayment_probe --chart <file.chart> --out <file.compartments.txt>
python3 tools/plot_embayment.py <file.chart> <file.compartments.txt> <file.png> --title <name>
```
