#pragma once

#include <string>
#include <vector>

#include "contour_extract.h"
#include "point.h"
#include "quantizer.h"
#include "seabed.h"
#include "sounding_sample.h"
#include "truth_field.h"

namespace leadline
{

// DEPARE: depth range (min/max) + boundary segments (union of zmin and zmax isobaths).
// Flood-fill/ring assembly deferred (polygonization is future work, BRIEF §8); for Stage 1 gate,
// vector boundary is sufficient.
struct DeparePolygon
{
  double zmin = 0.0;
  double zmax = 0.0;
  std::vector<Segment> boundary;
};

// Source type of a hard land/water construction line. The ingester writes it; geometry never guesses it.
enum class WallType : int
{
  Coastline = 0,
  Quay = 1,
};

// Wall/quay as break-line (polyline on integer grid). drySideHeightM is positive upward from the
// vertical datum (S-57 HEIGHT/VERLEN semantics); coastline is exactly 0.
struct Wall
{
  std::vector<Point> line;
  WallType type = WallType::Coastline;
  double drySideHeightM = 0.0;
};

// Depth field is positive downward, so a dry-side height above datum is a negative depth.
[[nodiscard]] inline double wallDryDepth(const Wall &wall)
{
  return wall.type == WallType::Coastline ? 0.0 : -wall.drySideHeightM;
}

// Land area (LNDARE from ENC): boundary segments of rings (exterior + interior-holes in one list,
// even-odd ray-cast excludes holes). Needed for mask: pipeline does NOT interpolate depth over land.
struct LandArea
{
  std::vector<Segment> boundary;
};

// Sparse chart = PIPELINE INPUT (BRIEF §1): contours, soundings, DEPARE, walls.
// scale/origin — quantization parameters (grid ↔ world) for render to return to world.
// PER-AXIS (133): a one-to-one S-57 ingest carries the chart's own lon/lat integers, whose grid is
// anisotropic (scaleX != scaleY). Synthetic charts set scaleX == scaleY.
struct SparseChart
{
  double scaleX = 1.0;
  double scaleY = 1.0;
  double originX = 0.0;
  double originY = 0.0;
  std::vector<Contour> contours;
  std::vector<Sounding> soundings;
  std::vector<DeparePolygon> depare;
  std::vector<Wall> walls;
  std::vector<LandArea> land;
};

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

// Text serialization of chart. Coordinates integer (exact); double with precision 17 (round-trip).
void writeChart(const SparseChart &chart, const std::string &path);
SparseChart readChart(const std::string &path);

// Even-odd point-in-polygon over a boundary segment list (exterior ring plus holes in one list, so
// even-odd excludes the holes). Shared by LNDARE masking and DEPARE audits.
[[nodiscard]] bool boundaryContainsPoint(const std::vector<Segment> &boundary, double x, double y);

// Filter out DEPARE polygons whose [zmin, zmax] bounds duplicate existing charted contours (or
// shoreline 0 m + a charted contour) before triangulation / clamping. Preserves DEPARE-only charts
// (when chart.contours is empty), exact dredged areas (DRGARE, zmin == zmax), and depth areas
// carrying bounds not already represented by DEPCNT.
[[nodiscard]] std::vector<DeparePolygon> filterRedundantDepare(const SparseChart &chart);

} // namespace leadline
