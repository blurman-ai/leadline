# 281 — ledger

## The 14 places where a deeper arm is still left aside

Lines of `097a9f4e`, 27 charts of `data/enc/crossband`. Only the six charts below give any; the other 21, with US3EC08M and GR3CFQQK, give `arm 0`. For one chart, from the root of the repository (build/release with `-DLEADLINE_BUILD_LABS=ON`):

```
C=data/enc/crossband/NO3B1208.chart; B=build/release
$B/expected_thalweg_probe --chart $C --out lines.txt --tin chart.tin
$B/isobath_channel_probe --chart $C --out channels.txt
python3 tools/check_thalwegs.py $C lines.txt chart.tin --channels channels.txt --list 999
```

Without `--channels` the check of water beside the line does not run and no `arm` is printed. The count is one per channel line, its worst place. Class J: two channels found apart meet, and the one that ends on the other is deeper than one side of it (#283). Class W: a deeper way over soundings beside the line, no line there.

| Chart | Line | Place (m of the chart) | Told, pass aside > pass taken, m | Class |
|---|---|---|---|---|
| AU439145 | 33 | 25696, 64315 | line 67: 4.8 > 0.0 | J |
| AU439145 | 38 | 27656, 78065 | 5.0 > 2.0 | W |
| AU5HAS01 | 2 | 1612, 1574 | 5.0 > 3.4 | W |
| GR5QQK01 | 1 | 9312, 5082 | line 3: 12.4 > 11.6 | J |
| JP34NC8G | 4 | 86781, 26114 | line 3: 30.0 > 19.4 | J |
| JP34NC8G | 12 | 80644, 22375 | 14.8 > 12.4 | W |
| JP54NC8J | 6 | 2189, 18160 | line 11: 8.9 > 7.5 | J |
| NO3B1208 | 91 | 36537, 88089 | line 249: 316.2 > 250.0 | J |
| NO3B1208 | 122 | 32275, 6548 | line 86: 250.0 > 200.0 | J |
| NO3B1208 | 425 | 56076, 69245 | 50.0 > 20.0 | W |
| NO3B1208 | 361 | 68226, 61918 | line 366: 100.0 > 75.0 | J |
| NO3B1208 | 264 | 46727, 35030 | line 413: 122.5 > 100.0 | J |
| NO3B1208 | 271 | 49654, 65698 | line 333: 122.0 > 100.0 | J |
| NO3B1208 | 19 | 51964, 63351 | 500.0 > 491.8 | W |

9 J and 5 W. Looked at on the map: AU5HAS01 line 2 and NO3B1208 line 91. That the W places are troughs beside the axis (#272) is likely and not proved.

## Arms with an open end (after the review)

An arm can come to a place where the water goes on: the banks of a ring have steps without a charted line, at the edge of the chart and at mouths of side pools. In 5 of 21 channels of GR3CFQQK and 4 of 17 of GR5QQK08, up to 2.1 km long. `IsobathPair::openSteps` tells them, `ChannelWay` carries them to the end of the line.
