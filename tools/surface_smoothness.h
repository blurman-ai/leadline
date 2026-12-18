#pragma once
// #231 lab: smoothness of the FINAL product surface (after insertion and relaxation) for three variants of the
// same chart: the chart as charted ("off"), the #231 chord control ("chord": the same new source-isobath
// vertices placed on the straight chord) and the curved source isobaths ("curve"). Measures, per 2 km cell:
//   - crease: how much the slope turns across a free (non-constraint) mesh edge, length-weighted;
//   - isobath turning: total absolute turning per km of the product isobaths at three resampling steps.
// Paired cell-by-cell comparison with a bootstrap CI of the median difference and a Wilcoxon signed-rank test.

#include <string>
#include <vector>

#include "chart.h"
#include "densify.h"

namespace leadline::lab
{

struct SmoothnessArgs
{
  std::string name;      // chart label for the output lines
  std::string cellsCsv;  // per-cell metrics, appended (one row per chart x variant x cell)
  double cellM = 2000.0; // comparison cell size, metres
  std::vector<std::string> variants{"off", "chord", "curve"};
  SurfaceParams params;                                           // product parameters (schema flags)
  surface::SurfaceMethod method = surface::kDefaultSurfaceMethod; // --surface
};

// Builds the surface for every variant, prints SM / PAIR lines and appends the cells CSV. Returns 0 on success.
int runSurfaceSmoothness(const SparseChart &chart, const SmoothnessArgs &args);

// Pools cells CSVs written by runSurfaceSmoothness (any number of charts) and prints the pooled PAIR lines.
int poolSurfaceSmoothness(const std::vector<std::string> &csvPaths);

} // namespace leadline::lab
