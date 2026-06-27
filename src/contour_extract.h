#pragma once

#include <vector>

#include "point.h"
#include "quantizer.h"
#include "truth_field.h"

namespace leadline
{

// Isobath segment between two vertices on integer grid.
struct Segment
{
  Point a;
  Point b;
};

// Isobath at one level: set of segments (marching squares does not stitch them into polylines).
struct Contour
{
  double level = 0.0;
  std::vector<Segment> segments;
};

// Marching squares over truth field at level; crossing vertices quantized to
// integer grid via quant → become immutable chart vertices (sparse-source).
// breakLines — chart break-lines in grid coordinates: if horizontal DEM-cell edge cuts
// break-line, crossing snaps to it so zero-width wall/fault doesn't retreat into cell.
std::vector<Segment> extractLevel(const TruthField &field, double level, const Quantizer &quant,
                                  const std::vector<Segment> &breakLines = {});

// Extract multiple levels (sparse-source: e.g., {10, 15}).
std::vector<Contour> extractContours(const TruthField &field, const std::vector<double> &levels, const Quantizer &quant,
                                     const std::vector<Segment> &breakLines = {});

} // namespace leadline
