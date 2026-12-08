#include "interpolate/closed_contour_guide.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <optional>
#include <utility>
#include <vector>

#include "dcel.h"
#include "geomorph/contour_graph.h"
#include "geomorph/segment_index.h"
#include "interpolate/sample.h"
#include "interpolate/strip_common.h"

namespace leadline
{

namespace
{

std::vector<Segment> ringBoundary(const ContourLine &line)
{
  std::vector<Segment> out;
  for (std::size_t i = 0; i < line.pts.size(); ++i)
  {
    out.push_back(Segment{line.pts[i], line.pts[(i + 1) % line.pts.size()]});
  }
  return out;
}

bool hasInteriorEvidence(const ContourGraph &graph, std::size_t lineIndex, const SparseChart &chart,
                         const std::vector<Segment> &boundary)
{
  auto inside = [&boundary](Point p) { return boundaryContainsPoint(boundary, static_cast<double>(p.x), static_cast<double>(p.y)); };
  for (const Sounding &s : chart.soundings)
  {
    if (inside(s.pos))
    {
      return true;
    }
  }
  for (std::size_t k = 0; k < graph.lines.size(); ++k)
  {
    if (k == lineIndex)
    {
      continue;
    }
    for (const Point &p : graph.lines[k].pts)
    {
      if (inside(p))
      {
        return true;
      }
    }
  }
  return false;
}

double medianOf(std::vector<double> values)
{
  const auto mid = values.begin() + static_cast<std::ptrdiff_t>(values.size() / 2);
  std::nth_element(values.begin(), mid, values.end());
  return *mid;
}

double exteriorSlopeMedian(const TinField &baseTin, const Dcel &dcel, const ContourLine &line,
                           const std::vector<Segment> &boundary, const Quantizer &q, bool &valid)
{
  const double gridPerM = std::min(q.scaleX(), q.scaleY());
  const double sampleGrid = std::max(2.0, std::ceil(8.0 * std::max(1e-9, gridPerM)));
  std::vector<double> slopes;
  int negative = 0;
  int positive = 0;
  for (const Segment &seg : boundary)
  {
    const double ax = static_cast<double>(seg.a.x), ay = static_cast<double>(seg.a.y);
    const double bx = static_cast<double>(seg.b.x), by = static_cast<double>(seg.b.y);
    const double dx = bx - ax, dy = by - ay;
    const double len = std::hypot(dx, dy);
    if (len <= 1e-9)
    {
      continue;
    }
    const double mx = 0.5 * (ax + bx), my = 0.5 * (ay + by);
    const double nx = -dy / len, ny = dx / len;
    constexpr double sideEps = 0.125;
    const bool plusInside = boundaryContainsPoint(boundary, mx + sideEps * nx, my + sideEps * ny);
    const bool minusInside = boundaryContainsPoint(boundary, mx - sideEps * nx, my - sideEps * ny);
    if (plusInside == minusInside)
    {
      continue;
    }
    const double outSign = plusInside ? -1.0 : 1.0;
    const double sx = mx + outSign * sampleGrid * nx;
    const double sy = my + outSign * sampleGrid * ny;
    if (boundaryContainsPoint(boundary, sx, sy))
    {
      continue;
    }
    const Point sample{static_cast<std::int64_t>(std::llround(sx)), static_cast<std::int64_t>(std::llround(sy))};
    const std::optional<double> zOut = sampleDepth(baseTin, dcel, sample);
    if (!zOut.has_value())
    {
      continue;
    }
    const double distM = std::max(1.0, strip_detail::worldLen(q, sx - mx, sy - my));
    const double dz = *zOut - line.level;
    if (std::abs(dz) <= 1e-6)
    {
      continue;
    }
    negative += dz < 0.0 ? 1 : 0;
    positive += dz > 0.0 ? 1 : 0;
    slopes.push_back(dz / distM);
  }
  const std::size_t need = std::max<std::size_t>(3, boundary.size() / 4);
  valid = slopes.size() >= need && (negative == 0 || positive == 0);
  return valid ? medianOf(slopes) : 0.0;
}

double ringDistanceM(const SegmentIndex &index, const Quantizer &q, Point p)
{
  std::array<double, 2> near{};
  if (!index.nearest({static_cast<double>(p.x), static_cast<double>(p.y)}, near))
  {
    return 0.0;
  }
  const double dxGrid = static_cast<double>(p.x) - near[0];
  const double dyGrid = static_cast<double>(p.y) - near[1];
  return strip_detail::worldLen(q, dxGrid, dyGrid);
}

} // namespace

ClosedContourGuidance detectClosedContourGuidance(const TinField &baseTin, const SparseChart &chart, const Quantizer &q,
                                                  const CdtInput &input, int originalNodeCount)
{
  ClosedContourGuidance out{std::vector<bool>(input.nodes.size(), false),
                            std::vector<double>(input.nodes.size(), 0.0), 0, 0};
  const ContourGraph graph = buildContourGraph(chart);
  const Dcel dcel = buildDcel(baseTin.ct);
  for (std::size_t lineIndex = 0; lineIndex < graph.lines.size(); ++lineIndex)
  {
    const ContourLine &line = graph.lines[lineIndex];
    if (!line.closed || line.pts.size() < 6)
    {
      continue;
    }
    const std::vector<Segment> boundary = ringBoundary(line);
    if (hasInteriorEvidence(graph, lineIndex, chart, boundary))
    {
      continue;
    }
    bool valid = false;
    const double slopeOut = exteriorSlopeMedian(baseTin, dcel, line, boundary, q, valid);
    if (!valid || std::abs(slopeOut) <= 1e-8)
    {
      continue;
    }

    SegmentIndex ringIndex;
    std::vector<std::pair<Point, Point>> ringPairs;
    ringPairs.reserve(boundary.size());
    for (const Segment &seg : boundary)
    {
      ringPairs.push_back({seg.a, seg.b});
    }
    ringIndex.build(ringPairs);
    std::vector<std::pair<std::size_t, double>> members;
    double radiusM = 0.0;
    for (std::size_t i = static_cast<std::size_t>(originalNodeCount); i < input.nodes.size(); ++i)
    {
      const Point p = input.nodes[i];
      if (!boundaryContainsPoint(boundary, static_cast<double>(p.x), static_cast<double>(p.y)))
      {
        continue;
      }
      const double d = ringDistanceM(ringIndex, q, p);
      members.push_back({i, d});
      radiusM = std::max(radiusM, d);
    }
    if (members.empty() || radiusM <= 1e-6)
    {
      continue;
    }

    ++out.pockets;
    const double slopeIn = -slopeOut;
    for (const auto &[nodeIndex, distM] : members)
    {
      if (out.guided[nodeIndex])
      {
        continue;
      }
      const double shaped = distM * (1.0 - 0.5 * distM / radiusM);
      out.targetDepth[nodeIndex] = std::max(0.0, line.level + slopeIn * shaped);
      out.guided[nodeIndex] = true;
      ++out.nodes;
    }
  }
  return out;
}

} // namespace leadline
