#pragma once

#include <vector>

#include "chart.h"

namespace leadline
{

class Quantizer;
class TruthField;
struct SeabedParams;

struct ChartBuildOptions
{
  std::vector<double> levels = {10.0, 15.0, 20.0};
  // Step of coarse DEM grid for synthetic soundings: chart receives not regular sample,
  // but cartographic extrema (pits/banks/thalweg points) found on coarsened field.
  int soundingStep = 24;
  double depareZmin = 10.0;
  double depareZmax = 20.0;
  // Target scale denominator (e.g., 50000 for 1:50k): synthetic marching-squares contours are
  // thinned Douglas-Peucker under tolerance ~0.3 mm·denominator to fit density corridor of real
  // ENC isobaths (task 086). 0 = no generalization (compatibility). Apply ONLY to demo synthetic;
  // real ENC contours already generalized.
  double targetScaleDenom = 0.0;
  // After DP, round sharp contour corners (deflection > 60°) by pointwise Chaikin so the SYNTHETIC test
  // chart resembles a real chart's smooth isobaths (086 / DECISIONS 2026-06-27). Constructed points
  // snapped to integer grid (predicates exact). Applies only with targetScaleDenom > 0; NOT for real ENC.
  bool smoothContourCorners = false;
  // Break-lines (walls/coastline, grid coordinates) where generalization does NOT thin contour vertices
  // — otherwise contour along constraint collapses to long edge → sliver (JOURNEY §59).
  // Caller fills BEFORE buildSparseChart (caller builds walls). Empty = protection disabled.
  std::vector<Segment> protectLines;
  // Break-lines (grid) onto which marching-squares crossings snap if DEM cell cuts
  // zero-width fault/wall. This fixes 094: contour at wall should lie ON wall, not
  // inside adjacent DEM cell.
  std::vector<Segment> breakLines;
};

DeparePolygon buildDepare(const TruthField &field, double zmin, double zmax, const Quantizer &quant);
Wall buildWall(const SeabedParams &params, const Quantizer &quant);

// Assemble chart (contours + soundings + DEPARE) from ANY truth field. Walls added by caller
// (analytical wall — buildWall; real ones from ENC) so assembly is source-agnostic.
SparseChart buildSparseChart(const TruthField &field, const Quantizer &quant, const ChartBuildOptions &opts);

// Uniform isobath ladder {step, 2*step, ...} up to maxLevel inclusive — the knob of the
// chart-density experiments (fabrication side; real charts carry non-uniform ladders).
[[nodiscard]] std::vector<double> ladderLevels(double step, double maxLevel);

// Even-odd point-in-polygon over a boundary segment list (exterior ring plus holes in one list, so
// even-odd excludes the holes). Shared by LNDARE masking and DEPARE audits.
[[nodiscard]] bool boundaryContainsPoint(const std::vector<Segment> &boundary, double x, double y);

// Filter out DEPARE polygons whose [zmin, zmax] bounds duplicate existing charted contours (or
// shoreline 0 m + a charted contour) before triangulation / clamping. Preserves DEPARE-only charts
// (when chart.contours is empty), exact dredged areas (DRGARE, zmin == zmax), and depth areas
// carrying bounds not already represented by DEPCNT.
[[nodiscard]] std::vector<DeparePolygon> filterRedundantDepare(const SparseChart &chart);

} // namespace leadline
