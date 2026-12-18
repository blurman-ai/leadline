# Synthetic morphology regions (#220)

Deterministic small fixtures for the synthetic morphology testbed (`backlog/glm/220/`).
Each scene has three files:

- `<scene>.grid` — dense truth depth (TruthField text grid, 121×101, 10 m cells, 1200×1000 m,
  depth positive down). Used by `tools/grid_to_chart.cpp` to fabricate the chart; never pipeline
  input into the classifier.
- `<scene>.members.npy` — truth soft memberships, `uint8` 0..100, shape `(7, 101, 121)` in class
  order `["shelf", "slope", "channel", "pit", "bank", "bay", "wall"]`. Classes may overlap
  (`bank_in_channel`: channel=1 and bank=1 at the bank core).
- `<scene>.chart` — chart-only sparse input (contours, soundings, walls/land; no truth memberships).

Scenes: `flat_shelf`, `linear_slope_stripes`, `curved_basin`, `trapezoid_channel`,
`bank_in_channel`, `pit_in_shelf`, `bank_on_slope`, `bay_wall_channel`.

Regenerate byte-identically after building `grid_to_chart` (labs):
`python3 backlog/glm/220/scenes.py --out tests/fixtures/synthetic/regions --grid-to-chart build/labs/grid_to_chart`

Charts disable contour generalization because `generalizeContour` currently collapses closed rings
(see `backlog/glm/220/LEDGER.md` side findings); contours keep raw marching-squares vertices.

All scene depths lie below the product depth band limit (<= 25 m, product maxDepth = 50 m; #082).

## Bank shapes checked on the source TIN

- `bank_in_channel` has one reference crest at (600 m, 500 m), depth 9.5 m.
  The source TIN retains it inside the 10, 12 and 14 m contours. Two small
  TIN minima at 13.7955 m lie inside the outer ring, outside the reference bank.
- `bank_on_slope` has one reference crest near (600 m, 490 m). On the source TIN
  the crest is at (600 m, 480 m), depth 6.0354 m, inside the 8 and 10 m contours
  and above the surrounding slope.
- `pit_in_shelf` and `linear_slope_stripes` are controls. Their source TINs have
  no interior shallow extrema when connected equal-depth vertices are grouped.

The bank labels describe a shallow form relative to its surroundings. They can
coexist with the surrounding channel or slope. The [open-contour experiment](../../../../backlog/glm/221/LEDGER.md#2026-12-16--bank-fixture-shape-and-open-contours)
uses the same soundings and reference terrain with gaps in the surrounding contours.

## Region-classification transfer scenes (241×201 @ 10 m)

Three larger scenes from the 2026-12-18 region-classification probe (same membership
format, class order and fabrication pipeline as the #220 scenes):

- `compound_reach` (`scenes_big.py`) — curved main channel with a north branch, pits and banks
  on bed, slope and shelf, bay and coast/quay.
- `forked_inlet` (`scenes_big2.py`) — Y-shaped channel with a bed pit, pits and banks on slope and
  shelf, bay and coast/quay.
- `twin_estuary` (`scenes_big3.py`) — two meandering channels merging mid-map to a wavy coast.

Committed here: the three generators and the truth memberships (`*.members.npy`, `uint8` 0..100,
shape `(7, 201, 241)`). The dense truth grids and fabricated charts regenerate deterministically after
building `grid_to_chart`:

```
python3 tests/fixtures/synthetic/regions/scenes_big.py  --out <dir> --grid-to-chart build/labs/grid_to_chart
python3 tests/fixtures/synthetic/regions/scenes_big2.py --out <dir> --grid-to-chart build/labs/grid_to_chart
python3 tests/fixtures/synthetic/regions/scenes_big3.py --out <dir> --grid-to-chart build/labs/grid_to_chart
```

Blind real-chart maps and their TSV exports are not committed: they live only in the
gitignored `tmp/landform-experiment/heldout/real/` closed zone
([RESEARCH_LOOP.md](../../../../docs/RESEARCH_LOOP.md), "Two batteries and isolation").

## Verification battery and mutation set

`tools/verify_morph.py` (battery version in `BATTERY_VERSION`) checks channel flank contrast,
pit/bank ring closure and boundary contrast. `tools/test_battery_mutations.py` injects known
defects into truth-derived predictions on these scenes and fails if the battery misses one.
`tools/run_battery.py` runs the battery over the real charts with a classifier module path.
