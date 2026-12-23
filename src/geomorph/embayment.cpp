#include "geomorph/embayment.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <map>
#include <numeric>
#include <ostream>
#include <utility>
#include <vector>

#include "chart_quantizer.h"
#include "contour_generalize.h"
#include "land_mask.h"
#include "predicates.h"

namespace leadline
{

namespace
{

using Key = std::array<std::int64_t, 4>;

struct EdgeRef
{
  CompartmentBoundarySource source = CompartmentBoundarySource::Coastline;
  int object = -1;
  int edge = -1;
  bool reversed = false;
  Point a;
  Point b;
};

struct FeatureLine
{
  std::vector<Point> pts;
  std::vector<EdgeRef> refs;
  double level = 0.0;
  bool closed = false;
};

struct Frame
{
  double x0 = std::numeric_limits<double>::max();
  double y0 = std::numeric_limits<double>::max();
  double x1 = std::numeric_limits<double>::lowest();
  double y1 = std::numeric_limits<double>::lowest();
};

struct GridBox
{
  std::int64_t x0 = 0;
  std::int64_t y0 = 0;
  std::int64_t x1 = 0;
  std::int64_t y1 = 0;
};

struct IndentStats
{
  double width = 0.0;
  double depth = 0.0;
  double opposite = 0.0;
  int head = -1;
};

struct HeadlandCluster
{
  int begin = -1;
  int end = -1;
};

struct CoastCand
{
  int chain = -1;
  int start = -1;
  int end = -1;
  int head = -1;
  double width = 0.0;
  double depth = 0.0;
  double area = 0.0;
  double score = 0.0;
  double confidence = 0.0;
  bool certain = false;
  std::vector<Point> ring;
  std::vector<EdgeRef> refs;
};

struct CorridorStats
{
  double width = 0.0;
  double length = 0.0;
  double elongation = 0.0;
  double separation = 0.0;
  double confidence = 0.0;
  bool reverseSecond = false;
};

struct DetectionContext
{
  const SparseChart *chart = nullptr;
  const Quantizer *q = nullptr;
  double spacing = 0.0;
  const std::vector<Segment> *obstacles = nullptr;
  const WaterCompartmentParams *params = nullptr;
  const LandQuery *land = nullptr;
};

Key endpointKey(Point a, Point b)
{
  if (b.x < a.x || (b.x == a.x && b.y < a.y))
  {
    std::swap(a, b);
  }
  return {a.x, a.y, b.x, b.y};
}

double worldDist(const Quantizer &q, Point a, Point b)
{
  const double dx = static_cast<double>(b.x - a.x) / q.scaleX();
  const double dy = static_cast<double>(b.y - a.y) / q.scaleY();
  return std::hypot(dx, dy);
}

std::pair<double, double> worldDelta(const Quantizer &q, Point a, Point b)
{
  return {static_cast<double>(b.x - a.x) / q.scaleX(), static_cast<double>(b.y - a.y) / q.scaleY()};
}

double medianOf(std::vector<double> values)
{
  if (values.empty())
  {
    return 0.0;
  }
  std::sort(values.begin(), values.end());
  const std::size_t mid = values.size() / 2;
  return values.size() % 2 ? values[mid] : 0.5 * (values[mid - 1] + values[mid]);
}

__int128 shoelace2(const std::vector<Point> &ring)
{
  __int128 sum = 0;
  for (std::size_t i = 0; i < ring.size(); ++i)
  {
    const Point &a = ring[i];
    const Point &b = ring[(i + 1) % ring.size()];
    sum += static_cast<__int128>(a.x) * b.y - static_cast<__int128>(b.x) * a.y;
  }
  return sum;
}

double ringAreaM2(const Quantizer &q, const std::vector<Point> &ring)
{
  const __int128 s = shoelace2(ring);
  const double twice = static_cast<double>(s < 0 ? -s : s);
  return 0.5 * twice / (q.scaleX() * q.scaleY());
}

bool onSegmentExact(Point a, Point b, Point p)
{
  return orient2d(a, b, p) == 0 && std::min(a.x, b.x) <= p.x && p.x <= std::max(a.x, b.x) &&
         std::min(a.y, b.y) <= p.y && p.y <= std::max(a.y, b.y);
}

bool oppositeSides(int a, int b) { return (a > 0 && b < 0) || (a < 0 && b > 0); }

bool segmentsIntersectClosed(Point a, Point b, Point c, Point d)
{
  const int o1 = orient2d(a, b, c);
  const int o2 = orient2d(a, b, d);
  const int o3 = orient2d(c, d, a);
  const int o4 = orient2d(c, d, b);
  if (oppositeSides(o1, o2) && oppositeSides(o3, o4))
  {
    return true;
  }
  return (o1 == 0 && onSegmentExact(a, b, c)) || (o2 == 0 && onSegmentExact(a, b, d)) ||
         (o3 == 0 && onSegmentExact(c, d, a)) || (o4 == 0 && onSegmentExact(c, d, b));
}

bool pointOnRing(const std::vector<Point> &ring, Point p)
{
  for (std::size_t i = 0; i < ring.size(); ++i)
  {
    if (onSegmentExact(ring[i], ring[(i + 1) % ring.size()], p))
    {
      return true;
    }
  }
  return false;
}

GridBox boxOf(Point a, Point b);
bool boxesOverlap(const GridBox &a, const GridBox &b);

bool adjacentEdgesSimple(Point a, Point b, Point c, Point d)
{
  const Point shared = b == c ? b : a == d ? a : Point{std::numeric_limits<std::int64_t>::min(), 0};
  if (shared.x == std::numeric_limits<std::int64_t>::min())
  {
    return false;
  }
  if (!segmentsIntersectClosed(a, b, c, d))
  {
    return true;
  }
  const auto firstTouchesSecond = [&](Point p) { return p != shared && onSegmentExact(c, d, p); };
  const auto secondTouchesFirst = [&](Point p) { return p != shared && onSegmentExact(a, b, p); };
  return !firstTouchesSecond(a) && !firstTouchesSecond(b) && !secondTouchesFirst(c) && !secondTouchesFirst(d) &&
         !segProperlyCross(a, b, c, d);
}

bool ringEdgesCompatible(Point a, Point b, Point c, Point d, bool adjacent)
{
  if (!boxesOverlap(boxOf(a, b), boxOf(c, d)))
  {
    return true;
  }
  return adjacent ? adjacentEdgesSimple(a, b, c, d) : !segmentsIntersectClosed(a, b, c, d);
}

// Exact conservative simplicity test for a ring without a duplicated closing point. Any contact
// between non-consecutive edges, repeated vertices, zero-length edges or overlap of consecutive
// edges makes the ring invalid; consecutive edges may share only their ring vertex.
bool simpleRing(const std::vector<Point> &ring)
{
  const std::size_t n = ring.size();
  if (n < 3)
  {
    return false;
  }
  for (std::size_t i = 0; i < n; ++i)
  {
    const Point a = ring[i];
    const Point b = ring[(i + 1) % n];
    if (a == b)
    {
      return false;
    }
    for (std::size_t j = i + 1; j < n; ++j)
    {
      const bool adjacent = i + 1 == j || (i == 0 && j + 1 == n);
      if (!ringEdgesCompatible(a, b, ring[j], ring[(j + 1) % n], adjacent))
      {
        return false;
      }
    }
  }
  return true;
}

// Nonzero winding rule in exact integer orientation signs. Boundary is outside for this use.
int pointInRing(const std::vector<Point> &ring, Point p)
{
  if (pointOnRing(ring, p))
  {
    return 0;
  }
  int winding = 0;
  for (std::size_t i = 0; i < ring.size(); ++i)
  {
    const Point a = ring[i];
    const Point b = ring[(i + 1) % ring.size()];
    if (a.y <= p.y && b.y > p.y && orient2d(a, b, p) > 0)
    {
      ++winding;
    }
    else if (a.y > p.y && b.y <= p.y && orient2d(a, b, p) < 0)
    {
      --winding;
    }
  }
  return winding;
}

std::vector<FeatureLine> linesFromSegments(const std::vector<Segment> &segs, const std::vector<EdgeRef> &refs,
                                           double level)
{
  std::map<Key, EdgeRef> byEnds;
  for (std::size_t i = 0; i < segs.size(); ++i)
  {
    byEnds.emplace(endpointKey(segs[i].a, segs[i].b), refs[i]);
  }
  std::vector<FeatureLine> out;
  for (const std::vector<Point> &pts : stitchSegments(segs))
  {
    FeatureLine line;
    line.pts = pts;
    line.level = level;
    line.closed = pts.size() > 2 && pts.front() == pts.back();
    for (std::size_t k = 0; k + 1 < pts.size(); ++k)
    {
      const auto it = byEnds.find(endpointKey(pts[k], pts[k + 1]));
      if (it == byEnds.end())
      {
        continue;
      }
      EdgeRef ref = it->second;
      ref.reversed = !(pts[k] == ref.a);
      line.refs.push_back(ref);
    }
    out.push_back(std::move(line));
  }
  return out;
}

CompartmentBoundarySource wallSource(WallType type)
{
  return type == WallType::Quay ? CompartmentBoundarySource::QuayWall : CompartmentBoundarySource::Coastline;
}

std::vector<FeatureLine> collectWallLines(const SparseChart &chart)
{
  std::vector<Segment> segs;
  std::vector<EdgeRef> refs;
  for (std::size_t w = 0; w < chart.walls.size(); ++w)
  {
    const Wall &wall = chart.walls[w];
    for (std::size_t e = 0; e + 1 < wall.line.size(); ++e)
    {
      const Point a = wall.line[e];
      const Point b = wall.line[e + 1];
      segs.push_back({a, b});
      refs.push_back({wallSource(wall.type), static_cast<int>(w), static_cast<int>(e), false, a, b});
    }
  }
  return linesFromSegments(segs, refs, 0.0);
}

std::vector<FeatureLine> collectContourLines(const SparseChart &chart)
{
  std::vector<FeatureLine> out;
  for (std::size_t c = 0; c < chart.contours.size(); ++c)
  {
    std::vector<EdgeRef> refs;
    const Contour &contour = chart.contours[c];
    for (std::size_t e = 0; e < contour.segments.size(); ++e)
    {
      const Segment &s = contour.segments[e];
      refs.push_back({CompartmentBoundarySource::Contour, static_cast<int>(c), static_cast<int>(e), false, s.a, s.b});
    }
    std::vector<FeatureLine> lines = linesFromSegments(contour.segments, refs, contour.level);
    out.insert(out.end(), lines.begin(), lines.end());
  }
  return out;
}

FeatureLine reversedLine(const FeatureLine &line)
{
  FeatureLine out = line;
  std::reverse(out.pts.begin(), out.pts.end());
  std::reverse(out.refs.begin(), out.refs.end());
  for (EdgeRef &ref : out.refs)
  {
    ref.reversed = !ref.reversed;
  }
  return out;
}

std::vector<Segment> collectObstacles(const SparseChart &chart)
{
  std::vector<Segment> out;
  for (const Wall &wall : chart.walls)
  {
    for (std::size_t i = 0; i + 1 < wall.line.size(); ++i)
    {
      out.push_back({wall.line[i], wall.line[i + 1]});
    }
  }
  for (const LandArea &land : chart.land)
  {
    out.insert(out.end(), land.boundary.begin(), land.boundary.end());
  }
  return out;
}

bool touchesClosureEndpoint(const Segment &s, Point a, Point b) { return s.a == a || s.b == a || s.a == b || s.b == b; }

GridBox boxOf(Point a, Point b)
{
  return {std::min(a.x, b.x), std::min(a.y, b.y), std::max(a.x, b.x), std::max(a.y, b.y)};
}

GridBox boxOfRing(const std::vector<Point> &ring)
{
  GridBox box{ring.front().x, ring.front().y, ring.front().x, ring.front().y};
  for (const Point &p : ring)
  {
    box.x0 = std::min(box.x0, p.x), box.y0 = std::min(box.y0, p.y);
    box.x1 = std::max(box.x1, p.x), box.y1 = std::max(box.y1, p.y);
  }
  return box;
}

bool boxesOverlap(const GridBox &a, const GridBox &b)
{
  return a.x0 <= b.x1 && b.x0 <= a.x1 && a.y0 <= b.y1 && b.y0 <= a.y1;
}

bool inBox(const GridBox &box, Point p) { return box.x0 <= p.x && p.x <= box.x1 && box.y0 <= p.y && p.y <= box.y1; }

// Conservative exact contact invariant: after the hard segments incident to the closure endpoints
// are excluded, the closure may not touch any hard boundary at all. This rejects every proper or
// vertex crossing; it can also reject a tangent closure, which is a documented false-negative class.
bool closureClear(Point a, Point b, const std::vector<Segment> &obstacles)
{
  const GridBox closureBox = boxOf(a, b);
  for (const Segment &s : obstacles)
  {
    if (!boxesOverlap(closureBox, boxOf(s.a, s.b)) || touchesClosureEndpoint(s, a, b))
    {
      continue;
    }
    if (segmentsIntersectClosed(a, b, s.a, s.b))
    {
      return false;
    }
  }
  return true;
}

double measureSpacingM(const SparseChart &chart, const Quantizer &q)
{
  std::vector<double> lengths;
  for (const Wall &wall : chart.walls)
  {
    for (std::size_t i = 0; i + 1 < wall.line.size(); ++i)
    {
      lengths.push_back(worldDist(q, wall.line[i], wall.line[i + 1]));
    }
  }
  for (const Contour &contour : chart.contours)
  {
    for (const Segment &s : contour.segments)
    {
      lengths.push_back(worldDist(q, s.a, s.b));
    }
  }
  return medianOf(std::move(lengths));
}

std::vector<double> cumulativeLengths(const FeatureLine &line, const Quantizer &q)
{
  std::vector<double> arc(line.pts.size(), 0.0);
  for (std::size_t i = 1; i < line.pts.size(); ++i)
  {
    arc[i] = arc[i - 1] + worldDist(q, line.pts[i - 1], line.pts[i]);
  }
  return arc;
}

double polylineLength(const FeatureLine &line, const Quantizer &q)
{
  const std::vector<double> arc = cumulativeLengths(line, q);
  return arc.empty() ? 0.0 : arc.back();
}

bool nearWaterEvidence(const SparseChart &chart, const Quantizer &q, Point p, double radiusM)
{
  for (const Sounding &s : chart.soundings)
  {
    if (s.depth > 0.0 && worldDist(q, p, s.pos) <= radiusM)
    {
      return true;
    }
  }
  for (const Contour &c : chart.contours)
  {
    for (const Segment &seg : c.segments)
    {
      if (c.level > 0.0 && (worldDist(q, p, seg.a) <= radiusM || worldDist(q, p, seg.b) <= radiusM))
      {
        return true;
      }
    }
  }
  return false;
}

int probeSide(const DetectionContext &ctx, Point base, double nx, double ny, double offsetM)
{
  const double wx = ctx.q->toWorldX(base.x) + nx * offsetM;
  const double wy = ctx.q->toWorldY(base.y) + ny * offsetM;
  const Point probe = ctx.q->toGrid(wx, wy);
  if (!ctx.chart->land.empty())
  {
    return ctx.land->contains(probe) ? -1 : 1;
  }
  return nearWaterEvidence(*ctx.chart, *ctx.q, probe, offsetM * 1.5) ? 1 : 0;
}

struct SideInference
{
  int score = 0;
  int samples = 0;
  bool waterLeft = false;
  bool certain = false;
};

struct CoastChainWork
{
  FeatureLine line;
  int chain = -1;
  SideInference side;
  std::vector<HeadlandCluster> headlands;
};

SideInference inferWaterSide(const DetectionContext &ctx, const FeatureLine &line)
{
  SideInference out;
  const int n = static_cast<int>(line.pts.size());
  const int step = std::max(1, (n - 2) / 7);
  for (int k = 0; k + 1 < n; k += step)
  {
    const auto [dx, dy] =
        worldDelta(*ctx.q, line.pts[static_cast<std::size_t>(k)], line.pts[static_cast<std::size_t>(k + 1)]);
    const double len = std::hypot(dx, dy);
    if (len <= 0.0)
    {
      continue;
    }
    const Point mid{(line.pts[static_cast<std::size_t>(k)].x + line.pts[static_cast<std::size_t>(k + 1)].x) / 2,
                    (line.pts[static_cast<std::size_t>(k)].y + line.pts[static_cast<std::size_t>(k + 1)].y) / 2};
    const int left = probeSide(ctx, mid, -dy / len, dx / len, ctx.spacing);
    const int right = probeSide(ctx, mid, dy / len, -dx / len, ctx.spacing);
    out.score += left - right;
    ++out.samples;
  }
  out.waterLeft = out.score > 0;
  out.certain = out.samples > 0 && std::abs(out.score) * 2 >= out.samples;
  return out;
}

std::vector<double> turnAngles(const DetectionContext &ctx, const FeatureLine &line, const std::vector<double> &arc,
                               double windowM)
{
  std::vector<double> turns(line.pts.size(), 0.0);
  for (std::size_t i = 1; i + 1 < line.pts.size(); ++i)
  {
    std::size_t back = i;
    while (back > 0 && arc[i] - arc[back] < windowM)
    {
      --back;
    }
    std::size_t fwd = i;
    while (fwd + 1 < line.pts.size() && arc[fwd] - arc[i] < windowM)
    {
      ++fwd;
    }
    const auto [ax, ay] = worldDelta(*ctx.q, line.pts[back], line.pts[i]);
    const auto [bx, by] = worldDelta(*ctx.q, line.pts[i], line.pts[fwd]);
    turns[i] = std::atan2(ax * by - ay * bx, ax * bx + ay * by) * 180.0 / 3.14159265358979323846;
  }
  return turns;
}

// Smoothing spreads one headland turn over neighbouring vertices. Keep the whole negative-turn
// cluster; when two clusters are paired, the mouth ends are the cluster edges that face each other.
std::vector<HeadlandCluster> findHeadlandClusters(const std::vector<double> &turns, double minTurnDeg)
{
  std::vector<HeadlandCluster> out;
  for (std::size_t i = 1; i + 1 < turns.size(); ++i)
  {
    if (turns[i] > -minTurnDeg)
    {
      continue;
    }
    std::size_t end = i;
    while (end + 1 < turns.size() && turns[end + 1] <= -minTurnDeg)
    {
      ++end;
    }
    out.push_back({static_cast<int>(i), static_cast<int>(end)});
    i = end;
  }
  return out;
}

IndentStats measureIndent(const FeatureLine &line, const Quantizer &q, int start, int end)
{
  IndentStats st;
  const Point a = line.pts[static_cast<std::size_t>(start)];
  const Point b = line.pts[static_cast<std::size_t>(end)];
  const auto [ux, uy] = worldDelta(q, a, b);
  st.width = std::hypot(ux, uy);
  if (st.width <= 0.0)
  {
    return st;
  }
  double mostNegative = 0.0;
  for (int k = start + 1; k < end; ++k)
  {
    const auto [px, py] = worldDelta(q, a, line.pts[static_cast<std::size_t>(k)]);
    const double side = (ux * py - uy * px) / st.width;
    if (side < mostNegative)
    {
      mostNegative = side;
      st.head = k;
    }
    st.opposite = std::max(st.opposite, side);
  }
  st.depth = -mostNegative;
  return st;
}

bool intervalContains(const CoastCand &outer, const CoastCand &inner)
{
  return outer.chain == inner.chain && outer.start <= inner.start && inner.end <= outer.end &&
         (outer.start < inner.start || inner.end < outer.end);
}

double intervalOverlap(const CoastCand &a, const CoastCand &b)
{
  if (a.chain != b.chain)
  {
    return 0.0;
  }
  const int lo = std::max(a.start, b.start);
  const int hi = std::min(a.end, b.end);
  const int shortest = std::max(1, std::min(a.end - a.start, b.end - b.start));
  return hi <= lo ? 0.0 : static_cast<double>(hi - lo) / shortest;
}

bool keepNestedOrReject(const CoastCand &cand, const std::vector<CoastCand> &kept, const WaterCompartmentParams &params)
{
  for (const CoastCand &other : kept)
  {
    const double overlap = intervalOverlap(cand, other);
    if (overlap <= params.overlapSuppressFrac)
    {
      continue;
    }
    const bool nested = intervalContains(cand, other) || intervalContains(other, cand);
    const double ratio = std::max(cand.width, other.width) / std::max(1e-9, std::min(cand.width, other.width));
    if (!nested || ratio < params.nestedWidthRatio)
    {
      return false;
    }
  }
  return true;
}

std::vector<CoastCand> selectCoastCandidates(std::vector<CoastCand> candidates, const WaterCompartmentParams &params)
{
  std::sort(candidates.begin(), candidates.end(),
            [](const CoastCand &a, const CoastCand &b)
            {
              if (a.score != b.score)
              {
                return a.score > b.score;
              }
              return std::tie(a.chain, a.start, a.end) < std::tie(b.chain, b.start, b.end);
            });
  std::vector<CoastCand> kept;
  for (const CoastCand &cand : candidates)
  {
    if (keepNestedOrReject(cand, kept, params))
    {
      kept.push_back(cand);
    }
  }
  std::sort(kept.begin(), kept.end(), [](const CoastCand &a, const CoastCand &b)
            { return std::tie(a.chain, a.start, a.end) < std::tie(b.chain, b.start, b.end); });
  return kept;
}

bool indentationPasses(const DetectionContext &ctx, const IndentStats &st)
{
  const double minDepth =
      std::max(ctx.params->minIndentDepthLinks * ctx.spacing, ctx.params->minIndentDepthFrac * st.width);
  return st.head >= 0 && st.depth >= minDepth && st.opposite <= ctx.params->maxOppositeBulgeFrac * st.depth;
}

double coastConfidence(const IndentStats &st, bool certain)
{
  const double depthTerm = std::min(1.0, st.depth / std::max(1e-9, 0.35 * st.width));
  const double bulgeTerm = 1.0 - std::min(1.0, st.opposite / std::max(1e-9, st.depth));
  return std::min(1.0, 0.30 + (certain ? 0.25 : 0.08) + 0.25 * depthTerm + 0.20 * bulgeTerm);
}

void fillCoastGeometry(const FeatureLine &line, const IndentStats &st, CoastCand &out)
{
  out.head = st.head;
  out.width = st.width;
  out.depth = st.depth;
  out.ring.assign(line.pts.begin() + out.start, line.pts.begin() + out.end + 1);
  out.refs.assign(line.refs.begin() + out.start, line.refs.begin() + out.end);
}

bool evaluateCoastPair(const DetectionContext &ctx, const FeatureLine &line, CoastCand &out)
{
  if (out.end <= out.start + 1)
  {
    return false;
  }
  const IndentStats st = measureIndent(line, *ctx.q, out.start, out.end);
  if (!indentationPasses(ctx, st))
  {
    return false;
  }
  const Point a = line.pts[static_cast<std::size_t>(out.start)];
  const Point b = line.pts[static_cast<std::size_t>(out.end)];
  if (!closureClear(a, b, *ctx.obstacles))
  {
    return false;
  }
  fillCoastGeometry(line, st, out);
  if (shoelace2(out.ring) <= 0 || !simpleRing(out.ring))
  {
    return false;
  }
  out.area = ringAreaM2(*ctx.q, out.ring);
  out.score = out.area / std::max(1e-9, ctx.spacing * ctx.spacing);
  out.confidence = coastConfidence(st, out.certain);
  return true;
}

std::vector<CompartmentBoundarySegment> compressRefs(const std::vector<EdgeRef> &refs)
{
  std::vector<CompartmentBoundarySegment> out;
  for (const EdgeRef &ref : refs)
  {
    if (!out.empty() && out.back().source == ref.source && out.back().objectIndex == ref.object &&
        out.back().reversed == ref.reversed && ref.edge == out.back().edgeEnd + (ref.reversed ? -1 : 1))
    {
      out.back().edgeEnd = ref.edge;
      continue;
    }
    out.push_back({ref.source, ref.object, ref.edge, ref.edge, ref.reversed});
  }
  for (CompartmentBoundarySegment &seg : out)
  {
    if (seg.edgeBegin > seg.edgeEnd)
    {
      std::swap(seg.edgeBegin, seg.edgeEnd);
    }
  }
  return out;
}

int vertexIndexAt(const FeatureLine &line, int pointIndex)
{
  if (line.refs.empty())
  {
    return -1;
  }
  const std::size_t k = static_cast<std::size_t>(pointIndex);
  if (k < line.refs.size())
  {
    const EdgeRef &ref = line.refs[k];
    return ref.reversed ? ref.edge + 1 : ref.edge;
  }
  const EdgeRef &ref = line.refs.back();
  return ref.reversed ? ref.edge : ref.edge + 1;
}

CompartmentPoint featurePoint(const FeatureLine &line, int index, CompartmentPointRole role)
{
  const std::size_t k = static_cast<std::size_t>(index);
  const std::size_t r = std::min(k, line.refs.empty() ? std::size_t{0} : line.refs.size() - 1);
  CompartmentPoint out;
  out.pos = line.pts[k];
  if (!line.refs.empty())
  {
    out.source = line.refs[r].source;
    out.objectIndex = line.refs[r].object;
    out.vertexIndex = vertexIndexAt(line, index);
  }
  out.role = role;
  return out;
}

WaterCompartment compartmentFromCoast(const FeatureLine &line, const CoastCand &cand, int id, const Quantizer &q)
{
  WaterCompartment out;
  out.id = id;
  out.kind = WaterCompartmentKind::Embayment;
  out.mechanism = CompartmentMechanism::CoastlineBend;
  out.boundary = cand.ring;
  out.boundarySegments = compressRefs(cand.refs);
  out.boundarySegments.push_back({CompartmentBoundarySource::MouthClosure, -1, -1, -1, false});
  CompartmentPoint a = featurePoint(line, cand.start, CompartmentPointRole::MouthEnd);
  CompartmentPoint b = featurePoint(line, cand.end, CompartmentPointRole::MouthEnd);
  out.closures.push_back({a, b, true});
  out.basePoints = {a, b};
  out.headPoints = {featurePoint(line, cand.head, CompartmentPointRole::Head)};
  out.areaM2 = cand.area;
  out.widthM = cand.width;
  out.indentDepthM = cand.depth;
  const Point head = line.pts[static_cast<std::size_t>(cand.head)];
  const Point mid{(a.pos.x + b.pos.x) / 2, (a.pos.y + b.pos.y) / 2};
  out.lengthM = worldDist(q, mid, head);
  out.elongation = out.widthM > 0.0 ? out.lengthM / out.widthM : 0.0;
  out.confidence = cand.confidence;
  return out;
}

Frame evidenceFrame(const SparseChart &chart, const Quantizer &q)
{
  Frame f;
  const auto grow = [&](Point p)
  {
    f.x0 = std::min(f.x0, q.toWorldX(p.x)), f.x1 = std::max(f.x1, q.toWorldX(p.x));
    f.y0 = std::min(f.y0, q.toWorldY(p.y)), f.y1 = std::max(f.y1, q.toWorldY(p.y));
  };
  for (const Contour &c : chart.contours)
    for (const Segment &s : c.segments)
      grow(s.a), grow(s.b);
  for (const Sounding &s : chart.soundings)
    grow(s.pos);
  for (const Wall &w : chart.walls)
    for (const Point &p : w.line)
      grow(p);
  return f;
}

bool nearFrame(Point p, const Frame &f, const Quantizer &q, double marginM)
{
  const double x = q.toWorldX(p.x);
  const double y = q.toWorldY(p.y);
  return x - f.x0 <= marginM || f.x1 - x <= marginM || y - f.y0 <= marginM || f.y1 - y <= marginM;
}

double pointSegmentDist(const Quantizer &q, Point p, Point a, Point b)
{
  const double px = q.toWorldX(p.x), py = q.toWorldY(p.y);
  const double ax = q.toWorldX(a.x), ay = q.toWorldY(a.y);
  const auto [ux, uy] = worldDelta(q, a, b);
  const double len2 = ux * ux + uy * uy;
  if (len2 <= 0.0)
  {
    return std::hypot(px - ax, py - ay);
  }
  const double t = std::clamp(((px - ax) * ux + (py - ay) * uy) / len2, 0.0, 1.0);
  return std::hypot(px - (ax + t * ux), py - (ay + t * uy));
}

double nearestLineDist(const Quantizer &q, Point p, const FeatureLine &line)
{
  double best = std::numeric_limits<double>::max();
  for (std::size_t i = 0; i + 1 < line.pts.size(); ++i)
  {
    best = std::min(best, pointSegmentDist(q, p, line.pts[i], line.pts[i + 1]));
  }
  return best;
}

double medianSeparation(const Quantizer &q, const FeatureLine &a, const FeatureLine &b)
{
  std::vector<double> values;
  const int step = std::max(1, static_cast<int>(a.pts.size()) / 32);
  for (std::size_t i = 0; i < a.pts.size(); i += static_cast<std::size_t>(step))
  {
    values.push_back(nearestLineDist(q, a.pts[i], b));
  }
  return medianOf(std::move(values));
}

bool basicCorridorPair(const Quantizer &q, const FeatureLine &a, const FeatureLine &b, CorridorStats &st)
{
  if (a.closed || b.closed || a.level != b.level || a.pts.size() < 2 || b.pts.size() < 2)
  {
    return false;
  }
  const double same = worldDist(q, a.pts.front(), b.pts.front()) + worldDist(q, a.pts.back(), b.pts.back());
  const double cross = worldDist(q, a.pts.front(), b.pts.back()) + worldDist(q, a.pts.back(), b.pts.front());
  st.reverseSecond = cross < same;
  const Point bs = st.reverseSecond ? b.pts.back() : b.pts.front();
  const Point be = st.reverseSecond ? b.pts.front() : b.pts.back();
  st.width = 0.5 * (worldDist(q, a.pts.front(), bs) + worldDist(q, a.pts.back(), be));
  st.length = std::min(polylineLength(a, q), polylineLength(b, q));
  st.elongation = st.width > 0.0 ? st.length / st.width : 0.0;
  return st.width > 0.0 && st.length > 0.0;
}

bool corridorScalePasses(const CorridorStats &st, double spacing, const WaterCompartmentParams &params)
{
  return st.length >= params.minCorridorLengthLinks * spacing && st.elongation >= params.minPocketElongation;
}

bool corridorSeparationPasses(const Quantizer &q, const FeatureLine &a, const FeatureLine &b, CorridorStats &st)
{
  st.separation = medianSeparation(q, a, b);
  return st.separation >= 0.5 * st.width && st.separation <= 1.5 * st.width;
}

Point orientedStart(const FeatureLine &line, bool reversed) { return reversed ? line.pts.back() : line.pts.front(); }

Point orientedEnd(const FeatureLine &line, bool reversed) { return reversed ? line.pts.front() : line.pts.back(); }

bool corridorFramePasses(const DetectionContext &ctx, const Frame &frame, const FeatureLine &a, const FeatureLine &b,
                         const CorridorStats &st)
{
  const Point bs = orientedStart(b, st.reverseSecond);
  const Point be = orientedEnd(b, st.reverseSecond);
  return !nearFrame(a.pts.front(), frame, *ctx.q, ctx.spacing) &&
         !nearFrame(a.pts.back(), frame, *ctx.q, ctx.spacing) && !nearFrame(bs, frame, *ctx.q, ctx.spacing) &&
         !nearFrame(be, frame, *ctx.q, ctx.spacing);
}

double corridorConfidence(const CorridorStats &st, const WaterCompartmentParams &params)
{
  const double elongTerm = std::min(1.0, st.elongation / std::max(1e-9, 2.0 * params.minCorridorElongation));
  const double sepTerm = 1.0 - std::min(1.0, std::abs(st.separation - st.width) / st.width);
  return std::min(1.0, 0.35 + 0.35 * elongTerm + 0.30 * sepTerm);
}

bool corridorStats(const DetectionContext &ctx, const Frame &frame, const FeatureLine &a, const FeatureLine &b,
                   CorridorStats &st)
{
  if (!basicCorridorPair(*ctx.q, a, b, st) || !corridorScalePasses(st, ctx.spacing, *ctx.params))
  {
    return false;
  }
  if (!corridorSeparationPasses(*ctx.q, a, b, st) || !corridorFramePasses(ctx, frame, a, b, st))
  {
    return false;
  }
  st.confidence = corridorConfidence(st, *ctx.params);
  return true;
}

std::vector<Point> corridorRing(const FeatureLine &first, const FeatureLine &second)
{
  std::vector<Point> ring = first.pts;
  ring.insert(ring.end(), second.pts.rbegin(), second.pts.rend());
  return ring;
}

struct CorridorGeometry
{
  FeatureLine first;
  FeatureLine second;
  std::vector<Point> ring;
};

bool canonicalCorridorGeometry(const FeatureLine &lineA, const FeatureLine &lineB, bool reverseSecond,
                               CorridorGeometry &geom)
{
  geom.first = lineA;
  geom.second = reverseSecond ? reversedLine(lineB) : lineB;
  geom.ring = corridorRing(geom.first, geom.second);
  if (shoelace2(geom.ring) < 0)
  {
    std::swap(geom.first, geom.second);
    geom.ring = corridorRing(geom.first, geom.second);
  }
  return shoelace2(geom.ring) > 0 && simpleRing(geom.ring);
}

bool corridorClosuresClear(const DetectionContext &ctx, const CorridorGeometry &geom)
{
  return closureClear(geom.first.pts.front(), geom.second.pts.front(), *ctx.obstacles) &&
         closureClear(geom.first.pts.back(), geom.second.pts.back(), *ctx.obstacles);
}

void appendCorridorPoints(WaterCompartment &out, const FeatureLine &first, const FeatureLine &second)
{
  CompartmentPoint fs = featurePoint(first, 0, CompartmentPointRole::OpenEnd);
  CompartmentPoint fe = featurePoint(first, static_cast<int>(first.pts.size() - 1), CompartmentPointRole::OpenEnd);
  CompartmentPoint ss = featurePoint(second, 0, CompartmentPointRole::OpenEnd);
  CompartmentPoint se = featurePoint(second, static_cast<int>(second.pts.size() - 1), CompartmentPointRole::OpenEnd);
  out.basePoints = {fs, fe, ss, se};
  out.closures.push_back({fs, ss, false});
  out.closures.push_back({fe, se, false});
}

void appendCorridorBoundary(WaterCompartment &out, const FeatureLine &first, const FeatureLine &secondRev)
{
  std::vector<CompartmentBoundarySegment> a = compressRefs(first.refs);
  std::vector<CompartmentBoundarySegment> b = compressRefs(secondRev.refs);
  out.boundarySegments.insert(out.boundarySegments.end(), a.begin(), a.end());
  out.boundarySegments.push_back({CompartmentBoundarySource::OpenClosure, -1, -1, -1, false});
  out.boundarySegments.insert(out.boundarySegments.end(), b.begin(), b.end());
  out.boundarySegments.push_back({CompartmentBoundarySource::OpenClosure, -1, -1, -1, false});
}

void fillCorridorCompartment(const DetectionContext &ctx, const CorridorStats &st, const CorridorGeometry &geom,
                             WaterCompartment &out)
{
  out.kind = st.elongation >= ctx.params->minCorridorElongation ? WaterCompartmentKind::OpenCorridor
                                                                : WaterCompartmentKind::FlatPocket;
  out.mechanism = CompartmentMechanism::ContourCorridor;
  out.boundary = geom.ring;
  appendCorridorBoundary(out, geom.first, reversedLine(geom.second));
  appendCorridorPoints(out, geom.first, geom.second);
  out.areaM2 = ringAreaM2(*ctx.q, out.boundary);
  out.widthM = st.width;
  out.lengthM = st.length;
  out.elongation = st.elongation;
  out.confidence = st.confidence;
}

bool touchesAllowedEndpoint(const Segment &s, Point p, bool allowed) { return allowed && (s.a == p || s.b == p); }

bool featureEdgeClear(const DetectionContext &ctx, Point a, Point b, bool allowA, bool allowB)
{
  const GridBox edgeBox = boxOf(a, b);
  for (const Segment &s : *ctx.obstacles)
  {
    if (!boxesOverlap(edgeBox, boxOf(s.a, s.b)) || touchesAllowedEndpoint(s, a, allowA) ||
        touchesAllowedEndpoint(s, b, allowB))
    {
      continue;
    }
    if (segmentsIntersectClosed(a, b, s.a, s.b))
    {
      return false;
    }
  }
  return true;
}

// Isobath endpoints may terminate on the hard shoreline. Interior contour vertices may not touch a
// wall or land boundary: that contact is either a crossing or invalid source topology.
bool featureLineClear(const DetectionContext &ctx, const FeatureLine &line)
{
  for (std::size_t i = 0; i + 1 < line.pts.size(); ++i)
  {
    if (!featureEdgeClear(ctx, line.pts[i], line.pts[i + 1], i == 0, i + 2 == line.pts.size()))
    {
      return false;
    }
  }
  return true;
}

bool corridorCompartment(const DetectionContext &ctx, const FeatureLine &lineA, const FeatureLine &lineB,
                         const CorridorStats &st, WaterCompartment &out)
{
  CorridorGeometry geom;
  if (!canonicalCorridorGeometry(lineA, lineB, st.reverseSecond, geom) || !corridorClosuresClear(ctx, geom) ||
      !featureLineClear(ctx, geom.first) || !featureLineClear(ctx, geom.second))
  {
    return false;
  }
  fillCorridorCompartment(ctx, st, geom, out);
  return true;
}

int contourEvidenceInside(const SparseChart &chart, const std::vector<Point> &ring)
{
  const GridBox ringBox = boxOfRing(ring);
  int hits = 0;
  for (const Contour &c : chart.contours)
  {
    for (const Segment &s : c.segments)
    {
      if (!boxesOverlap(ringBox, boxOf(s.a, s.b)))
      {
        continue;
      }
      if (pointInRing(ring, s.a) != 0 || pointInRing(ring, s.b) != 0)
      {
        ++hits;
      }
    }
  }
  return hits;
}

CompartmentEvidence classifyEvidence(const SparseChart &chart, const std::vector<Point> &ring)
{
  if (contourEvidenceInside(chart, ring) > 0)
  {
    return CompartmentEvidence::ContourEvidence;
  }
  const GridBox ringBox = boxOfRing(ring);
  for (const Sounding &s : chart.soundings)
  {
    if (inBox(ringBox, s.pos) && pointInRing(ring, s.pos) != 0)
    {
      return CompartmentEvidence::SoundingsOnly;
    }
  }
  return CompartmentEvidence::EvidenceEmpty;
}

struct IndexedRing
{
  CompartmentBoundarySource source = CompartmentBoundarySource::LandArea;
  int object = -1;
  std::vector<Point> ring;
};

void appendLandRings(const SparseChart &chart, std::vector<IndexedRing> &out)
{
  for (std::size_t i = 0; i < chart.land.size(); ++i)
  {
    for (std::vector<Point> ring : stitchSegments(chart.land[i].boundary))
    {
      if (ring.size() > 3 && ring.front() == ring.back())
      {
        ring.pop_back();
        out.push_back({CompartmentBoundarySource::LandArea, static_cast<int>(i), std::move(ring)});
      }
    }
  }
}

void appendClosedWallRings(const SparseChart &chart, std::vector<IndexedRing> &out)
{
  for (std::size_t i = 0; i < chart.walls.size(); ++i)
  {
    const Wall &wall = chart.walls[i];
    if (wall.line.size() > 3 && wall.line.front() == wall.line.back())
    {
      std::vector<Point> ring = wall.line;
      ring.pop_back();
      out.push_back({wallSource(wall.type), static_cast<int>(i), std::move(ring)});
    }
  }
}

std::vector<IndexedRing> holeRings(const SparseChart &chart)
{
  std::vector<IndexedRing> out;
  appendLandRings(chart, out);
  appendClosedWallRings(chart, out);
  return out;
}

bool ringInside(const std::vector<Point> &outer, const std::vector<Point> &inner)
{
  for (const Point &p : inner)
  {
    if (pointInRing(outer, p) == 0)
    {
      return false;
    }
  }
  return true;
}

void attachHoles(const std::vector<IndexedRing> &rings, WaterCompartment &comp)
{
  for (const IndexedRing &ring : rings)
  {
    if (ringInside(comp.boundary, ring.ring))
    {
      comp.holes.push_back({ring.source, ring.object, ring.ring});
    }
  }
}

void attachEvidenceAndHoles(const SparseChart &chart, std::vector<WaterCompartment> &comps)
{
  const std::vector<IndexedRing> rings = holeRings(chart);
  for (WaterCompartment &comp : comps)
  {
    comp.evidence = classifyEvidence(chart, comp.boundary);
    attachHoles(rings, comp);
  }
}

Point interiorWitness(const WaterCompartment &comp)
{
  if (!comp.closures.empty() && !comp.headPoints.empty())
  {
    const CompartmentClosure &mouth = comp.closures.front();
    const Point mid{(mouth.a.pos.x + mouth.b.pos.x) / 2, (mouth.a.pos.y + mouth.b.pos.y) / 2};
    const Point head = comp.headPoints.front().pos;
    return {(head.x + mid.x) / 2, (head.y + mid.y) / 2};
  }
  std::int64_t x = 0;
  std::int64_t y = 0;
  for (const Point &p : comp.boundary)
  {
    x += p.x, y += p.y;
  }
  const std::int64_t n = static_cast<std::int64_t>(std::max<std::size_t>(1, comp.boundary.size()));
  return {x / n, y / n};
}

bool compartmentInside(const WaterCompartment &outer, const WaterCompartment &inner)
{
  if (pointInRing(outer.boundary, interiorWitness(inner)) != 0)
  {
    return true;
  }
  return !inner.headPoints.empty() && pointInRing(outer.boundary, inner.headPoints.front().pos) != 0;
}

bool chartRangeContains(const WaterCompartment &outer, const WaterCompartment &inner)
{
  if (outer.boundarySegments.empty() || inner.boundarySegments.empty())
  {
    return false;
  }
  const CompartmentBoundarySegment &a = outer.boundarySegments.front();
  const CompartmentBoundarySegment &b = inner.boundarySegments.front();
  const bool hardSource =
      a.source == CompartmentBoundarySource::Coastline || a.source == CompartmentBoundarySource::QuayWall;
  return hardSource && a.source == b.source && a.objectIndex == b.objectIndex && a.edgeBegin <= b.edgeBegin &&
         b.edgeEnd <= a.edgeEnd && (a.edgeBegin < b.edgeBegin || b.edgeEnd < a.edgeEnd);
}

void assignHierarchy(std::vector<WaterCompartment> &comps)
{
  for (std::size_t child = 0; child < comps.size(); ++child)
  {
    int best = -1;
    double bestArea = std::numeric_limits<double>::max();
    for (std::size_t parent = 0; parent < comps.size(); ++parent)
    {
      if (parent == child)
      {
        continue;
      }
      if ((compartmentInside(comps[parent], comps[child]) || chartRangeContains(comps[parent], comps[child])) &&
          comps[parent].areaM2 > comps[child].areaM2 && comps[parent].areaM2 < bestArea)
      {
        best = static_cast<int>(parent);
        bestArea = comps[parent].areaM2;
      }
    }
    if (best >= 0)
    {
      comps[child].parent = best;
      comps[static_cast<std::size_t>(best)].children.push_back(comps[child].id);
    }
  }
}

void assignSiblingAdjacency(std::vector<WaterCompartment> &comps)
{
  for (WaterCompartment &parent : comps)
  {
    for (std::size_t i = 0; i < parent.children.size(); ++i)
    {
      for (std::size_t j = i + 1; j < parent.children.size(); ++j)
      {
        const int a = parent.children[i];
        const int b = parent.children[j];
        comps[static_cast<std::size_t>(a)].adjacent.push_back(b);
        comps[static_cast<std::size_t>(b)].adjacent.push_back(a);
      }
    }
  }
}

bool prepareCoastChain(const DetectionContext &ctx, std::vector<FeatureLine> &walls, std::size_t index,
                       WaterCompartmentSet &result, CoastChainWork &work)
{
  work.line = walls[index];
  work.chain = static_cast<int>(index);
  if (work.line.closed || work.line.pts.size() < 5)
  {
    return false;
  }
  work.side = inferWaterSide(ctx, work.line);
  if (work.side.score == 0)
  {
    ++result.chainsWithoutWaterSideEvidence;
    return false;
  }
  if (!work.side.waterLeft)
  {
    work.line = reversedLine(work.line);
    walls[index] = work.line;
  }
  const std::vector<double> arc = cumulativeLengths(work.line, *ctx.q);
  const double window = ctx.params->turnWindowLinks * ctx.spacing;
  const std::vector<double> turns = turnAngles(ctx, work.line, arc, window);
  work.headlands = findHeadlandClusters(turns, ctx.params->minHeadlandTurnDeg);
  return work.headlands.size() >= 2;
}

void appendCoastPairs(const DetectionContext &ctx, const CoastChainWork &work, std::vector<CoastCand> &candidates,
                      int &rejected)
{
  for (std::size_t first = 0; first < work.headlands.size(); ++first)
  {
    for (std::size_t second = first + 1; second < work.headlands.size(); ++second)
    {
      CoastCand cand;
      cand.chain = work.chain;
      cand.start = work.headlands[first].end;
      cand.end = work.headlands[second].begin;
      cand.certain = work.side.certain;
      if (evaluateCoastPair(ctx, work.line, cand))
      {
        candidates.push_back(std::move(cand));
      }
      else
      {
        ++rejected;
      }
    }
  }
}

std::vector<CoastCand> detectCoastCandidates(const DetectionContext &ctx, std::vector<FeatureLine> &walls,
                                             WaterCompartmentSet &result)
{
  std::vector<CoastCand> candidates;
  for (std::size_t i = 0; i < walls.size(); ++i)
  {
    CoastChainWork work;
    if (!prepareCoastChain(ctx, walls, i, result, work))
    {
      continue;
    }
    appendCoastPairs(ctx, work, candidates, result.rejectedClosureCrossings);
  }
  return candidates;
}

std::vector<WaterCompartment> coastCompartments(const std::vector<FeatureLine> &walls,
                                                const std::vector<CoastCand> &candidates, const Quantizer &q)
{
  std::vector<WaterCompartment> out;
  for (std::size_t i = 0; i < candidates.size(); ++i)
  {
    out.push_back(compartmentFromCoast(walls[static_cast<std::size_t>(candidates[i].chain)], candidates[i],
                                       static_cast<int>(i), q));
  }
  return out;
}

void appendCorridorCompartments(const DetectionContext &ctx, const Frame &frame, const std::vector<FeatureLine> &lines,
                                std::vector<WaterCompartment> &out)
{
  for (std::size_t i = 0; i < lines.size(); ++i)
  {
    for (std::size_t j = i + 1; j < lines.size(); ++j)
    {
      CorridorStats st;
      WaterCompartment comp;
      if (!corridorStats(ctx, frame, lines[i], lines[j], st) || !corridorCompartment(ctx, lines[i], lines[j], st, comp))
      {
        continue;
      }
      comp.id = static_cast<int>(out.size());
      out.push_back(std::move(comp));
    }
  }
}

void renumberCompartments(std::vector<WaterCompartment> &comps)
{
  for (std::size_t i = 0; i < comps.size(); ++i)
  {
    comps[i].id = static_cast<int>(i);
  }
}

void writePointLine(std::ostream &out, int id, const CompartmentPoint &p)
{
  out << "POINT " << id << " " << static_cast<int>(p.role) << " " << static_cast<int>(p.source) << " " << p.objectIndex
      << " " << p.vertexIndex << " " << p.pos.x << " " << p.pos.y << "\n";
}

void writeOneCompartment(std::ostream &out, const WaterCompartment &c)
{
  out << "COMPARTMENT " << c.id << " " << static_cast<int>(c.kind) << " " << static_cast<int>(c.mechanism) << " "
      << static_cast<int>(c.evidence) << " " << c.parent << " " << c.areaM2 << " " << c.lengthM << " " << c.widthM
      << " " << c.indentDepthM << " " << c.elongation << " " << c.confidence << "\n";
  out << "RING " << c.id << " " << c.boundary.size() << "\n";
  for (const Point &p : c.boundary)
  {
    out << "RINGPT " << c.id << " " << p.x << " " << p.y << "\n";
  }
  for (const CompartmentPoint &p : c.basePoints)
  {
    writePointLine(out, c.id, p);
  }
  for (const CompartmentPoint &p : c.headPoints)
  {
    writePointLine(out, c.id, p);
  }
}

void writeClosures(std::ostream &out, const WaterCompartment &c)
{
  for (const CompartmentClosure &cl : c.closures)
  {
    out << "CLOSURE " << c.id << " " << (cl.mouth ? 1 : 0) << " " << cl.a.pos.x << " " << cl.a.pos.y << " "
        << cl.b.pos.x << " " << cl.b.pos.y << "\n";
  }
}

void writeBoundary(std::ostream &out, const WaterCompartment &c)
{
  for (const CompartmentBoundarySegment &s : c.boundarySegments)
  {
    out << "BOUNDARY " << c.id << " " << static_cast<int>(s.source) << " " << s.objectIndex << " " << s.edgeBegin << " "
        << s.edgeEnd << " " << (s.reversed ? 1 : 0) << "\n";
  }
}

void writeHoles(std::ostream &out, const WaterCompartment &c)
{
  for (const CompartmentHole &h : c.holes)
  {
    out << "HOLE " << c.id << " " << static_cast<int>(h.source) << " " << h.objectIndex << " " << h.ring.size() << "\n";
    for (const Point &p : h.ring)
    {
      out << "HOLEPT " << c.id << " " << p.x << " " << p.y << "\n";
    }
  }
}

void writeRelations(std::ostream &out, const WaterCompartment &c)
{
  out << "RELATIONS " << c.id << " children";
  for (const int child : c.children)
  {
    out << " " << child;
  }
  out << " adjacent";
  for (const int adj : c.adjacent)
  {
    out << " " << adj;
  }
  out << "\n";
}

void writeOneCompartmentDetail(std::ostream &out, const WaterCompartment &c)
{
  writeClosures(out, c);
  writeBoundary(out, c);
  writeHoles(out, c);
  writeRelations(out, c);
}

} // namespace

WaterCompartmentSet detectWaterCompartments(const SparseChart &chart, const WaterCompartmentParams &params)
{
  const Quantizer q = quantizerFromChart(chart);
  const double spacing = measureSpacingM(chart, q);
  WaterCompartmentSet result;
  if (!(spacing > 0.0))
  {
    return result;
  }
  std::vector<FeatureLine> walls = collectWallLines(chart);
  const std::vector<FeatureLine> contours = collectContourLines(chart);
  const std::vector<Segment> obstacles = collectObstacles(chart);
  result.coastChains = static_cast<int>(walls.size());
  result.contourLines = static_cast<int>(contours.size());
  const LandQuery land(chart.land);
  const DetectionContext ctx{&chart, &q, spacing, &obstacles, &params, &land};
  std::vector<CoastCand> coast = detectCoastCandidates(ctx, walls, result);
  coast = selectCoastCandidates(std::move(coast), params);
  result.compartments = coastCompartments(walls, coast, q);
  const Frame frame = evidenceFrame(chart, q);
  appendCorridorCompartments(ctx, frame, contours, result.compartments);
  renumberCompartments(result.compartments);
  attachEvidenceAndHoles(chart, result.compartments);
  assignHierarchy(result.compartments);
  assignSiblingAdjacency(result.compartments);
  return result;
}

void writeWaterCompartments(std::ostream &out, const WaterCompartmentSet &result)
{
  out << "# leadline water compartments v1 (#119); integer grid coordinates, metre measures\n";
  out << "SET compartments=" << result.compartments.size() << " coastChains=" << result.coastChains
      << " noWaterSideEvidence=" << result.chainsWithoutWaterSideEvidence
      << " rejectedPairs=" << result.rejectedClosureCrossings << " contourLines=" << result.contourLines << "\n";
  const auto precision = out.precision(10);
  for (const WaterCompartment &c : result.compartments)
  {
    writeOneCompartment(out, c);
    writeOneCompartmentDetail(out, c);
  }
  out.precision(precision);
}

} // namespace leadline
