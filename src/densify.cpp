#include "densify.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <utility>

#include "interpolate/insert_generators.h"
#include "land_mask.h"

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

namespace
{

// Thinning granularity is the WHOLE level: take the finest local stride anywhere along the level
// and keep/drop every segment together. Dropping individual segments would leave degree-1 ends in
// open water (isobath continuity invariant, #151); dropping a whole component/level cannot.
int levelStride(const TinField &tin, double scale, const DensifyParams &p, const IsoLevel &level)
{
  int stride = p.maxStride;
  for (const IsoSeg &s : level.segs)
  {
    if (s.face >= 0 && s.face < static_cast<int>(tin.ct.mesh.triangles.size()))
    {
      stride = std::min(stride, faceStride(tin, s.face, scale, p));
    }
  }
  return std::max(1, stride);
}

} // namespace

std::vector<IsoLevel> densifyAdaptive(const TinField &tin, double scale, const DensifyParams &p,
                                      const std::vector<double> &levels, const std::vector<bool> &skipFace)
{
  std::vector<IsoLevel> out;
  out.reserve(levels.size());
  const double base = levels.empty() ? 0.0 : levels.front();
  for (const double level : levels)
  {
    const int idx = latticeIndex(level, base, p.interval);
    const bool underwater = level > 0.0;
    const IsoLevel full = underwater ? contourLevel(tin, level, skipFace) : contourLevel(tin, level);
    if (full.segs.empty())
    {
      out.push_back(IsoLevel{level, {}});
      continue;
    }
    const int stride = levelStride(tin, scale, p, full);
    out.push_back(idx % stride == 0 ? full : IsoLevel{level, {}});
  }
  return out;
}

std::vector<IsoLevel> contourLevelsMasked(const TinField &tin, const std::vector<double> &levels,
                                          const std::vector<bool> &landMask)
{
  std::vector<IsoLevel> out;
  out.reserve(levels.size());
  for (const double level : levels)
  {
    out.push_back(level > 0.0 ? contourLevel(tin, level, landMask) : contourLevel(tin, level));
  }
  return out;
}

std::vector<IsoLevel> sliceChartSurface(const TinField &tin, const SparseChart &chart, const DensifyParams &p,
                                        bool adaptive, std::vector<bool> *maskOut)
{
  const std::vector<double> levels = densifiedLevels(chart, p);
  const std::vector<bool> landMask = landFaceMask(tin, chart);
  if (maskOut != nullptr)
  {
    *maskOut = landMask;
  }
  if (!adaptive)
  {
    return contourLevelsMasked(tin, levels, landMask);
  }
  return densifyAdaptive(tin, chart.scaleX, p, levels, landMask);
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
                                        StripSurface &surfaceOut, std::vector<bool> *maskOut)
{
  // Opt-in strip uses the best measured strip configuration, not the historical ears-only baseline:
  // shallow-polarity ears avoid the US estuary over-depth regressions and the DEPARE clamp keeps
  // inserted heights inside the chart's own depth-area bracket.
  StripRefineParams refineParams;
  refineParams.flatEarsShallowOnly = true;
  refineParams.depareClamp = true;
  StripRelaxParams relaxParams;
  relaxParams.depareClamp = true;
  surfaceOut = buildStripSurface(chart, refineParams, relaxParams);
  return sliceChartSurface(surfaceOut.tin, chart, p, adaptive, maskOut);
}

CanonicalSurface buildCanonicalSurface(const SparseChart &chart, const SchedulerParams &params)
{
  const CdtInput in = cdtInputFromChart(chart);
  const ChartEvidence evidence(chart, in, params);
  std::vector<EvidenceSource> sources = evidence.sources();
  if (params.earsOnly || params.coarseOnly)
  {
    const InsertKind wanted = params.earsOnly ? InsertKind::FlatEar : InsertKind::CoarseFace;
    sources.erase(
        std::remove_if(sources.begin(), sources.end(), [wanted](const EvidenceSource &s) { return s.kind != wanted; }),
        sources.end());
  }
  InsertScheduler sched(in, sources, chart, params);
  sched.run();
  CanonicalSurface out;
  out.tin = sched.tin();
  out.input = sched.input();
  out.originalNodeCount = sched.originalNodeCount();
  out.stats = sched.stats();
  return out;
}

std::vector<IsoLevel> densifyChartCanonical(const SparseChart &chart, const DensifyParams &p, bool adaptive,
                                            CanonicalSurface &surfaceOut, std::vector<bool> *maskOut)
{
  surfaceOut = buildCanonicalSurface(chart);
  return sliceChartSurface(surfaceOut.tin, chart, p, adaptive, maskOut);
}

Stage4Mesh canonicalMesh(const SparseChart &chart, const CanonicalSurface &surface)
{
  Dcel dcel = buildDcel(surface.tin.ct);
  AnisoField af = buildAnisoField(surface.tin, dcel, AnisoParams{});
  return Stage4Mesh{surface.tin, std::move(dcel), std::move(af),
                    Quantizer(chart.scaleX, chart.scaleY, chart.originX, chart.originY), chart};
}

} // namespace leadline
