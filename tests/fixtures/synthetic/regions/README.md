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
