#pragma once

#include <cstddef>
#include <vector>

#include "chart.h"
#include "contour_types.h"
#include "point.h"
#include "sounding.h"

namespace leadline
{

// Rule D4 restoration: exact shared edges of two depth areas where one range ends at L and the other
// begins at L. Zero-width ranges carry no opposite side and are not evidence; charted coverage is subtracted
// exactly; chart-frame edges and seams between source cells never restore. Returned segments are marked `restored`.
struct RestoredIsobathRejection
{
  Point a;
  Point b;
  double level = 0.0;
  Sounding sounding;
};

struct DepareRestoration
{
  std::vector<Contour> contours;
  std::vector<RestoredIsobathRejection> rejections;
  std::size_t chartedEdges = 0;
  std::size_t frameEdges = 0;
};

[[nodiscard]] DepareRestoration restoreDepareIsobaths(const SparseChart &chart);

[[nodiscard]] SparseChart mergeRestoredIsobaths(const SparseChart &chart, const DepareRestoration &restoration);

[[nodiscard]] SparseChart withRestoredIsobaths(const SparseChart &chart);

} // namespace leadline
