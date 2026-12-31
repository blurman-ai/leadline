# Navigation drawing endpoints

All times are on the final timeline. The endpoint is the first frame at full
coverage. The last two seconds of the departure and the final rest use the same
track raster as the drawing. The white ship symbol is a separate overlay.

| Shot | Tracks, labels, rings and marks | Last endpoint (s) | Rest comparison |
|---|---|---:|---|
| `f0` | Berth, Sea, two closure signs and departure track | 8.533 | 0 pixels changed before encoding |
| `k1` | Outgoing title, incoming title, charted labels and bend ring | 15.967 | 0 pixels changed before encoding |
| `lead` | Leadline title, chart and layer captions, bend ring | 30.700 | Reviewed video copied as H.264 packets |
| `f2a` | Strait title, depth labels and cruise track | 44.133 | 0 pixels changed before encoding |
| `f2b` | Same cruise track, sounding labels and rebuilt-view title | 52.900 | 0 pixels changed before encoding |
| `el` | Flat triangles, Elastic sheet and literature labels | 63.767 | Reviewed video copied as H.264 packets |
| `p1` | Charted depths and the two section labels | 78.167 | 0 pixels changed before encoding |
| `l6` | Charted depths and the two pit-comparison labels | 84.967 | Reviewed video copied as H.264 packets |
| `p2` | Charted depths, straight joins and rebuilt profile labels | 88.867 | Reviewed video copied as H.264 packets |
| `head` | Headland and bay rulers, inset curves and labels | 96.100 | Reviewed video copied as H.264 packets |
| `p8` | Rule-off and rule-on panel labels and loop | 102.367 | Reviewed video copied as H.264 packets |
| `bay` | Deep axis, Bank and Pit labels | 108.833 | Reviewed video copied as H.264 packets |
| `wat` | Charted depths and 120 ft waterline ruler | 112.800 | Reviewed video copied as H.264 packets |
| `f3a` | Bank-to-bank joins, charted depths and title | 127.567 | Reviewed video copied as H.264 packets |
| `f3b` | Channel title and charted depths as the joins are replaced | 132.033 | Reviewed video copied as H.264 packets |
| `cut` | Section trace, 12 ft marks, ruler, 7 ft label and title | 138.367 | Reviewed video copied as H.264 packets |
| `met` | Methods title and the fifteen tile labels | 144.467 | Reviewed video copied as H.264 packets |
| `f1` | Tide, 18 ft and 30 ft callouts, and the fixed bend ring | 159.733 | Reviewed video copied as H.264 packets |
| `f4` | The same bend ring, depth labels and confidence key | 166.067 | Reviewed video copied as H.264 packets |
| `f5b` | Shallow crosses and the sounding-to-sounding arrows | 178.267 | Reviewed video copied as H.264 packets |
| `f5` | Tide, two comparison labels and the clearance ruler | 186.500 | 0 pixels changed before encoding |
| `f6` | Tide, Berth, Sea, comparison labels and both AIS tracks | 196.467 | 0 pixels changed before encoding |
| `open` | Viewer title and subtitle through both chart states | 204.867 | 0 pixels changed before encoding |
| `get` | Summary title and four output captions | 216.667 | 0 pixels changed before encoding |
| `cr` | Source headings and citations | 218.167 | Reviewed video copied as H.264 packets |

The following marks also match their drawn raster at the first fully
visible frame and at the shot's rest, even when the map behind them changes.

| Shot | Mark | Fully visible (s) | Changed pixels |
|---|---|---:|---:|
| `f0` | First closure sign | 4.400 | 0 |
| `f0` | Second closure sign | 5.867 | 0 |
| `k1` | Bend ring | 15.967 | 0 |
| `f6` | Tide +3.4 ft | 187.700 | 0 |
| `f6` | By the chart | 190.567 | 0 |
| `f6` | Rebuilt seabed | 194.300 | 0 |

| Track layer | Complete on screen (s) | Partial masks | Established pixels differing from the complete track |
|---|---:|---|---:|
| f0 | 8.533 | 25%, 50%, 75%, 98% | 0 |
| f2a / f2b | 44.133, carried across the bridge | 25%, 50%, 75%, 98% | 0 |
| f6 | Upper at the cut, lower at 196.467 | 25%, 50%, 75%, 98% | 0 |

The last `f2a` frame and the first `f2b` frame match at every pixel
before encoding, including the 18 ft and 300 ft labels.
