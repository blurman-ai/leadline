#pragma once

#include <memory>
#include <vector>

#include "contour_types.h"
#include "georef.h"
#include "point.h"
#include "sounding.h"

namespace leadline
{

class SourceSpacing;

// DEPARE: depth range (min/max) + boundary segments (union of zmin and zmax isobaths).
// Flood-fill/ring assembly deferred (polygonization is future work, BRIEF §8); for Stage 1 gate,
// vector boundary is sufficient.
struct DeparePolygon
{
  double zmin = 0.0;
  double zmax = 0.0;
  std::vector<Segment> boundary;
  bool dredged = false;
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
  // Absolute WGS84 anchor of the chart frame when its header carries GEOREF (#243); absent otherwise.
  ChartGeoref georef;
  std::vector<Contour> contours;
  std::vector<Sounding> soundings;
  std::vector<DeparePolygon> depare;
  std::vector<Wall> walls;
  std::vector<LandArea> land;
  // #231: the chart's local data spacing frozen BEFORE a pass that adds vertices (curved source
  // isobaths); null = measure on the chart as it stands. See interpolate/source_spacing.h.
  std::shared_ptr<const SourceSpacing> sourceSpacing;
};

} // namespace leadline
