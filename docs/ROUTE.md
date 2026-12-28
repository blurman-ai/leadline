# `leadline route`

Appraises one passage on one chart in three ways: the raw chart band, plain triangulation and the Leadline surface.
**Advisory, for simulation and appraisal. Never a navigation depth.**

```sh
leadline route <chart> <outdir> --from <x0> <y0> --to <x1> <y1> \
  [--draft 12.5] [--ukc 1.0] [--low-conf 0.55] [--water-level 0.0] [--tide <curve> --chart-datum <name>]
```

| Option | Meaning |
|---|---|
| `--from`, `--to` | Start and end, metres in the frame of the chart |
| `--draft` | Draught of the vessel, m |
| `--ukc` | Under-keel margin, m. Squat, waves and currents are not computed: put them in here |
| `--low-conf` | Below this confidence a passable face is Caution, never Go |
| `--water-level` | Height of the water above chart datum, m, for the maps and routes; negative below it |
| `--tide` | A tide curve; writes the tidal windows |
| `--chart-datum` | Sounding datum of the chart (`SDAT` in the S-57 cell). Required with `--tide`; a curve above another datum is refused |

Ranges and defaults: `leadline params --json`, `commands.route` and `command_inputs.route`.

Clearance = depth at chart datum + water level − draught − margin. The three ways take the same level.

## Output

- `route_summary.json`: the route of each way at `--water-level`.
- `faces_<raw|naive|advisory>.csv`: every face with depth, clearance, confidence and status. Depths stay at chart datum.
- `tide_windows.json`, with `--tide`: for each way, apart for `go_only` and `go_or_caution`:
  - `reach`: `connected`, `endpoint_not_usable` (land, outside the chart, or low confidence for `go_only`) or
    `separated` (no way between them at any water level);
  - `level_needed_m`: the water level at which a route appears;
  - `shallowest`: x, y, depth and confidence of the place that decides it;
  - `windows`: opening, closing and highest water in UTC. The least clearance beyond the margin is given at the highest
    water; it is zero at opening and closing. `cut_at_start` and `cut_at_end` mean that the curve ends first.

The clearance in the windows is that of the deepest route. The route in `route_summary.json` is the cheapest one and may
have less.

## Tide curve

```
KIND prediction
STATION 8664022 GEN. DYNAMICS PIER, COOPER R.
SOURCE NOAA CO-OPS https://...
DATUM MLLW
2027-01-01T00:00Z 0.482
2027-01-01T00:06Z 0.455
```

`KIND` is `prediction` or `synthetic`. Samples stand at most an hour apart: high and low waters alone are refused.
`python3 tools/fetch_tide.py <station> <first day> <last day> <out>` downloads one from NOAA. It needs a harmonic
station. The curve holds for its station; the tide elsewhere on the passage may come earlier, later, higher or lower.

`tools/plot_tide.py` draws two levels and the windows, `tools/plot_routing.py` the three ways side by side.
