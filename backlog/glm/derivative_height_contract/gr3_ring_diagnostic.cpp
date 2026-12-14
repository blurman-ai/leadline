#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart_ops.h"
#include "chart_reader.h"
#include "densify.h"
#include "geomorph/contour_graph.h"
#include "interpolate/closed_contour_guide.h"
#include "interpolate/strip_common.h"
#include "interpolate/tension_surface.h"
#include "quantizer.h"
#include "tin_build.h"
#include "validate/strip_bench.h"

using namespace leadline;

namespace
{

std::vector<Segment> closedBoundary(const ContourLine &line)
{
  std::vector<Segment> out;
  for (std::size_t i = 0; i < line.pts.size(); ++i)
  {
    out.push_back(Segment{line.pts[i], line.pts[(i + 1) % line.pts.size()]});
  }
  return out;
}

struct ReferenceAnchor
{
  double x = 0.0;
  double y = 0.0;
  double minX = 0.0;
  double minY = 0.0;
  double maxX = 0.0;
  double maxY = 0.0;
  int vertices = 0;
  int totalLines = 0;
  int closedLines = 0;
};

ReferenceAnchor referenceAnchor(const std::vector<ContourLine> &lines, const Quantizer &q)
{
  ReferenceAnchor out;
  out.totalLines = static_cast<int>(lines.size());
  for (const ContourLine &line : lines)
  {
    out.closedLines += line.closed ? 1 : 0;
    for (const Point &p : line.pts)
    {
      const double x = q.toWorldX(p.x);
      const double y = q.toWorldY(p.y);
      if (out.vertices == 0)
      {
        out.minX = out.maxX = x;
        out.minY = out.maxY = y;
      }
      out.minX = std::min(out.minX, x);
      out.maxX = std::max(out.maxX, x);
      out.minY = std::min(out.minY, y);
      out.maxY = std::max(out.maxY, y);
      out.x += x;
      out.y += y;
      ++out.vertices;
    }
  }
  if (out.vertices > 0)
  {
    out.x /= out.vertices;
    out.y /= out.vertices;
  }
  return out;
}

int referenceVerticesInside(const ContourLine &ring, const std::vector<ContourLine> &reference)
{
  if (!ring.closed)
  {
    return 0;
  }
  const std::vector<Segment> boundary = closedBoundary(ring);
  int count = 0;
  for (const ContourLine &line : reference)
  {
    for (const Point &p : line.pts)
    {
      count += boundaryContainsPoint(boundary, static_cast<double>(p.x), static_cast<double>(p.y)) ? 1 : 0;
    }
  }
  return count;
}

} // namespace

int main(int argc, char **argv)
{
  const std::string path = argc > 1 ? argv[1] : "data/enc/crossband/GR3CFQQK.chart";
  const SparseChart full = readChart(path);
  const double holdoutLevel = widestHoldoutLevel(full);
  const HoldoutChart held = holdOutLevel(full, holdoutLevel);
  const SparseChart &chart = held.chart;
  const Quantizer q(chart.scaleX, chart.scaleY, chart.originX, chart.originY);
  const ReferenceAnchor anchor = referenceAnchor(held.referenceLines, q);

  CdtInput input = cdtInputFromChart(chart);
  ConstrainedTriangulation ct = delaunayConstrained(input.nodes, input.constraints);
  const TinField baseTin = buildTinField(std::move(ct), input.depth);
  const TensionSurfaceParams params;
  const TensionOdtCache cache = prepareTensionMesh(baseTin, cdtInputFromChart(chart), chart, params);
  const ClosedContourDiagnostics diag =
      diagnoseClosedContourGuidance(baseTin, chart, q, cache.input, cache.originalNodes);
  const ContourGraph graph = buildContourGraph(chart);
  int wallNodes = 0;
  int wallZero = 0;
  for (int i = 0; i < cache.originalNodes; ++i)
  {
    const std::size_t idx = static_cast<std::size_t>(i);
    wallNodes += cache.input.wallNode[idx] ? 1 : 0;
    wallZero += cache.input.wallNode[idx] && cache.input.depth[idx] == 0.0 ? 1 : 0;
  }

  std::printf("RUN chart=%s variant=tension-holdout exact=widestHoldoutLevel+holdOutLevel+ODT holdout=%.1f "
              "ref_lines=%d ref_closed_lines=%d ref_vertices=%d ref_centroid_world_m=%.1f,%.1f "
              "ref_bbox_world_m=%.1f,%.1f..%.1f,%.1f originals=%d free=%d wall_zero=%d/%d closedct=%d/%d rings=%zu\n",
              path.c_str(), holdoutLevel, anchor.totalLines, anchor.closedLines, anchor.vertices, anchor.x, anchor.y,
              anchor.minX, anchor.minY, anchor.maxX, anchor.maxY, cache.originalNodes, cache.freeNodes, wallZero,
              wallNodes, diag.guidance.pockets, diag.guidance.nodes, diag.rings.size());
  std::printf("COLUMNS ring line_index level vertices centroid_grid centroid_world_m interior_soundings/"
              "interior_contour_vertices slope_samples/needed negative_positive median_slope_m_per_m "
              "free_inside guided hidden_ref_vertices_inside reject form\n");
  int ringNo = 0;
  int targetRows = 0;
  int targetAccepted = 0;
  int targetNoFree = 0;
  for (const ClosedContourRingDiagnostic &r : diag.rings)
  {
    const ContourLine &line = graph.lines[static_cast<std::size_t>(r.lineIndex)];
    const int hiddenInside = referenceVerticesInside(line, held.referenceLines);
    targetRows += hiddenInside > 0 ? 1 : 0;
    targetAccepted += hiddenInside > 0 && r.reject == ClosedContourReject::None ? 1 : 0;
    targetNoFree += hiddenInside > 0 && r.reject == ClosedContourReject::NoFreeNodes ? 1 : 0;
    std::printf(
        "RING %d line=%d level=%.1f vertices=%d centroid_grid=%lld,%lld centroid_world_m=%.1f,%.1f "
        "interior=%d/%d slope=%d/%d sign=%d/%d median=%.6f free=%d guided=%d hidden_inside=%d reject=%s form=%s\n",
        ringNo++, r.lineIndex, r.level, r.vertices, static_cast<long long>(r.centroidX),
        static_cast<long long>(r.centroidY), r.centroidWorldX, r.centroidWorldY, r.interiorSoundings,
        r.interiorContourVertices, r.slopeSamples, r.slopeSamplesNeeded, r.negativeSlopes, r.positiveSlopes,
        r.medianExteriorSlope, r.freeNodesInside, r.guidedNodes, hiddenInside, closedContourRejectName(r.reject),
        r.medianExteriorSlope < 0.0 ? "depression" : "shoal-or-flat");
  }
  std::printf("SUMMARY target_rings_containing_hidden_ref=%d target_accepted=%d target_no_free=%d accepted=%d "
              "total_closed=%zu\n",
              targetRows, targetAccepted, targetNoFree, diag.guidance.pockets, diag.rings.size());
  return 0;
}
