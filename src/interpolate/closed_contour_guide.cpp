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

struct RingScan
{
  const TinField *baseTin = nullptr;
  const Dcel *dcel = nullptr;
  const ContourLine *line = nullptr;
  const std::vector<Segment> *boundary = nullptr;
  const Quantizer *q = nullptr;
};

struct SlopeVote
{
  std::vector<double> slopes;
  int negative = 0;
  int positive = 0;
};

struct RingMembers
{
  std::vector<std::pair<std::size_t, double>> items;
  double radiusM = 0.0;
};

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
  auto inside = [&boundary](Point p)
  { return boundaryContainsPoint(boundary, static_cast<double>(p.x), static_cast<double>(p.y)); };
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

std::optional<std::array<double, 4>> outwardNormal(const std::vector<Segment> &boundary, const Segment &seg)
{
  const double ax = static_cast<double>(seg.a.x), ay = static_cast<double>(seg.a.y);
  const double bx = static_cast<double>(seg.b.x), by = static_cast<double>(seg.b.y);
  const double dx = bx - ax, dy = by - ay;
  const double len = std::hypot(dx, dy);
  if (len <= 1e-9)
  {
    return std::nullopt;
  }
  const double mx = 0.5 * (ax + bx), my = 0.5 * (ay + by);
  const double nx = -dy / len, ny = dx / len;
  constexpr double sideEps = 0.125;
  const bool plusInside = boundaryContainsPoint(boundary, mx + sideEps * nx, my + sideEps * ny);
  const bool minusInside = boundaryContainsPoint(boundary, mx - sideEps * nx, my - sideEps * ny);
  if (plusInside == minusInside)
  {
    return std::nullopt;
  }
  const double outSign = plusInside ? -1.0 : 1.0;
  return std::array<double, 4>{mx, my, outSign * nx, outSign * ny};
}

std::optional<double> outwardSlope(const RingScan &scan, const Segment &seg, double sampleGrid)
{
  const std::optional<std::array<double, 4>> normal = outwardNormal(*scan.boundary, seg);
  if (!normal.has_value())
  {
    return std::nullopt;
  }
  const double sx = (*normal)[0] + sampleGrid * (*normal)[2];
  const double sy = (*normal)[1] + sampleGrid * (*normal)[3];
  if (boundaryContainsPoint(*scan.boundary, sx, sy))
  {
    return std::nullopt;
  }
  const Point sample{static_cast<std::int64_t>(std::llround(sx)), static_cast<std::int64_t>(std::llround(sy))};
  const std::optional<double> zOut = sampleDepth(*scan.baseTin, *scan.dcel, sample);
  if (!zOut.has_value())
  {
    return std::nullopt;
  }
  const double dz = *zOut - scan.line->level;
  if (std::abs(dz) <= 1e-6)
  {
    return std::nullopt;
  }
  const double distM = std::max(1.0, strip_detail::worldLen(*scan.q, sx - (*normal)[0], sy - (*normal)[1]));
  return dz / distM;
}

SlopeVote exteriorSlopeVote(const RingScan &scan)
{
  const double gridPerM = std::min(scan.q->scaleX(), scan.q->scaleY());
  const double sampleGrid = std::max(2.0, std::ceil(8.0 * std::max(1e-9, gridPerM)));
  SlopeVote vote;
  for (const Segment &seg : *scan.boundary)
  {
    const std::optional<double> slope = outwardSlope(scan, seg, sampleGrid);
    if (!slope.has_value())
    {
      continue;
    }
    vote.negative += *slope < 0.0 ? 1 : 0;
    vote.positive += *slope > 0.0 ? 1 : 0;
    vote.slopes.push_back(*slope);
  }
  return vote;
}

double exteriorSlopeMedian(const RingScan &scan, bool &valid)
{
  const SlopeVote vote = exteriorSlopeVote(scan);
  const std::size_t need = std::max<std::size_t>(3, scan.boundary->size() / 4);
  valid = vote.slopes.size() >= need && (vote.negative == 0 || vote.positive == 0);
  return valid ? medianOf(vote.slopes) : 0.0;
}

double ringDistanceM(const SegmentIndex &index, const Quantizer &q, Point p)
{
  std::array<double, 2> near{};
  if (!index.nearest({static_cast<double>(p.x), static_cast<double>(p.y)}, near))
  {
    return 0.0;
  }
  return strip_detail::worldLen(q, static_cast<double>(p.x) - near[0], static_cast<double>(p.y) - near[1]);
}

SegmentIndex buildRingIndex(const std::vector<Segment> &boundary)
{
  std::vector<std::pair<Point, Point>> pairs;
  pairs.reserve(boundary.size());
  for (const Segment &seg : boundary)
  {
    pairs.push_back({seg.a, seg.b});
  }
  SegmentIndex index;
  index.build(pairs);
  return index;
}

RingMembers freeRingMembers(const std::vector<Segment> &boundary, const Quantizer &q, const CdtInput &input,
                            int originalNodeCount)
{
  const SegmentIndex index = buildRingIndex(boundary);
  RingMembers out;
  for (std::size_t i = static_cast<std::size_t>(originalNodeCount); i < input.nodes.size(); ++i)
  {
    const Point p = input.nodes[i];
    if (boundaryContainsPoint(boundary, static_cast<double>(p.x), static_cast<double>(p.y)))
    {
      const double distM = ringDistanceM(index, q, p);
      out.items.push_back({i, distM});
      out.radiusM = std::max(out.radiusM, distM);
    }
  }
  return out;
}

void applyRingTargets(const ContourLine &line, double slopeOut, const RingMembers &members, ClosedContourGuidance &out)
{
  ++out.pockets;
  const double slopeIn = -slopeOut;
  for (const auto &[nodeIndex, distM] : members.items)
  {
    if (out.guided[nodeIndex])
    {
      continue;
    }
    const double shaped = distM * (1.0 - 0.5 * distM / members.radiusM);
    out.targetDepth[nodeIndex] = std::max(0.0, line.level + slopeIn * shaped);
    out.guided[nodeIndex] = true;
    ++out.nodes;
  }
}

bool guideOneRing(const RingScan &scan, const CdtInput &input, int originalNodeCount, ClosedContourGuidance &out)
{
  bool valid = false;
  const double slopeOut = exteriorSlopeMedian(scan, valid);
  if (!valid || std::abs(slopeOut) <= 1e-8)
  {
    return false;
  }
  const RingMembers members = freeRingMembers(*scan.boundary, *scan.q, input, originalNodeCount);
  if (members.items.empty() || members.radiusM <= 1e-6)
  {
    return false;
  }
  applyRingTargets(*scan.line, slopeOut, members, out);
  return true;
}

} // namespace

ClosedContourGuidance detectClosedContourGuidance(const TinField &baseTin, const SparseChart &chart, const Quantizer &q,
                                                  const CdtInput &input, int originalNodeCount)
{
  ClosedContourGuidance out{std::vector<bool>(input.nodes.size(), false), std::vector<double>(input.nodes.size(), 0.0),
                            0, 0};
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
    const RingScan scan{&baseTin, &dcel, &line, &boundary, &q};
    guideOneRing(scan, input, originalNodeCount, out);
  }
  return out;
}

} // namespace leadline
