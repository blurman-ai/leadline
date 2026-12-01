#include "densify.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <utility>

namespace leadline
{

namespace
{

// Unique chart source levels, sorted in ascending order.
std::vector<double> sourceLevels(const SparseChart &chart)
{
  std::vector<double> src;
  src.reserve(chart.contours.size());
  for (const Contour &c : chart.contours)
  {
    src.push_back(c.level);
  }
  std::sort(src.begin(), src.end());
  src.erase(std::unique(src.begin(), src.end()), src.end());
  return src;
}

// Ordinal number of level in global grid with step interval from base. One grid per chart
// -> stride divisibility gives consistent thinning across faces (determinism).
int latticeIndex(double level, double base, double interval)
{
  return static_cast<int>(std::lround((level - base) / interval));
}

} // namespace

std::vector<double> densifiedLevels(const SparseChart &chart, const DensifyParams &p)
{
  const std::vector<double> src = sourceLevels(chart);
  std::vector<double> out;
  for (std::size_t i = 0; i + 1 < src.size(); ++i)
  {
    for (int k = 1; src[i] + k * p.interval < src[i + 1] - 1e-9; ++k)
    {
      const double level = src[i] + k * p.interval;
      if (level <= p.maxDepth)
      {
        out.push_back(level);
      }
    }
  }
  return out;
}

int faceStride(const TinField &tin, int face, double scale, const DensifyParams &p)
{
  const double edgeM = faceMeanEdge(tin, face) / scale; // grid units -> world meters
  if (edgeM <= p.denseEdgeM)
  {
    return 1;
  }
  if (edgeM >= p.sparseEdgeM)
  {
    return p.maxStride;
  }
  const double frac = (edgeM - p.denseEdgeM) / (p.sparseEdgeM - p.denseEdgeM);
  const int stride = 1 + static_cast<int>(std::lround(frac * (p.maxStride - 1)));
  return std::clamp(stride, 1, p.maxStride);
}

std::vector<IsoLevel> densifyAdaptive(const TinField &tin, double scale, const DensifyParams &p,
                                      const std::vector<double> &levels)
{
  std::vector<IsoLevel> out;
  out.reserve(levels.size());
  const double base = levels.empty() ? 0.0 : levels.front();
  const int nFaces = static_cast<int>(tin.ct.mesh.triangles.size());
  for (const double level : levels)
  {
    const int idx = latticeIndex(level, base, p.interval);
    IsoLevel full = contourLevel(tin, level);
    IsoLevel kept;
    kept.level = level;
    for (const IsoSeg &s : full.segs)
    {
      if (s.face >= 0 && s.face < nFaces && idx % faceStride(tin, s.face, scale, p) == 0)
      {
        kept.segs.push_back(s);
      }
    }
    out.push_back(std::move(kept));
  }
  return out;
}

StripSurface buildStripSurface(const SparseChart &chart, const StripRefineParams &refineParams,
                               const StripRelaxParams &relaxParams)
{
  CdtInput in = cdtInputFromChart(chart);
  const ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
  resolveWallNodeDepth(buildDcel(ct), in);
  const TinField base = buildTinField(ct, in.depth);
  const StripRefineResult rr = stripRefine(base, in, chart, refineParams);
  StripRelaxParams relax = relaxParams;
  relax.originalNodeCount = rr.originalNodeCount;
  const StripRelaxResult rl = stripRelax(rr.tin, rr.input, chart, relax);
  StripSurface out;
  out.tin = rl.tin;
  out.input = rl.input;
  out.originalNodeCount = rr.originalNodeCount;
  out.refine = rr.stats;
  out.relax = rl.stats;
  return out;
}

std::vector<IsoLevel> densifyChartStrip(const SparseChart &chart, const DensifyParams &p, bool adaptive,
                                        StripSurface &surfaceOut)
{
  surfaceOut = buildStripSurface(chart);
  const std::vector<double> levels = densifiedLevels(chart, p);
  if (!adaptive)
  {
    return contourLevels(surfaceOut.tin, levels);
  }
  return densifyAdaptive(surfaceOut.tin, chart.scaleX, p, levels);
}

} // namespace leadline
