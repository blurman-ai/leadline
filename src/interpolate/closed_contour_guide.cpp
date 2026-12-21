#include "interpolate/closed_contour_guide.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <optional>
#include <utility>
#include <vector>

#include "cdt_input.h"
#include "chart_ops.h"
#include "dcel.h"
#include "geomorph/contour_graph.h"
#include "geomorph/segment_index.h"
#include "interpolate/sample.h"
#include "interpolate/strip_common.h"
#include "quantizer.h"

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

struct InteriorEvidenceCount
{
  int soundings = 0;
  int contourVertices = 0;
};

InteriorEvidenceCount countInteriorEvidence(const ContourGraph &graph, std::size_t lineIndex, const SparseChart &chart,
                                            const std::vector<Segment> &boundary)
{
  InteriorEvidenceCount out;
  auto inside = [&boundary](Point p)
  { return boundaryContainsPoint(boundary, static_cast<double>(p.x), static_cast<double>(p.y)); };
  for (const Sounding &s : chart.soundings)
  {
    out.soundings += inside(s.pos) ? 1 : 0;
  }
  for (std::size_t k = 0; k < graph.lines.size(); ++k)
  {
    if (k == lineIndex)
    {
      continue;
    }
    for (const Point &p : graph.lines[k].pts)
    {
      out.contourVertices += inside(p) ? 1 : 0;
    }
  }
  return out;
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

// #227: flat plateau targets -- every free node inside an empty ring pulled to the ring level.
void applyFlatRingTargets(const ContourLine &line, const RingMembers &members, ClosedContourGuidance &out)
{
  ++out.pockets;
  for (const auto &[nodeIndex, distM] : members.items)
  {
    if (out.guided[nodeIndex])
    {
      continue;
    }
    out.targetDepth[nodeIndex] = line.level;
    out.pocketLevel[nodeIndex] = line.level;
    out.guided[nodeIndex] = true;
    ++out.nodes;
  }
}

void applyRingTargets(const ContourLine &line, double slopeOut, const RingMembers &members, ClosedContourGuidance &out)
{
  ++out.pockets;
  for (const auto &[nodeIndex, distM] : members.items)
  {
    if (out.guided[nodeIndex])
    {
      continue;
    }
    out.targetDepth[nodeIndex] = closedContourContinuationDepth(line.level, slopeOut, distM, members.radiusM);
    out.pocketLevel[nodeIndex] = line.level;
    out.guided[nodeIndex] = true;
    ++out.nodes;
  }
}

struct RingEvalInput
{
  const RingScan *scan = nullptr;
  const ContourGraph *graph = nullptr;
  std::size_t lineIndex = 0;
  const SparseChart *chart = nullptr;
  const CdtInput *input = nullptr;
  int originalNodeCount = 0;
  bool flatInterior = false; // #227: accept slope-inconsistent empty rings too, flat-at-level targets
};

ClosedContourRingDiagnostic ringLocation(const ContourLine &line, std::size_t lineIndex, const Quantizer &q)
{
  ClosedContourRingDiagnostic out;
  out.level = line.level;
  out.lineIndex = static_cast<int>(lineIndex);
  out.vertices = static_cast<int>(line.pts.size());
  for (const Point &p : line.pts)
  {
    out.centroidX += p.x / static_cast<std::int64_t>(line.pts.size());
    out.centroidY += p.y / static_cast<std::int64_t>(line.pts.size());
  }
  out.centroidWorldX = q.toWorldX(out.centroidX);
  out.centroidWorldY = q.toWorldY(out.centroidY);
  return out;
}

void fillSlopeDiagnostic(const RingScan &scan, ClosedContourRingDiagnostic &diag)
{
  const SlopeVote vote = exteriorSlopeVote(scan);
  diag.slopeSamples = static_cast<int>(vote.slopes.size());
  diag.slopeSamplesNeeded = static_cast<int>(std::max<std::size_t>(3, scan.boundary->size() / 4));
  diag.negativeSlopes = vote.negative;
  diag.positiveSlopes = vote.positive;
  diag.medianExteriorSlope = vote.slopes.empty() ? 0.0 : medianOf(vote.slopes);
}

ClosedContourReject classifyRing(const RingScan &scan, ClosedContourRingDiagnostic &diag)
{
  if (scan.line->pts.size() < 6)
  {
    return ClosedContourReject::TooShort;
  }
  if (diag.interiorSoundings > 0 || diag.interiorContourVertices > 0)
  {
    return ClosedContourReject::InteriorEvidence;
  }
  fillSlopeDiagnostic(scan, diag);
  if (diag.slopeSamples < diag.slopeSamplesNeeded)
  {
    return ClosedContourReject::InsufficientSlopeSamples;
  }
  if (diag.negativeSlopes > 0 && diag.positiveSlopes > 0)
  {
    return ClosedContourReject::MixedSlopeSign;
  }
  return std::abs(diag.medianExteriorSlope) <= 1e-8 ? ClosedContourReject::ZeroSlope : ClosedContourReject::None;
}

// #227 flatInterior: a flat plateau target needs no exterior-slope consistency, so the slope-vote
// rejections stop gating; interior chart evidence and degenerate rings still reject.
bool ringAccepted(const RingEvalInput &ctx, ClosedContourReject reject)
{
  const bool slopeVoteOnly = reject == ClosedContourReject::MixedSlopeSign ||
                             reject == ClosedContourReject::ZeroSlope ||
                             reject == ClosedContourReject::InsufficientSlopeSamples;
  return reject == ClosedContourReject::None || (ctx.flatInterior && slopeVoteOnly);
}

// A ring without free nodes inside or with a degenerate radius cannot be guided.
ClosedContourReject finishReject(ClosedContourReject reject, const RingMembers &members)
{
  if (reject != ClosedContourReject::None)
  {
    return reject;
  }
  if (members.items.empty())
  {
    return ClosedContourReject::NoFreeNodes;
  }
  return members.radiusM <= 1e-6 ? ClosedContourReject::DegenerateRadius : ClosedContourReject::None;
}

void applyRingGuide(const RingEvalInput &ctx, const ClosedContourRingDiagnostic &diag, const RingMembers &members,
                    ClosedContourGuidance &guidance)
{
  if (ctx.flatInterior && diag.reject != ClosedContourReject::None)
  {
    applyFlatRingTargets(*ctx.scan->line, members, guidance); // accepted by ringAccepted: slope-vote only
    return;
  }
  applyRingTargets(*ctx.scan->line, diag.medianExteriorSlope, members, guidance);
}

bool guideOneRing(const RingEvalInput &ctx, ClosedContourDiagnostics &out)
{
  const RingScan &scan = *ctx.scan;
  ClosedContourRingDiagnostic diag = ringLocation(*scan.line, ctx.lineIndex, *scan.q);
  const InteriorEvidenceCount evidence = countInteriorEvidence(*ctx.graph, ctx.lineIndex, *ctx.chart, *scan.boundary);
  diag.interiorSoundings = evidence.soundings;
  diag.interiorContourVertices = evidence.contourVertices;
  diag.reject = classifyRing(scan, diag);
  const RingMembers members = freeRingMembers(*scan.boundary, *scan.q, *ctx.input, ctx.originalNodeCount);
  diag.freeNodesInside = static_cast<int>(members.items.size());
  diag.reject = finishReject(diag.reject, members);
  if (!ringAccepted(ctx, diag.reject))
  {
    out.rings.push_back(diag);
    return false;
  }
  const int guidedBefore = out.guidance.nodes;
  applyRingGuide(ctx, diag, members, out.guidance);
  diag.guidedNodes = out.guidance.nodes - guidedBefore;
  out.rings.push_back(diag);
  return true;
}

} // namespace

