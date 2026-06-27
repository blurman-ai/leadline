#pragma once

#include <vector>

#include "chart.h"
#include "contour_tin.h"
#include "tin_field.h"

namespace leadline
{

// Parameters for isobath densification (082). interval — base step between source levels;
// maxDepth — depth cap (DEFAULT 50 m, deeper not densified — sparse data, see DECISIONS);
// denseEdgeM/sparseEdgeM — density proxy thresholds (mean TIN edge length in world
// meters): where local face is coarser than sparseEdgeM, local step thins by ×maxStride.
struct DensifyParams
{
  double interval = 1.0;
  double maxDepth = 50.0;
  double denseEdgeM = 50.0;
  double sparseEdgeM = 500.0;
  int maxStride = 8;
};

// Base levels STRICTLY between adjacent chart source levels (step interval),
// filtered by depth cap (level > maxDepth not emitted). Source levels are not
// re-emitted. Global list is basis of grid for density-adaptive thinning.
std::vector<double> densifiedLevels(const SparseChart &chart, const DensifyParams &p);

// Local stride of face by density proxy (mean-edge in world meters via scale):
// 1 on dense faces, up to maxStride on sparse. Deterministic (integer from linear scale).
[[nodiscard]] int faceStride(const TinField &tin, int face, double scale, const DensifyParams &p);

// Density-adaptive densification: slices TIN by base levels, but on each face keeps
// only levels whose ordinal in the grid is divisible by face's local stride. Bracket
// holds (isobath still strictly between face corner depths). Deterministic.
std::vector<IsoLevel> densifyAdaptive(const TinField &tin, double scale, const DensifyParams &p,
                                      const std::vector<double> &levels);

} // namespace leadline
