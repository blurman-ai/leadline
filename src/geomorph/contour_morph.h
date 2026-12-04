#pragma once

#include <array>
#include <vector>

#include "chart.h"
#include "contour_extract.h"
#include "geomorph/contour_correspondence.h"
#include "geomorph/contour_graph.h"
#include "quantizer.h"

namespace leadline
{

// One constructed intermediate contour component, in WORLD METRES. The polyline is constructed
// geometry, never an edit of the chart: bracketing rungs stay immutable. `anchors` are vertices
// derived directly from a correspondence; `interpolated` are filled along the source line between
// anchors. `branchBreaks` counts places where the target-rung component changed and the morph was
// deliberately broken instead of fabricating a bridge.
struct MorphLine
{
  std::vector<std::array<double, 2>> pts;
  bool closed = false;
  int sourceLine = -1;
  int anchors = 0;
  int interpolated = 0;
  int branchBreaks = 0;
  double lengthM = 0.0;
};

struct MorphStats
{
  int sourceVertices = 0;
  int anchored = 0;
  int interpolated = 0;
  int dropped = 0;
  int branchBreaks = 0;
  double lengthM = 0.0;
};

struct MorphResult
{
  CorrMethod method = CorrMethod::Nearest;
  double fraction = 0.5;
  std::vector<MorphLine> lines;
  MorphStats stats;
};

// Construct the z* line at fraction t=(z*-l1)/(l2-l1) along point-to-point correspondences from
// the shallow rung l1 to the deep rung l2. Correspondence geometry is evaluated in world metres
// (the ENC chart grid is anisotropic); internally it is quantized to millimetres only so the
// published #092 implementations can be reused without changing chart data. Partial correspondence
// is interpolated along the source line between anchors; end tails without two-sided support and
// target-component jumps are broken/marked, not bridged.
[[nodiscard]] MorphResult buildMorphLines(const SparseChart &chart, double l1, double l2, double fraction,
                                          CorrMethod method);

// Chart-grid segments of the constructed lines, snapped through the chart quantizer. This is output
// geometry for measurement/rendering; phase 3 will use the same positions as insertion candidates.
[[nodiscard]] std::vector<Segment> morphSegments(const MorphResult &morph, const Quantizer &quant);

// Total length of stitched reference lines in world metres (diagnostic population context).
[[nodiscard]] double contourLinesLengthM(const std::vector<ContourLine> &lines, const Quantizer &quant);

} // namespace leadline