double closedContourContinuationDepth(double level, double slopeOut, double distanceInM, double radiusM)
{
  const double shaped = radiusM > 1e-6 ? distanceInM * (1.0 - 0.5 * distanceInM / radiusM) : distanceInM;
  return std::max(0.0, level - slopeOut * shaped);
}

const char *closedContourRejectName(ClosedContourReject reason)
{
  switch (reason)
  {
  case ClosedContourReject::None:
    return "accepted";
  case ClosedContourReject::TooShort:
    return "too_short";
  case ClosedContourReject::InteriorEvidence:
    return "interior_evidence";
  case ClosedContourReject::InsufficientSlopeSamples:
    return "insufficient_slope_samples";
  case ClosedContourReject::MixedSlopeSign:
    return "mixed_slope_sign";
  case ClosedContourReject::ZeroSlope:
    return "zero_slope";
  case ClosedContourReject::NoFreeNodes:
    return "no_free_nodes_inside";
  case ClosedContourReject::DegenerateRadius:
    return "degenerate_radius";
  }
  return "unknown";
}

ClosedContourDiagnostics diagnoseClosedContourGuidance(const ClosedContourScan &in)
{
  ClosedContourDiagnostics out;
  out.guidance = ClosedContourGuidance{std::vector<bool>(in.input->nodes.size(), false),
                                       std::vector<double>(in.input->nodes.size(), 0.0),
                                       std::vector<double>(in.input->nodes.size(), 0.0), 0, 0};
  const ContourGraph graph = buildContourGraph(*in.chart);
  const Dcel dcel = buildDcel(in.baseTin->ct);
  for (std::size_t lineIndex = 0; lineIndex < graph.lines.size(); ++lineIndex)
  {
    const ContourLine &line = graph.lines[lineIndex];
    if (!line.closed)
    {
      continue;
    }
    const std::vector<Segment> boundary = ringBoundary(line);
    const RingScan scan{in.baseTin, &dcel, &line, &boundary, in.q};
    guideOneRing(RingEvalInput{&scan, &graph, lineIndex, in.chart, in.input, in.originalNodeCount, in.flatInterior},
                 out);
  }
  return out;
}

ClosedContourGuidance detectClosedContourGuidance(const ClosedContourScan &scan)
{
  return diagnoseClosedContourGuidance(scan).guidance;
}

} // namespace leadline
