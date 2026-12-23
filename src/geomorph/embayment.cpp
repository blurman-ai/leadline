#include "geomorph/embayment.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <iterator>
#include <limits>
#include <map>
#include <numeric>
#include <optional>
#include <ostream>
#include <set>
#include <tuple>
#include <utility>
#include <vector>

#include "chart_quantizer.h"
#include "contour_generalize.h"
#include "geomorph/coast_headlands.h"
#include "geomorph/ring_topology.h"
#include "geomorph/shore_crossings.h"
#include "geomorph/shore_turn.h"
#include "geomorph/water_reach.h"
#include "land_mask.h"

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
  std::vector<int> heads;
};

struct CoastCand
{
  int chain = -1;
  int start = -1;
  int end = -1;
  std::vector<int> heads;
  double width = 0.0;
  double depth = 0.0;
  double area = 0.0;
  double confidence = 0.0;
  double shoreTurnDeg = 0.0;
  bool marked = false;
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
  CorridorInterior interior = CorridorInterior::Unknown;
};

// Edges of every DEPARE boundary by unordered endpoints; tells which depth range borders a bank.
using DepareEdges = std::map<Key, std::vector<int>>;

// Every wall and land edge of the chart, indexed for exact contact queries.
struct HardLines
{
  std::vector<Segment> segs;
  SegmentIndex index;
};

struct DetectionContext
{
  const SparseChart *chart = nullptr;
  const Quantizer *q = nullptr;
  double spacing = 0.0; // median link; only for the search of depth evidence, never for a shape
  double detail = 0.0;  // smallest shape that counts: a fixed fraction of the chart extent
  const HardLines *hard = nullptr;
  const WaterCompartmentParams *params = nullptr;
  const LandQuery *land = nullptr;
  const DepareEdges *depare = nullptr;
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

double ringAreaM2(const Quantizer &q, const std::vector<Point> &ring)
{
  const __int128 s = ringTwiceArea(ring);
  const double twice = static_cast<double>(s < 0 ? -s : s);
  return 0.5 * twice / (q.scaleX() * q.scaleY());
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
      EdgeRef ref = byEnds.at(endpointKey(pts[k], pts[k + 1]));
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

struct WallEdges
{
  std::vector<Segment> segs;
  std::vector<EdgeRef> refs;

  void add(const EdgeRef &ref)
  {
    segs.push_back({ref.a, ref.b});
    refs.push_back(ref);
  }
};

WallEdges collectWallEdges(const SparseChart &chart)
{
  WallEdges out;
  for (std::size_t w = 0; w < chart.walls.size(); ++w)
  {
    const Wall &wall = chart.walls[w];
    for (std::size_t e = 0; e + 1 < wall.line.size(); ++e)
    {
      out.add({wallSource(wall.type), static_cast<int>(w), static_cast<int>(e), false, wall.line[e], wall.line[e + 1]});
    }
  }
  return out;
}

// Edges that bound exactly one land area: land on one side, water on the other.
std::set<Key> shorelineKeys(const SparseChart &chart)
{
  std::map<Key, int> count;
  for (const LandArea &land : chart.land)
  {
    for (const Segment &s : land.boundary)
    {
      ++count[endpointKey(s.a, s.b)];
    }
  }
  std::set<Key> out;
  for (const auto &[key, n] : count)
  {
    if (n == 1)
    {
      out.insert(key);
    }
  }
  return out;
}

// Where a pier starts at a shore vertex, three or more hard lines meet and the coast must not turn into the
// pier. The coast is the pair of edges with land beside them, or without charted land the pair that is a coastline
// and not a quay. Everything else that leaves such a vertex is a pier, up to its end or the next such vertex.
class PierFinder
{
public:
  PierFinder(const SparseChart &chart, const WallEdges &walls) : walls_(&walls), pier_(walls.refs.size(), 0)
  {
    const std::set<Key> shoreline = shorelineKeys(chart);
    for (std::size_t i = 0; i < walls.refs.size(); ++i)
    {
      const EdgeRef &e = walls.refs[i];
      at_[{e.a.x, e.a.y}].push_back(i);
      at_[{e.b.x, e.b.y}].push_back(i);
      byLand_.push_back(shoreline.count(endpointKey(e.a, e.b)) != 0 ? 1 : 0);
      byType_.push_back(e.source == CompartmentBoundarySource::Coastline ? 1 : 0);
    }
    for (const auto &[at, edges] : at_)
    {
      if (const std::vector<char> *coast = coastAt(edges))
      {
        std::for_each(edges.begin(), edges.end(),
                      [&](std::size_t e) { (*coast)[e] != 0 ? void() : follow(e, *coast); });
      }
    }
  }

  [[nodiscard]] bool isPier(std::size_t edge) const { return pier_[edge] != 0; }

private:
  // The rule that names exactly two coast edges at this vertex; none at a plain vertex or an unclear one.
  [[nodiscard]] const std::vector<char> *coastAt(const std::vector<std::size_t> &edges) const
  {
    const auto pair = [&](const std::vector<char> &rule)
    { return std::count_if(edges.begin(), edges.end(), [&](std::size_t e) { return rule[e] != 0; }) == 2; };
    if (edges.size() < 3)
    {
      return nullptr;
    }
    return pair(byLand_) ? &byLand_ : pair(byType_) ? &byType_ : nullptr;
  }

  void follow(std::size_t first, const std::vector<char> &coast)
  {
    std::vector<std::size_t> stack{first};
    while (!stack.empty())
    {
      const std::size_t e = stack.back();
      stack.pop_back();
      if (pier_[e] != 0 || coast[e] != 0)
      {
        continue;
      }
      pier_[e] = 1;
      for (const Point p : {walls_->refs[e].a, walls_->refs[e].b})
      {
        const std::vector<std::size_t> &next = at_.at({p.x, p.y});
        if (coastAt(next) == nullptr)
        {
          stack.insert(stack.end(), next.begin(), next.end());
        }
      }
    }
  }

  const WallEdges *walls_;
  std::map<std::pair<std::int64_t, std::int64_t>, std::vector<std::size_t>> at_;
  std::vector<char> byLand_;
  std::vector<char> byType_;
  std::vector<char> pier_;
};

std::vector<FeatureLine> collectWallLines(const SparseChart &chart)
{
  const WallEdges all = collectWallEdges(chart);
  const PierFinder finder(chart, all);
  WallEdges coast;
  WallEdges piers;
  for (std::size_t i = 0; i < all.refs.size(); ++i)
  {
    (finder.isPier(i) ? piers : coast).add(all.refs[i]);
  }
  std::vector<FeatureLine> out = linesFromSegments(coast.segs, coast.refs, 0.0);
  const std::vector<FeatureLine> loose = linesFromSegments(piers.segs, piers.refs, 0.0);
  out.insert(out.end(), loose.begin(), loose.end());
  return out;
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

HardLines collectHardLines(const SparseChart &chart)
{
  HardLines out;
  for (const Wall &wall : chart.walls)
  {
    for (std::size_t i = 0; i + 1 < wall.line.size(); ++i)
    {
      out.segs.push_back({wall.line[i], wall.line[i + 1]});
    }
  }
  for (const LandArea &land : chart.land)
  {
    out.segs.insert(out.segs.end(), land.boundary.begin(), land.boundary.end());
  }
  std::vector<std::pair<Point, Point>> ends;
  for (const Segment &s : out.segs)
  {
    ends.push_back({s.a, s.b});
  }
  out.index.build(ends);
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

bool blocksClosure(const Segment &s, Point a, Point b)
{
  if (!segmentsTouch(a, b, s.a, s.b))
  {
    return false;
  }
  if (!touchesClosureEndpoint(s, a, b))
  {
    return true;
  }
  const Point shared = s.a == a || s.b == a ? a : b;
  const Point farSeg = s.a == shared ? s.b : s.a;
  const Point farClosure = shared == a ? b : a;
  return segmentsTouch(a, b, farSeg, farSeg) || segmentsTouch(s.a, s.b, farClosure, farClosure);
}

// Exact contact invariant: apart from the hard segments incident to its endpoints the closure touches
// no hard boundary. This rejects every crossing; it also rejects a tangent closure, which is a
// documented false-negative class. An incident segment may share only that endpoint.
bool closureClear(Point a, Point b, const HardLines &hard)
{
  return !hard.index.anyAlong(a, b, [&](std::size_t i) { return blocksClosure(hard.segs[i], a, b); });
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

// Every edge and sounding of the chart; soundings as edges of no length.
std::vector<Segment> chartedEdges(const SparseChart &chart)
{
  std::vector<Segment> out;
  const auto add = [&](const std::vector<Segment> &segs) { out.insert(out.end(), segs.begin(), segs.end()); };
  for (const Wall &wall : chart.walls)
  {
    std::transform(wall.line.begin(), wall.line.end(), std::back_inserter(out), [](Point p) { return Segment{p, p}; });
  }
  for (const Contour &contour : chart.contours)
  {
    add(contour.segments);
  }
  for (const LandArea &land : chart.land)
  {
    add(land.boundary);
  }
  for (const DeparePolygon &area : chart.depare)
  {
    add(area.boundary);
  }
  std::transform(chart.soundings.begin(), chart.soundings.end(), std::back_inserter(out),
                 [](const Sounding &s) { return Segment{s.pos, s.pos}; });
  return out;
}

// Side of the square with the diagonal of the charted extent. Unlike a link length it does not change when the
// same shapes are digitized with more or fewer vertices.
double chartExtentM(const SparseChart &chart, const Quantizer &q)
{
  const std::vector<Segment> edges = chartedEdges(chart);
  if (edges.empty())
  {
    return 0.0;
  }
  GridBox box = boxOf(edges.front().a, edges.front().b);
  for (const Segment &s : edges)
  {
    const GridBox own = boxOf(s.a, s.b);
    box = {std::min(box.x0, own.x0), std::min(box.y0, own.y0), std::max(box.x1, own.x1), std::max(box.y1, own.y1)};
  }
  return worldDist(q, {box.x0, box.y0}, {box.x1, box.y1}) / std::sqrt(2.0);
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

// With charted land the side is read right beside the link, however long the links are.
int probeSide(const DetectionContext &ctx, Point base, double nx, double ny, double linkM)
{
  const double offsetM = ctx.chart->land.empty() ? ctx.spacing : std::min(ctx.spacing, 0.5 * linkM);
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
  std::vector<HeadlandLevel> headlands;
  std::optional<ShoreTurn> turn; // refers to `line`
  bool simple = false;
};

// A closure that touches no hard line keeps any arc of a simple coast simple, so rings of such a chain
// need no pairwise edge test of their own.
bool chainIsSimple(const FeatureLine &line)
{
  std::vector<std::pair<Point, Point>> edges;
  for (std::size_t i = 0; i + 1 < line.pts.size(); ++i)
  {
    edges.push_back({line.pts[i], line.pts[i + 1]});
  }
  SegmentIndex index;
  index.build(edges);
  for (std::size_t i = 0; i < edges.size(); ++i)
  {
    const auto [a, b] = edges[i];
    const bool folds = i + 1 < edges.size() && (segmentsTouch(a, b, edges[i + 1].second, edges[i + 1].second) ||
                                                segmentsTouch(b, edges[i + 1].second, a, a));
    const auto touchesLater = [&](std::size_t j)
    {
      const bool seam = line.closed && i == 0 && j + 1 == edges.size();
      return j > i + 1 && !seam && segmentsTouch(a, b, edges[j].first, edges[j].second);
    };
    if (a == b || folds || index.anyAlong(a, b, touchesLater))
    {
      return false;
    }
  }
  return true;
}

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
    const int left = probeSide(ctx, mid, -dy / len, dx / len, len);
    const int right = probeSide(ctx, mid, dy / len, -dx / len, len);
    out.score += left - right;
    ++out.samples;
  }
  out.waterLeft = out.score > 0;
  out.certain = out.samples > 0 && std::abs(out.score) * 2 >= out.samples;
  return out;
}

// Grid-exact offset of p from the mouth line a->b, scaled by the mouth length; negative is landward.
// Both axes scale by constants, so its order equals the order of the metric normal distance.
__int128 mouthOffset(Point a, Point b, Point p)
{
  return static_cast<__int128>(b.x - a.x) * (p.y - a.y) - static_cast<__int128>(b.y - a.y) * (p.x - a.x);
}

// Heads are the vertices farthest landward of the mouth line. Exactly equal vertices that follow each
// other form one flat bay head, represented by its middle vertex; separate runs are separate heads.
std::vector<int> farthestVertices(const FeatureLine &line, int start, int end, __int128 farthest)
{
  std::vector<int> out;
  const Point a = line.pts[static_cast<std::size_t>(start)];
  const Point b = line.pts[static_cast<std::size_t>(end)];
  for (int k = start + 1; k < end; ++k)
  {
    int last = k;
    while (last < end && mouthOffset(a, b, line.pts[static_cast<std::size_t>(last)]) == farthest)
    {
      ++last;
    }
    if (last > k)
    {
      out.push_back((k + last - 1) / 2);
      k = last;
    }
  }
  return out;
}

IndentStats measureIndent(const FeatureLine &line, const Quantizer &q, int start, int end)
{
  IndentStats st;
  const Point a = line.pts[static_cast<std::size_t>(start)];
  const Point b = line.pts[static_cast<std::size_t>(end)];
  st.width = worldDist(q, a, b);
  if (st.width <= 0.0)
  {
    return st;
  }
  __int128 landward = 0;
  __int128 seaward = 0;
  for (int k = start + 1; k < end; ++k)
  {
    const __int128 offset = mouthOffset(a, b, line.pts[static_cast<std::size_t>(k)]);
    landward = std::min(landward, offset);
    seaward = std::max(seaward, offset);
  }
  const double toMetres = 1.0 / (q.scaleX() * q.scaleY() * st.width);
  st.depth = -static_cast<double>(landward) * toMetres;
  st.opposite = static_cast<double>(seaward) * toMetres;
  if (landward < 0)
  {
    st.heads = farthestVertices(line, start, end, landward);
  }
  return st;
}

// Intervals of one chain are disjoint (sharing at most a headland), nested, or partially overlapping.
// A partial overlap would give one piece of water two owners. A marked bay goes before a mere bend and a larger
// one before a smaller, so that a bend of the open coast never displaces a bay beside or inside it.
// Nested candidates survive only as a separate scale: their mouth widths must differ by a ratio.
bool compatibleIntervals(const CoastCand &a, const CoastCand &b, double nestedWidthRatio)
{
  if (a.chain != b.chain || a.end <= b.start || b.end <= a.start)
  {
    return true;
  }
  const bool nested = (a.start <= b.start && b.end <= a.end) || (b.start <= a.start && a.end <= b.end);
  return nested && std::max(a.width, b.width) >= nestedWidthRatio * std::min(a.width, b.width);
}

bool strictlyInside(const CoastCand &outer, const CoastCand &inner)
{
  return outer.chain == inner.chain && outer.start <= inner.start && inner.end <= outer.end &&
         outer.end - outer.start > inner.end - inner.start;
}

// At a fork the chord from an outer mouth end to the dividing spur also closes a ring. It cuts across the
// trunk and has no head of its own: every head belongs to the arm that shares the spur.
bool isDiagonal(const CoastCand &cand, const std::vector<CoastCand> &kept)
{
  const auto pairs = [&](bool startOuter)
  {
    const bool outer =
        std::any_of(kept.begin(), kept.end(), [&](const CoastCand &o)
                    { return strictlyInside(o, cand) && (startOuter ? o.start == cand.start : o.end == cand.end); });
    return outer && std::any_of(kept.begin(), kept.end(),
                                [&](const CoastCand &i)
                                {
                                  return strictlyInside(cand, i) && i.heads == cand.heads &&
                                         (startOuter ? i.end == cand.end : i.start == cand.start);
                                });
  };
  return pairs(true) || pairs(false);
}

std::vector<CoastCand> selectCoastCandidates(std::vector<CoastCand> candidates, const WaterCompartmentParams &params)
{
  std::sort(candidates.begin(), candidates.end(),
            [](const CoastCand &a, const CoastCand &b)
            {
              return std::make_tuple(!a.marked, -a.area, a.chain, a.start, a.end) <
                     std::make_tuple(!b.marked, -b.area, b.chain, b.start, b.end);
            });
  std::vector<CoastCand> kept;
  for (const CoastCand &cand : candidates)
  {
    if (std::all_of(kept.begin(), kept.end(),
                    [&](const CoastCand &k) { return compatibleIntervals(cand, k, params.nestedWidthRatio); }))
    {
      kept.push_back(cand);
    }
  }
  std::vector<CoastCand> out;
  std::copy_if(kept.begin(), kept.end(), std::back_inserter(out),
               [&](const CoastCand &c) { return !isDiagonal(c, kept); });
  std::sort(out.begin(), out.end(), [](const CoastCand &a, const CoastCand &b)
            { return std::tie(a.chain, a.start, a.end) < std::tie(b.chain, b.start, b.end); });
  return out;
}

bool indentationPasses(const DetectionContext &ctx, const IndentStats &st)
{
  const double minDepth =
      std::max(ctx.params->minIndentDepthDetails * ctx.detail, ctx.params->minIndentDepthFrac * st.width);
  return !st.heads.empty() && st.depth >= minDepth && st.opposite <= ctx.params->maxOppositeBulgeFrac * st.depth;
}

double coastConfidence(const IndentStats &st, bool certain)
{
  const double depthTerm = std::min(1.0, st.depth / std::max(1e-9, 0.35 * st.width));
  const double bulgeTerm = 1.0 - std::min(1.0, st.opposite / std::max(1e-9, st.depth));
  return std::min(1.0, 0.30 + (certain ? 0.25 : 0.08) + 0.25 * depthTerm + 0.20 * bulgeTerm);
}

void fillCoastGeometry(const FeatureLine &line, const IndentStats &st, CoastCand &out)
{
  out.heads = st.heads;
  out.width = st.width;
  out.depth = st.depth;
  out.ring.assign(line.pts.begin() + out.start, line.pts.begin() + out.end + 1);
  out.refs.assign(line.refs.begin() + out.start, line.refs.begin() + out.end);
}

// Most chords between headlands cross the coast right beside one of their ends. Testing those edges
// first changes only the order of the exact contact tests.
bool blockedNearEnds(const FeatureLine &line, int start, int end)
{
  constexpr int kNearEdges = 16;
  const Point a = line.pts[static_cast<std::size_t>(start)];
  const Point b = line.pts[static_cast<std::size_t>(end)];
  const int last = static_cast<int>(line.pts.size()) - 2;
  for (const int at : {start, end})
  {
    for (int e = std::max(0, at - kNearEdges); e <= std::min(last, at + kNearEdges); ++e)
    {
      if (blocksClosure({line.pts[static_cast<std::size_t>(e)], line.pts[static_cast<std::size_t>(e + 1)]}, a, b))
      {
        return true;
      }
    }
  }
  return false;
}

bool evaluateCoastPair(const DetectionContext &ctx, const CoastChainWork &work, CoastCand &out)
{
  if (out.end <= out.start + 1)
  {
    return false;
  }
  const Point a = work.line.pts[static_cast<std::size_t>(out.start)];
  const Point b = work.line.pts[static_cast<std::size_t>(out.end)];
  if (a == b || blockedNearEnds(work.line, out.start, out.end) || !closureClear(a, b, *ctx.hard))
  {
    return false;
  }
  const IndentStats st = measureIndent(work.line, *ctx.q, out.start, out.end);
  if (!indentationPasses(ctx, st))
  {
    return false;
  }
  fillCoastGeometry(work.line, st, out);
  if (ringTwiceArea(out.ring) <= 0 || (!work.simple && !ringIsSimple(out.ring)))
  {
    return false;
  }
  out.area = ringAreaM2(*ctx.q, out.ring);
  out.shoreTurnDeg = work.turn->between(out.start, out.end, ctx.params->sideWindowFrac * out.width);
  out.marked = out.shoreTurnDeg >= ctx.params->minShoreTurnDeg;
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

// Wall vertices are indexed along Wall::line. A contour is an unordered segment set, so its points carry
// the index of an original segment that ends there.
int vertexIndexAt(const FeatureLine &line, std::size_t pointIndex)
{
  const bool atEnd = pointIndex >= line.refs.size();
  const EdgeRef &ref = atEnd ? line.refs.back() : line.refs[pointIndex];
  if (ref.source == CompartmentBoundarySource::Contour)
  {
    return ref.edge;
  }
  return ref.edge + (ref.reversed != atEnd ? 1 : 0);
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
    out.vertexIndex = vertexIndexAt(line, k);
  }
  out.role = role;
  return out;
}

CompartmentStrength strengthOf(bool marked) { return marked ? CompartmentStrength::Marked : CompartmentStrength::Weak; }

WaterCompartment compartmentFromCoast(const DetectionContext &ctx, const FeatureLine &line, const CoastCand &cand,
                                      int id)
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
  out.closures.push_back({a, b, ClosureRole::Mouth});
  out.basePoints = {a, b};
  for (const int head : cand.heads)
  {
    out.headPoints.push_back(featurePoint(line, head, CompartmentPointRole::Head));
  }
  out.areaM2 = cand.area;
  out.widthM = cand.width;
  out.indentDepthM = cand.depth;
  const Point head = out.headPoints.front().pos;
  const Point twiceMid{a.pos.x + b.pos.x, a.pos.y + b.pos.y};
  out.lengthM = 0.5 * worldDist(*ctx.q, twiceMid, {2 * head.x, 2 * head.y});
  out.elongation = out.widthM > 0.0 ? out.lengthM / out.widthM : 0.0;
  out.confidence = cand.confidence;
  out.shoreTurnDeg = cand.shoreTurnDeg;
  out.strength = strengthOf(cand.marked);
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

bool corridorScalePasses(const CorridorStats &st, double detail, const WaterCompartmentParams &params)
{
  return st.length >= params.minCorridorLengthDetails * detail && st.elongation >= params.minPocketElongation;
}

bool corridorSeparationPasses(const Quantizer &q, const FeatureLine &a, const FeatureLine &b, CorridorStats &st)
{
  st.separation = medianSeparation(q, a, b);
  return st.separation >= 0.5 * st.width && st.separation <= 1.5 * st.width;
}

// The chart ends within one detail of its outermost feature.
bool corridorFramePasses(const DetectionContext &ctx, const Frame &frame, const FeatureLine &a, const FeatureLine &b)
{
  const std::array<Point, 4> ends{a.pts.front(), a.pts.back(), b.pts.front(), b.pts.back()};
  return std::none_of(ends.begin(), ends.end(), [&](Point p) { return nearFrame(p, frame, *ctx.q, ctx.detail); });
}

double corridorConfidence(const CorridorStats &st, const WaterCompartmentParams &params)
{
  const double elongTerm = std::min(1.0, st.elongation / std::max(1e-9, 2.0 * params.minCorridorElongation));
  const double sepTerm = 1.0 - std::min(1.0, std::abs(st.separation - st.width) / st.width);
  return std::min(1.0, 0.35 + 0.35 * elongTerm + 0.30 * sepTerm);
}

bool corridorStats(const DetectionContext &ctx, const FeatureLine &a, const FeatureLine &b, CorridorStats &st)
{
  if (!basicCorridorPair(*ctx.q, a, b, st) || !corridorScalePasses(st, ctx.detail, *ctx.params))
  {
    return false;
  }
  if (!corridorSeparationPasses(*ctx.q, a, b, st))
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
  if (ringTwiceArea(geom.ring) < 0)
  {
    std::swap(geom.first, geom.second);
  }
  // Either bank could come first; the one whose start is lexicographically smaller does.
  const Point a = geom.first.pts.front();
  const Point b = geom.second.pts.back();
  if (b.x < a.x || (b.x == a.x && b.y < a.y))
  {
    const FeatureLine first = reversedLine(geom.second);
    geom.second = reversedLine(geom.first);
    geom.first = first;
  }
  geom.ring = corridorRing(geom.first, geom.second);
  return ringTwiceArea(geom.ring) > 0 && ringIsSimple(geom.ring);
}

bool corridorClosuresClear(const DetectionContext &ctx, const CorridorGeometry &geom)
{
  return closureClear(geom.first.pts.front(), geom.second.pts.front(), *ctx.hard) &&
         closureClear(geom.first.pts.back(), geom.second.pts.back(), *ctx.hard);
}

void appendCorridorPoints(WaterCompartment &out, const FeatureLine &first, const FeatureLine &second)
{
  CompartmentPoint fs = featurePoint(first, 0, CompartmentPointRole::OpenEnd);
  CompartmentPoint fe = featurePoint(first, static_cast<int>(first.pts.size() - 1), CompartmentPointRole::OpenEnd);
  CompartmentPoint ss = featurePoint(second, 0, CompartmentPointRole::OpenEnd);
  CompartmentPoint se = featurePoint(second, static_cast<int>(second.pts.size() - 1), CompartmentPointRole::OpenEnd);
  out.basePoints = {fs, fe, ss, se};
  out.closures.push_back({fs, ss, ClosureRole::OpenEnd});
  out.closures.push_back({fe, se, ClosureRole::OpenEnd});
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
  const int firstBank = static_cast<int>(geom.first.pts.size());
  out.banks = {{0, firstBank - 1}, {firstBank, static_cast<int>(geom.ring.size()) - 1}};
  out.strength = strengthOf(out.kind == WaterCompartmentKind::OpenCorridor);
  out.areaM2 = ringAreaM2(*ctx.q, out.boundary);
  out.widthM = st.width;
  out.lengthM = st.length;
  out.elongation = st.elongation;
  out.confidence = st.confidence;
  out.interior = st.interior;
}

// An isobath may end on the shore, touch it or run along it: what lies inside is then reported as a barrier or a
// hole. A hard edge with points on both sides of the bank crosses it, and the pair has no definite interior.
bool banksCrossNoShore(const DetectionContext &ctx, const std::vector<Point> &ring)
{
  const RingRegion region(ring);
  for (std::size_t i = 0; i < ring.size(); ++i)
  {
    const Point a = ring[i];
    const Point b = ring[(i + 1) % ring.size()];
    const auto crosses = [&](std::size_t k)
    {
      const Segment &s = ctx.hard->segs[k];
      return segmentsTouch(a, b, s.a, s.b) && region.entered(s.a, s.b) && region.left(s.a, s.b);
    };
    if (ctx.hard->index.anyAlong(a, b, crosses))
    {
      return false;
    }
  }
  return true;
}

struct CorridorPair
{
  const std::vector<FeatureLine> *lines = nullptr;
  std::size_t first = 0;
  std::size_t second = 0;
};

// The banks must be consecutive lines of their level: a third open line of that level between them, or
// across an open end, means the pair spans a channel and a ridge at once.
bool banksConsecutive(const CorridorPair &pair, const std::vector<Point> &ring)
{
  const GridBox ringBox = boxOfRing(ring);
  const RingRegion region(ring);
  for (std::size_t k = 0; k < pair.lines->size(); ++k)
  {
    const FeatureLine &line = (*pair.lines)[k];
    if (k == pair.first || k == pair.second || line.closed || line.level != (*pair.lines)[pair.first].level)
    {
      continue;
    }
    for (std::size_t i = 0; i + 1 < line.pts.size(); ++i)
    {
      if (boxesOverlap(ringBox, boxOf(line.pts[i], line.pts[i + 1])) && region.entered(line.pts[i], line.pts[i + 1]))
      {
        return false;
      }
    }
  }
  return true;
}

DepareEdges indexDepareEdges(const SparseChart &chart)
{
  DepareEdges out;
  for (std::size_t d = 0; d < chart.depare.size(); ++d)
  {
    for (const Segment &s : chart.depare[d].boundary)
    {
      out[endpointKey(s.a, s.b)].push_back(static_cast<int>(d));
    }
  }
  return out;
}

// Metres of bank bordered by a deeper or a shallower depth area, or numbers of interior soundings.
struct DepthVotes
{
  double deeper = 0.0;
  double shallower = 0.0;
};

// Depth ranges that border the bank from inside the ring. The ring is counter-clockwise, so its interior
// is left of every edge; the first shared edge fixes the side of a depth area for the whole bank.
void voteBankDepare(const DetectionContext &ctx, const FeatureLine &bank, bool alongRing, DepthVotes &votes)
{
  std::map<int, bool> inside;
  for (std::size_t i = 0; i + 1 < bank.pts.size(); ++i)
  {
    const auto it = ctx.depare->find(endpointKey(bank.pts[i], bank.pts[i + 1]));
    if (it == ctx.depare->end())
    {
      continue;
    }
    const Point a = alongRing ? bank.pts[i] : bank.pts[i + 1];
    const Point b = alongRing ? bank.pts[i + 1] : bank.pts[i];
    for (const int d : it->second)
    {
      const DeparePolygon &area = ctx.chart->depare[static_cast<std::size_t>(d)];
      const auto known = inside.find(d);
      const bool left = known != inside.end() ? known->second : areaLeftOfEdge(area.boundary, a, b);
      inside.emplace(d, left);
      if (left)
      {
        const double length = worldDist(*ctx.q, a, b);
        votes.deeper += area.zmin >= bank.level ? length : 0.0;
        votes.shallower += area.zmax <= bank.level ? length : 0.0;
      }
    }
  }
}

void voteInteriorSoundings(const SparseChart &chart, const CorridorGeometry &geom, DepthVotes &votes)
{
  const GridBox ringBox = boxOfRing(geom.ring);
  const RingRegion region(geom.ring);
  for (const Sounding &s : chart.soundings)
  {
    if (inBox(ringBox, s.pos) && region.side(s.pos) == RingSide::Inside)
    {
      votes.deeper += s.depth > geom.first.level ? 1.0 : 0.0;
      votes.shallower += s.depth < geom.first.level ? 1.0 : 0.0;
    }
  }
}

// The depth areas along the banks decide by the length of bank they border, soundings by their number where no
// area borders a bank. A ridge is shallower along most of its banks and is not a channel. A channel with one
// shallow patch stays, but says so: the patch may close it.
CorridorInterior classifyInterior(const DetectionContext &ctx, const CorridorGeometry &geom)
{
  DepthVotes votes;
  voteBankDepare(ctx, geom.first, true, votes);
  voteBankDepare(ctx, geom.second, false, votes);
  const bool byArea = votes.deeper + votes.shallower > 0.0;
  if (!byArea)
  {
    voteInteriorSoundings(*ctx.chart, geom, votes);
  }
  if (votes.shallower >= votes.deeper)
  {
    return votes.shallower > 0.0 ? CorridorInterior::Shallower : CorridorInterior::Unknown;
  }
  return votes.shallower > 0.0 ? CorridorInterior::Mixed : CorridorInterior::Deeper;
}

// Two parallel isobaths that merely run off the chart are a shelf as readily as a channel, so without
// depth evidence the ends must lie inside the charted extent.
bool interiorAdmissible(const DetectionContext &ctx, const Frame &frame, const CorridorPair &pair,
                        const CorridorStats &st)
{
  if (st.interior == CorridorInterior::Unknown)
  {
    return corridorFramePasses(ctx, frame, (*pair.lines)[pair.first], (*pair.lines)[pair.second]);
  }
  return st.interior != CorridorInterior::Shallower;
}

bool corridorCompartment(const DetectionContext &ctx, const Frame &frame, const CorridorPair &pair, CorridorStats &st,
                         WaterCompartment &out)
{
  CorridorGeometry geom;
  if (!canonicalCorridorGeometry((*pair.lines)[pair.first], (*pair.lines)[pair.second], st.reverseSecond, geom) ||
      !corridorClosuresClear(ctx, geom) || !banksCrossNoShore(ctx, geom.ring) || !banksConsecutive(pair, geom.ring))
  {
    return false;
  }
  st.interior = classifyInterior(ctx, geom);
  if (!interiorAdmissible(ctx, frame, pair, st))
  {
    return false;
  }
  fillCorridorCompartment(ctx, st, geom, out);
  return true;
}

bool contourEntersRing(const SparseChart &chart, const RingRegion &region, const GridBox &ringBox)
{
  for (const Contour &c : chart.contours)
  {
    for (const Segment &s : c.segments)
    {
      if (boxesOverlap(ringBox, boxOf(s.a, s.b)) && region.entered(s.a, s.b))
      {
        return true;
      }
    }
  }
  return false;
}

CompartmentEvidence classifyEvidence(const SparseChart &chart, const RingRegion &region, const GridBox &ringBox)
{
  if (contourEntersRing(chart, region, ringBox))
  {
    return CompartmentEvidence::ContourEvidence;
  }
  for (const Sounding &s : chart.soundings)
  {
    if (inBox(ringBox, s.pos) && region.side(s.pos) == RingSide::Inside)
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
  RingRegion region;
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
        out.push_back({CompartmentBoundarySource::LandArea, static_cast<int>(i), ring, RingRegion(ring)});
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
      out.push_back({wallSource(wall.type), static_cast<int>(i), ring, RingRegion(ring)});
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

// Land inside the compartment: free islands and land attached to its boundary. One shoreline may be charted both as
// LNDARE and as a closed coastline, and an island may carry a lake ring; only the outermost ring of each island is a
// hole.
std::vector<const IndexedRing *> holesInside(const std::vector<IndexedRing> &rings, const RingRegion &region,
                                             const GridBox &box)
{
  std::vector<const IndexedRing *> out;
  for (const IndexedRing &ring : rings)
  {
    if (!boxesOverlap(box, boxOfRing(ring.ring)) || !region.contains(ring.ring) ||
        std::any_of(out.begin(), out.end(), [&](const IndexedRing *h) { return h->region.contains(ring.ring); }))
    {
      continue;
    }
    out.erase(
        std::remove_if(out.begin(), out.end(), [&](const IndexedRing *h) { return ring.region.contains(h->ring); }),
        out.end());
    out.push_back(&ring);
  }
  return out;
}

// Every charted shore edge once: walls first, then land edges that no wall repeats. The two lists run in
// parallel; a wall on a land boundary carries the land area as well.
struct ShoreSource
{
  std::vector<ShoreEdge> edges;
  std::vector<EdgeRef> refs;
  std::map<Key, std::size_t> known;

  void add(const EdgeRef &ref, int landArea)
  {
    const auto [it, fresh] = known.emplace(endpointKey(ref.a, ref.b), edges.size());
    if (fresh)
    {
      edges.push_back({ref.a, ref.b, landArea < 0, landArea});
      refs.push_back(ref);
    }
    else if (edges[it->second].landArea < 0)
    {
      edges[it->second].landArea = landArea;
    }
  }
};

CompartmentBoundarySource shoreSource(const SparseChart &chart, std::size_t line)
{
  return line < chart.walls.size() ? wallSource(chart.walls[line].type) : CompartmentBoundarySource::LandArea;
}

int shoreObject(const SparseChart &chart, std::size_t line)
{
  return static_cast<int>(line < chart.walls.size() ? line : line - chart.walls.size());
}

// The charted lines of the shore: the walls, then the boundaries of the land areas.
std::vector<std::vector<Segment>> shoreLines(const SparseChart &chart)
{
  std::vector<std::vector<Segment>> out(chart.walls.size() + chart.land.size());
  for (std::size_t w = 0; w < chart.walls.size(); ++w)
  {
    const std::vector<Point> &line = chart.walls[w].line;
    for (std::size_t e = 0; e + 1 < line.size(); ++e)
    {
      out[w].push_back({line[e], line[e + 1]});
    }
  }
  std::transform(chart.land.begin(), chart.land.end(), out.begin() + static_cast<std::ptrdiff_t>(chart.walls.size()),
                 [](const LandArea &land) { return land.boundary; });
  return out;
}

ShoreSource collectShore(const SparseChart &chart, const std::vector<CrossingShore> &leftOut = {})
{
  const std::vector<std::vector<Segment>> lines = shoreLines(chart);
  ShoreSource out;
  for (std::size_t l = 0; l < lines.size(); ++l)
  {
    if (std::any_of(leftOut.begin(), leftOut.end(),
                    [&](const CrossingShore &c) { return c.line == static_cast<int>(l); }))
    {
      continue;
    }
    const CompartmentBoundarySource source = shoreSource(chart, l);
    const int object = shoreObject(chart, l);
    for (std::size_t e = 0; e < lines[l].size(); ++e)
    {
      out.add({source, object, static_cast<int>(e), false, lines[l][e].a, lines[l][e].b},
              source == CompartmentBoundarySource::LandArea ? object : -1);
    }
  }
  return out;
}

struct Interior
{
  const RingRegion &region;
  GridBox box;
  bool isobathBanks = false;
};

// Hard edges inside the ring that belong to no hole. An isobath bank may repeat a shoreline: that edge
// lies on the boundary without being a part of it, so it is reported as well.
std::vector<EdgeRef> barrierEdges(const ShoreSource &shore, const Interior &in,
                                  const std::vector<const IndexedRing *> &holes)
{
  std::vector<EdgeRef> out;
  std::copy_if(shore.refs.begin(), shore.refs.end(), std::back_inserter(out),
               [&](const EdgeRef &e)
               {
                 return boxesOverlap(in.box, boxOf(e.a, e.b)) &&
                        (in.region.entered(e.a, e.b) || (in.isobathBanks && !in.region.left(e.a, e.b))) &&
                        std::all_of(holes.begin(), holes.end(),
                                    [&](const IndexedRing *h) { return h->region.left(e.a, e.b); });
               });
  return out;
}

bool pointsBefore(const std::vector<Point> &a, const std::vector<Point> &b)
{
  return std::lexicographical_compare(a.begin(), a.end(), b.begin(), b.end(),
                                      [](Point p, Point q) { return p.x != q.x ? p.x < q.x : p.y < q.y; });
}

std::vector<CompartmentBarrier> barriersOf(const std::vector<EdgeRef> &edges)
{
  std::vector<CompartmentBarrier> out;
  for (const EdgeRef &e : edges)
  {
    const bool follows = !out.empty() && out.back().part.source == e.source &&
                         out.back().part.objectIndex == e.object && out.back().part.edgeEnd + 1 == e.edge &&
                         out.back().line.back() == e.a;
    if (!follows)
    {
      out.push_back({{e.source, e.object, e.edge, e.edge, false}, {e.a}});
    }
    out.back().part.edgeEnd = e.edge;
    out.back().line.push_back(e.b);
  }
  std::sort(out.begin(), out.end(),
            [](const CompartmentBarrier &a, const CompartmentBarrier &b) { return pointsBefore(a.line, b.line); });
  return out;
}

// Hard lines inside the compartment, joined where they share a vertex. A piece that meets the boundary in two
// separate places cuts the water: a breakwater from shore to shore, land across the bay.
class InnerPieces
{
public:
  explicit InnerPieces(const RingRegion &region) : region_(&region) {}

  void add(Point a, Point b)
  {
    const std::size_t root = find(vertex(b));
    parent_[root] = find(vertex(a));
    if (!region_->entered(a, b) && !region_->left(a, b))
    {
      alongBoundary_.push_back(vertex(a));
    }
  }

  // Contacts of a piece = its vertices on the boundary, less the edges that join two of them along it.
  [[nodiscard]] bool divides()
  {
    std::map<std::size_t, int> contacts;
    for (const auto &[at, v] : ids_)
    {
      contacts[find(v)] += region_->side({at.first, at.second}) == RingSide::Boundary ? 1 : 0;
    }
    for (const std::size_t v : alongBoundary_)
    {
      --contacts[find(v)];
    }
    return std::any_of(contacts.begin(), contacts.end(), [](const auto &c) { return c.second >= 2; });
  }

private:
  std::size_t vertex(Point p)
  {
    const auto [it, fresh] = ids_.emplace(std::make_pair(p.x, p.y), parent_.size());
    if (fresh)
    {
      parent_.push_back(parent_.size());
    }
    return it->second;
  }

  std::size_t find(std::size_t v)
  {
    while (parent_[v] != v)
    {
      v = parent_[v] = parent_[parent_[v]];
    }
    return v;
  }

  const RingRegion *region_;
  std::map<std::pair<std::int64_t, std::int64_t>, std::size_t> ids_;
  std::vector<std::size_t> parent_;
  std::vector<std::size_t> alongBoundary_;
};

bool waterIsDivided(const RingRegion &region, const WaterCompartment &comp)
{
  if (comp.barriers.empty() &&
      std::none_of(comp.holes.begin(), comp.holes.end(), [](const CompartmentHole &h) { return h.attached; }))
  {
    return false;
  }
  InnerPieces pieces(region);
  for (const CompartmentHole &h : comp.holes)
  {
    for (std::size_t i = 0; i < h.ring.size(); ++i)
    {
      pieces.add(h.ring[i], h.ring[(i + 1) % h.ring.size()]);
    }
  }
  for (const CompartmentBarrier &b : comp.barriers)
  {
    for (std::size_t i = 0; i + 1 < b.line.size(); ++i)
    {
      pieces.add(b.line[i], b.line[i + 1]);
    }
  }
  return pieces.divides();
}

// Everything solid inside the boundary becomes explicit: islands and attached land as holes, piers and other
// loose hard lines as barriers. Nothing of this kind removes a compartment or a junction.
struct SolidLines
{
  std::vector<IndexedRing> rings;
  ShoreSource shore;
  const Quantizer *q = nullptr;

  template <typename Water> void report(const Interior &in, Water &out) const
  {
    const std::vector<const IndexedRing *> holes = holesInside(rings, in.region, in.box);
    for (const IndexedRing *h : holes)
    {
      out.holes.push_back({h->source, h->object, h->ring, in.region.boundaryTouches(h->ring)});
      out.areaM2 -= ringAreaM2(*q, h->ring);
    }
    std::sort(out.holes.begin(), out.holes.end(),
              [](const CompartmentHole &a, const CompartmentHole &b) { return pointsBefore(a.ring, b.ring); });
    out.barriers = barriersOf(barrierEdges(shore, in, holes));
  }
};

void describeInterior(const SparseChart &chart, const Quantizer &q, WaterCompartmentSet &result)
{
  const SolidLines solid{holeRings(chart), collectShore(chart), &q};
  for (WaterCompartment &comp : result.compartments)
  {
    const RingRegion region(comp.boundary);
    const GridBox box = boxOfRing(comp.boundary);
    solid.report({region, box, comp.mechanism == CompartmentMechanism::ContourCorridor}, comp);
    comp.divided = waterIsDivided(region, comp);
    comp.evidence = classifyEvidence(chart, region, box);
    result.compartmentsWithBarriers += comp.barriers.empty() ? 0 : 1;
  }
  for (WaterJunction &junction : result.junctions)
  {
    if (!junction.boundary.empty())
    {
      const RingRegion region(junction.boundary);
      solid.report({region, boxOfRing(junction.boundary)}, junction);
    }
  }
}

struct CompartmentRegion
{
  RingRegion region;
  GridBox box;
  __int128 twiceArea = 0;
};

std::vector<CompartmentRegion> regionsOf(const std::vector<WaterCompartment> &comps)
{
  std::vector<CompartmentRegion> out;
  for (const WaterCompartment &c : comps)
  {
    out.push_back({RingRegion(c.boundary), boxOfRing(c.boundary), ringTwiceArea(c.boundary)});
  }
  return out;
}

// Parent = the smallest compartment whose closed region contains the whole child region, decided exactly.
void assignHierarchy(const std::vector<CompartmentRegion> &regions, std::vector<WaterCompartment> &comps)
{
  for (std::size_t c = 0; c < comps.size(); ++c)
  {
    __int128 bestArea = 0;
    for (std::size_t p = 0; p < comps.size(); ++p)
    {
      const __int128 area = regions[p].twiceArea;
      if (area > regions[c].twiceArea && (comps[c].parent < 0 || area < bestArea) &&
          boxesOverlap(regions[p].box, regions[c].box) && regions[p].region.contains(comps[c].boundary))
      {
        comps[c].parent = comps[p].id;
        bestArea = area;
      }
    }
    if (comps[c].parent >= 0)
    {
      comps[static_cast<std::size_t>(comps[c].parent)].children.push_back(comps[c].id);
    }
  }
}

// What tells a cove in the bank of a river, or a small bay in a large one, from a bay of the open coast. A parent
// names only the smallest compartment around; a bay may lie in a reach and in other bays at the same time.
void describeSurroundings(const std::vector<CompartmentRegion> &regions, std::vector<WaterCompartment> &comps)
{
  for (std::size_t c = 0; c < comps.size(); ++c)
  {
    if (comps[c].kind != WaterCompartmentKind::Embayment)
    {
      continue;
    }
    for (std::size_t p = 0; p < comps.size(); ++p)
    {
      const bool bay = comps[p].kind == WaterCompartmentKind::Embayment;
      const bool wanted = bay || comps[p].mechanism == CompartmentMechanism::OppositeShores;
      if (!wanted || regions[p].twiceArea <= regions[c].twiceArea || !boxesOverlap(regions[p].box, regions[c].box) ||
          !regions[p].region.contains(comps[c].boundary))
      {
        continue;
      }
      if (bay)
      {
        ++comps[c].baysAround;
        comps[c].widthShare = std::max(comps[c].widthShare, comps[c].widthM / comps[p].widthM);
      }
      else if (comps[c].insideReach < 0 ||
               regions[p].twiceArea < regions[static_cast<std::size_t>(comps[c].insideReach)].twiceArea)
      {
        comps[c].insideReach = comps[p].id;
      }
    }
  }
}

// Siblings that share boundary, such as two arms of a fork meeting at the dividing spur.
void assignAdjacency(const std::vector<CompartmentRegion> &regions, std::vector<WaterCompartment> &comps)
{
  for (std::size_t i = 0; i < comps.size(); ++i)
  {
    for (std::size_t j = i + 1; j < comps.size(); ++j)
    {
      if (comps[i].parent == comps[j].parent && boxesOverlap(regions[i].box, regions[j].box) &&
          regions[i].region.boundaryTouches(comps[j].boundary))
      {
        comps[i].adjacent.push_back(comps[j].id);
        comps[j].adjacent.push_back(comps[i].id);
      }
    }
  }
}

// An island coast has no ends. Its lexicographically smallest vertex lies on the convex hull, so no bay
// interior passes over it and the chain can be opened there.
void openAtHullVertex(FeatureLine &line)
{
  const auto smallest = std::min_element(line.pts.begin(), line.pts.end() - 1,
                                         [](Point a, Point b) { return a.x != b.x ? a.x < b.x : a.y < b.y; });
  const auto shift = smallest - line.pts.begin();
  line.pts.pop_back();
  std::rotate(line.pts.begin(), line.pts.begin() + shift, line.pts.end());
  std::rotate(line.refs.begin(), line.refs.begin() + shift, line.refs.end());
  line.pts.push_back(line.pts.front());
}

bool prepareCoastChain(const DetectionContext &ctx, std::vector<FeatureLine> &walls, std::size_t index,
                       WaterCompartmentSet &result, CoastChainWork &work)
{
  if (walls[index].pts.size() < 3)
  {
    return false;
  }
  work.side = inferWaterSide(ctx, walls[index]);
  if (work.side.score == 0)
  {
    ++result.chainsWithoutWaterSideEvidence;
    return false;
  }
  if (!work.side.waterLeft)
  {
    walls[index] = reversedLine(walls[index]);
  }
  if (walls[index].closed)
  {
    openAtHullVertex(walls[index]);
  }
  work.line = walls[index];
  work.chain = static_cast<int>(index);
  work.simple = chainIsSimple(work.line);
  // The finest window is half the smallest depth that counts: the shore of a bay is at least twice as long as
  // the bay is deep, so no shorter window can reveal another one.
  const GridMetric metric{1.0 / ctx.q->scaleX(), 1.0 / ctx.q->scaleY()};
  const double finest = 0.5 * ctx.params->minIndentDepthDetails * ctx.detail;
  work.headlands = findHeadlands(work.line.pts, metric, {ctx.params->minHeadlandTurnDeg, finest});
  work.turn.emplace(work.line.pts, metric);
  return !work.headlands.empty();
}

using VertexPairs = std::set<std::pair<int, int>>;

void addPairsWithin(const std::vector<int> &headlands, const std::vector<double> &arc, double reachM, VertexPairs &out)
{
  for (std::size_t i = 0; i < headlands.size(); ++i)
  {
    const double from = arc[static_cast<std::size_t>(headlands[i])];
    for (std::size_t j = i + 1; j < headlands.size() && arc[static_cast<std::size_t>(headlands[j])] - from <= reachM;
         ++j)
    {
      out.emplace(headlands[i], headlands[j]);
    }
  }
}

// Fine windows see every jag of the coast, but only as sides of bays of their own size; larger bays show in the
// coarser windows as well. So the shore between two headlands of a fine window is at most sixteen windows long.
VertexPairs headlandPairs(const DetectionContext &ctx, const CoastChainWork &work)
{
  constexpr double kFineReach = 16.0;
  const double coarse = 2.0 * ctx.params->minIndentDepthDetails * ctx.detail;
  const std::vector<double> arc = cumulativeLengths(work.line, *ctx.q);
  std::set<int> prominent;
  VertexPairs out;
  for (const HeadlandLevel &level : work.headlands)
  {
    if (level.windowM < coarse)
    {
      addPairsWithin(level.vertices, arc, kFineReach * level.windowM, out);
    }
    else
    {
      prominent.insert(level.vertices.begin(), level.vertices.end());
    }
  }
  addPairsWithin({prominent.begin(), prominent.end()}, arc, std::numeric_limits<double>::infinity(), out);
  return out;
}

void appendCoastPairs(const DetectionContext &ctx, const CoastChainWork &work, std::vector<CoastCand> &candidates,
                      int &rejected)
{
  for (const auto &[start, end] : headlandPairs(ctx, work))
  {
    CoastCand cand;
    cand.chain = work.chain;
    cand.start = start;
    cand.end = end;
    cand.certain = work.side.certain;
    if (evaluateCoastPair(ctx, work, cand))
    {
      candidates.push_back(std::move(cand));
    }
    else
    {
      ++rejected;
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
    appendCoastPairs(ctx, work, candidates, result.rejectedCoastPairs);
  }
  return candidates;
}

// The shore of bay `at` with every chosen cove that is narrower than `windowM` closed at its mouth.
std::vector<Point> shoreWithoutCoves(const FeatureLine &line, const std::vector<CoastCand> &chosen, std::size_t at,
                                     double windowM)
{
  const CoastCand &bay = chosen[at];
  std::map<int, int> skip; // from the first vertex of a closed cove to its last one
  for (std::size_t i = 0; i < chosen.size(); ++i)
  {
    const CoastCand &cove = chosen[i];
    if (i != at && cove.chain == bay.chain && cove.start >= bay.start && cove.end <= bay.end && cove.width < windowM)
    {
      int &end = skip[cove.start];
      end = std::max(end, cove.end);
    }
  }
  std::vector<Point> out;
  for (int v = bay.start; v <= bay.end;)
  {
    out.push_back(line.pts[static_cast<std::size_t>(v)]);
    const auto cove = skip.find(v);
    v = cove != skip.end() ? cove->second : v + 1;
  }
  return out;
}

// A cove narrower than the shortest side of a bay is no side of that bay, however far it cuts into the land.
// The chosen bays do not overlap in part, so what is closed does not depend on their order.
void measureTurnsWithoutCoves(const DetectionContext &ctx, const std::vector<FeatureLine> &walls,
                              std::vector<CoastCand> &chosen)
{
  const GridMetric metric{1.0 / ctx.q->scaleX(), 1.0 / ctx.q->scaleY()};
  for (std::size_t i = 0; i < chosen.size(); ++i)
  {
    const double window = ctx.params->sideWindowFrac * chosen[i].width;
    const FeatureLine &line = walls[static_cast<std::size_t>(chosen[i].chain)];
    const std::vector<Point> shore = shoreWithoutCoves(line, chosen, i, window);
    chosen[i].shoreTurnDeg = ShoreTurn(shore, metric).between(0, static_cast<int>(shore.size()) - 1, window);
    chosen[i].marked = chosen[i].shoreTurnDeg >= ctx.params->minShoreTurnDeg;
  }
}

std::vector<WaterCompartment> coastCompartments(const DetectionContext &ctx, std::vector<FeatureLine> &walls,
                                                WaterCompartmentSet &result)
{
  std::vector<CoastCand> candidates = selectCoastCandidates(detectCoastCandidates(ctx, walls, result), *ctx.params);
  measureTurnsWithoutCoves(ctx, walls, candidates);
  std::vector<WaterCompartment> out;
  for (std::size_t i = 0; i < candidates.size(); ++i)
  {
    out.push_back(compartmentFromCoast(ctx, walls[static_cast<std::size_t>(candidates[i].chain)], candidates[i],
                                       static_cast<int>(i)));
  }
  return out;
}

void appendCorridorCompartments(const DetectionContext &ctx, const Frame &frame, const std::vector<FeatureLine> &lines,
                                WaterCompartmentSet &result)
{
  for (std::size_t i = 0; i < lines.size(); ++i)
  {
    for (std::size_t j = i + 1; j < lines.size(); ++j)
    {
      CorridorStats st;
      WaterCompartment comp;
      if (corridorStats(ctx, lines[i], lines[j], st) && corridorCompartment(ctx, frame, {&lines, i, j}, st, comp))
      {
        result.compartments.push_back(std::move(comp));
      }
      result.shallowCorridors += st.interior == CorridorInterior::Shallower ? 1 : 0;
    }
  }
}

CompartmentPoint shorePoint(const WaterReach &reach, const ShoreSource &shore, std::size_t i, CompartmentPointRole role)
{
  const std::size_t n = reach.ring.size();
  const bool ahead = reach.ring[i].shore >= 0;
  const int edge = ahead ? reach.ring[i].shore : reach.ring[(i + n - 1) % n].shore;
  CompartmentPoint out;
  out.pos = reach.ring[i].from;
  out.role = role;
  if (edge >= 0)
  {
    const EdgeRef &ref = shore.refs[static_cast<std::size_t>(edge)];
    out.source = ref.source;
    out.objectIndex = ref.object;
    out.vertexIndex = ref.edge + (ref.a == out.pos || ref.source == CompartmentBoundarySource::LandArea ? 0 : 1);
  }
  return out;
}

void appendReachBoundary(const WaterReach &reach, const ShoreSource &shore, WaterCompartment &out)
{
  std::vector<EdgeRef> refs;
  const auto flush = [&]
  {
    const std::vector<CompartmentBoundarySegment> parts = compressRefs(refs);
    out.boundarySegments.insert(out.boundarySegments.end(), parts.begin(), parts.end());
    refs.clear();
  };
  for (const WaterReach::Edge &edge : reach.ring)
  {
    out.boundary.push_back(edge.from);
    if (edge.shore < 0)
    {
      flush();
      out.boundarySegments.push_back({CompartmentBoundarySource::OpenClosure, -1, -1, -1, false});
      continue;
    }
    refs.push_back(shore.refs[static_cast<std::size_t>(edge.shore)]);
    refs.back().reversed = !(refs.back().a == edge.from);
  }
  flush();
}

// The two ends come first, then the side mouths in ring order.
void appendReachClosures(const WaterReach &reach, const ShoreSource &shore, WaterCompartment &out)
{
  const std::size_t n = reach.ring.size();
  const auto isEnd = [&](std::size_t i)
  { return (reach.farOpen && i + 1 == reach.farEnd) || (reach.nearOpen && i + 1 == n); };
  for (const bool ends : {true, false})
  {
    for (std::size_t i = 0; i < n; ++i)
    {
      if (reach.ring[i].shore < 0 && isEnd(i) == ends)
      {
        const CompartmentPointRole role = ends ? CompartmentPointRole::OpenEnd : CompartmentPointRole::Base;
        const CompartmentPoint a = shorePoint(reach, shore, i, role);
        const CompartmentPoint b = shorePoint(reach, shore, (i + 1) % n, role);
        out.closures.push_back({a, b, ends ? ClosureRole::OpenEnd : ClosureRole::SideMouth});
        out.basePoints.push_back(a);
        out.basePoints.push_back(b);
      }
    }
  }
  if (!reach.farOpen)
  {
    out.headPoints.push_back(shorePoint(reach, shore, reach.farEnd % n, CompartmentPointRole::Head));
  }
  if (!reach.nearOpen)
  {
    out.headPoints.push_back(shorePoint(reach, shore, 0, CompartmentPointRole::Head));
  }
}

WaterCompartment compartmentFromReach(const DetectionContext &ctx, const WaterReach &reach, const ShoreSource &shore)
{
  WaterCompartment out;
  out.mechanism = CompartmentMechanism::OppositeShores;
  appendReachBoundary(reach, shore, out);
  appendReachClosures(reach, shore, out);
  const int split = static_cast<int>(reach.farEnd);
  out.banks = {{0, split - 1}, {split, static_cast<int>(reach.ring.size()) - 1}};
  out.areaM2 = ringAreaM2(*ctx.q, out.boundary);
  out.lengthM = reach.lengthM;
  out.widthM = reach.areaM2 / reach.lengthM;
  out.minWidthM = reach.minWidthM;
  out.maxWidthM = reach.maxWidthM;
  out.elongation = reach.facingLengthM / out.widthM;
  const bool elongated = out.elongation >= ctx.params->minCorridorElongation;
  out.kind = elongated ? WaterCompartmentKind::OpenCorridor : WaterCompartmentKind::FlatPocket;
  out.strength = strengthOf(elongated);
  out.confidence = std::min(1.0, 0.35 + 0.65 * out.elongation / (2.0 * ctx.params->minCorridorElongation));
  return out;
}

// Depth areas mark where the chart has water at all; their depth ranges are not used here.
AreaIndex depthAreaIndex(const SparseChart &chart)
{
  std::vector<AreaIndex::Edge> edges;
  for (std::size_t d = 0; d < chart.depare.size(); ++d)
  {
    for (const Segment &s : chart.depare[d].boundary)
    {
      edges.push_back({s.a, s.b, static_cast<int>(d)});
    }
  }
  return AreaIndex(edges);
}

// `firstReach` is the index of the compartment made from the first reach.
WaterJunction junctionFromReaches(const Quantizer &q, const ReachJunction &met, int firstReach)
{
  WaterJunction out;
  for (const ReachJunction::End &e : met.ends)
  {
    out.ends.push_back({e.reach >= 0 ? firstReach + e.reach : -1, -1, e.through, e.a, e.b});
  }
  std::transform(met.ring.begin(), met.ring.end(), std::back_inserter(out.boundary),
                 [](const WaterReach::Edge &e) { return e.from; });
  out.areaM2 = out.boundary.empty() ? 0.0 : ringAreaM2(q, out.boundary);
  return out;
}

void reportCrossing(const SparseChart &chart, const std::vector<CrossingShore> &crossing, WaterCompartmentSet &result)
{
  std::transform(crossing.begin(), crossing.end(), std::back_inserter(result.rejectedShores),
                 [&](const CrossingShore &c)
                 {
                   const std::size_t line = static_cast<std::size_t>(c.line), by = static_cast<std::size_t>(c.crosses);
                   return RejectedShore{shoreSource(chart, line), shoreObject(chart, line), shoreSource(chart, by),
                                        shoreObject(chart, by)};
                 });
}

WaterReachRules reachRules(const DetectionContext &ctx)
{
  WaterReachRules rules;
  rules.maxBankFlareDeg = ctx.params->maxBankFlareDeg;
  rules.minBranchArcRatio = ctx.params->minBranchArcRatio;
  rules.minForkWidthRatio = ctx.params->minForkWidthRatio;
  rules.minElongation = ctx.params->minPocketElongation;
  rules.minLengthM = ctx.params->minCorridorLengthDetails * ctx.detail;
  rules.smallestIslandM = ctx.detail;
  return rules;
}

void appendReachCompartments(const DetectionContext &ctx, WaterCompartmentSet &result)
{
  const GridMetric metric{1.0 / ctx.q->scaleX(), 1.0 / ctx.q->scaleY()};
  const std::vector<CrossingShore> crossing = findCrossingShores(shoreLines(*ctx.chart), metric);
  const ShoreSource shore = collectShore(*ctx.chart, crossing);
  reportCrossing(*ctx.chart, crossing, result);
  const WaterReachRules rules = reachRules(ctx);
  const AreaIndex depthAreas = depthAreaIndex(*ctx.chart);
  const ChartQueries queries{[&](Point a, Point b) { return closureClear(a, b, *ctx.hard); },
                             [&](Point a, Point b, Point c)
                             { return depthAreas.empty() || depthAreas.holdsCentroid(a, b, c); }};
  const WaterReachSet found = findWaterReaches(shore.edges, metric, rules, queries);
  const int firstReach = static_cast<int>(result.compartments.size());
  for (const WaterReach &reach : found.reaches)
  {
    result.compartments.push_back(compartmentFromReach(ctx, reach, shore));
  }
  for (const ReachJunction &met : found.junctions)
  {
    result.junctions.push_back(junctionFromReaches(*ctx.q, met, firstReach));
  }
  result.unusableReachRings = found.unusableRings;
  result.unlinkedReachEnds = found.unlinkedEnds;
  result.unchartedReaches = found.unchartedReaches;
}

void assignRelations(std::vector<WaterCompartment> &comps)
{
  const std::vector<CompartmentRegion> regions = regionsOf(comps);
  assignHierarchy(regions, comps);
  assignAdjacency(regions, comps);
  describeSurroundings(regions, comps);
}

// Ids follow the geometry, not the order of the blocks in the input file.
void orderByGeometry(WaterCompartmentSet &result)
{
  std::vector<WaterCompartment> &comps = result.compartments;
  for (std::size_t i = 0; i < comps.size(); ++i)
  {
    comps[i].id = static_cast<int>(i);
  }
  std::sort(comps.begin(), comps.end(), [](const WaterCompartment &a, const WaterCompartment &b)
            { return a.mechanism != b.mechanism ? a.mechanism < b.mechanism : pointsBefore(a.boundary, b.boundary); });
  std::vector<int> place(comps.size());
  for (std::size_t i = 0; i < comps.size(); ++i)
  {
    place[static_cast<std::size_t>(comps[i].id)] = static_cast<int>(i);
    comps[i].id = static_cast<int>(i);
  }
  for (WaterJunction &j : result.junctions)
  {
    for (JunctionEnd &e : j.ends)
    {
      e.compartment = e.compartment >= 0 ? place[static_cast<std::size_t>(e.compartment)] : -1;
    }
  }
}

int closureAt(const WaterCompartment &comp, const JunctionEnd &end)
{
  const auto it = std::find_if(comp.closures.begin(), comp.closures.end(), [&](const CompartmentClosure &c)
                               { return endpointKey(c.a.pos, c.b.pos) == endpointKey(end.a, end.b); });
  return it == comp.closures.end() ? -1 : static_cast<int>(it - comp.closures.begin());
}

void linkClosures(WaterJunction &junction, std::vector<WaterCompartment> &comps)
{
  for (JunctionEnd &e : junction.ends)
  {
    if (e.compartment < 0 || e.through)
    {
      continue;
    }
    WaterCompartment &comp = comps[static_cast<std::size_t>(e.compartment)];
    e.closure = closureAt(comp, e);
    if (e.closure >= 0)
    {
      CompartmentClosure &closure = comp.closures[static_cast<std::size_t>(e.closure)];
      closure.junction = junction.id;
      closure.role = closure.role == ClosureRole::OpenEnd ? ClosureRole::Junction : closure.role;
    }
  }
}

// Number the junctions by geometry and let every closure name the junction it opens into.
void linkJunctions(WaterCompartmentSet &result)
{
  const auto key = [](const WaterJunction &j)
  {
    std::vector<Key> ends;
    std::transform(j.ends.begin(), j.ends.end(), std::back_inserter(ends),
                   [](const JunctionEnd &e) { return endpointKey(e.a, e.b); });
    return *std::min_element(ends.begin(), ends.end());
  };
  std::sort(result.junctions.begin(), result.junctions.end(),
            [&](const WaterJunction &a, const WaterJunction &b) { return key(a) < key(b); });
  for (std::size_t i = 0; i < result.junctions.size(); ++i)
  {
    result.junctions[i].id = static_cast<int>(i);
    linkClosures(result.junctions[i], result.compartments);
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
      << " " << c.indentDepthM << " " << c.elongation << " " << c.confidence << " " << static_cast<int>(c.interior)
      << " " << static_cast<int>(c.strength) << " " << c.shoreTurnDeg << " " << c.minWidthM << " " << c.maxWidthM << " "
      << (c.divided ? 1 : 0) << " " << c.insideReach << " " << c.baysAround << " " << c.widthShare << "\n";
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
    out << "CLOSURE " << c.id << " " << static_cast<int>(cl.role) << " " << cl.a.pos.x << " " << cl.a.pos.y << " "
        << cl.b.pos.x << " " << cl.b.pos.y << " " << cl.junction << "\n";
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

void writeBanks(std::ostream &out, const WaterCompartment &c)
{
  for (const CompartmentBank &bank : c.banks)
  {
    out << "BANK " << c.id << " " << bank.first << " " << bank.last << "\n";
  }
}

void writeHoles(std::ostream &out, const char *record, int id, const std::vector<CompartmentHole> &holes)
{
  for (const CompartmentHole &h : holes)
  {
    out << record << " " << id << " " << static_cast<int>(h.source) << " " << h.objectIndex << " " << h.ring.size()
        << " " << (h.attached ? 1 : 0) << "\n";
    for (const Point &p : h.ring)
    {
      out << record << "PT " << id << " " << p.x << " " << p.y << "\n";
    }
  }
}

void writeBarriers(std::ostream &out, const char *record, int id, const std::vector<CompartmentBarrier> &barriers)
{
  for (const CompartmentBarrier &b : barriers)
  {
    out << record << " " << id << " " << static_cast<int>(b.part.source) << " " << b.part.objectIndex << " "
        << b.part.edgeBegin << " " << b.part.edgeEnd << " " << b.line.size() << "\n";
    for (const Point &p : b.line)
    {
      out << record << "PT " << id << " " << p.x << " " << p.y << "\n";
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
  writeBanks(out, c);
  writeHoles(out, "HOLE", c.id, c.holes);
  writeBarriers(out, "BARRIER", c.id, c.barriers);
  writeRelations(out, c);
}

void writeJunction(std::ostream &out, const WaterJunction &j)
{
  out << "JUNCTION " << j.id << " " << j.ends.size() << " " << j.boundary.size() << " " << j.holes.size() << " "
      << j.barriers.size() << " " << j.areaM2 << "\n";
  for (const JunctionEnd &e : j.ends)
  {
    out << "JUNCTIONEND " << j.id << " " << e.compartment << " " << e.closure << " " << e.a.x << " " << e.a.y << " "
        << e.b.x << " " << e.b.y << "\n";
  }
  for (const Point &p : j.boundary)
  {
    out << "JUNCTIONPT " << j.id << " " << p.x << " " << p.y << "\n";
  }
  writeHoles(out, "JUNCTIONHOLE", j.id, j.holes);
  writeBarriers(out, "JUNCTIONBARRIER", j.id, j.barriers);
}

} // namespace

WaterCompartmentSet detectWaterCompartments(const SparseChart &chart, const WaterCompartmentParams &params)
{
  const Quantizer q = quantizerFromChart(chart);
  const double spacing = measureSpacingM(chart, q);
  const double detail = chartExtentM(chart, q) / params.detailsPerExtent;
  WaterCompartmentSet result;
  result.detailM = detail;
  if (!(spacing > 0.0) || !(detail > 0.0))
  {
    return result;
  }
  std::vector<FeatureLine> walls = collectWallLines(chart);
  const std::vector<FeatureLine> contours = collectContourLines(chart);
  const HardLines hard = collectHardLines(chart);
  result.coastChains = static_cast<int>(walls.size());
  result.contourLines = static_cast<int>(contours.size());
  const LandQuery land(chart.land);
  const DepareEdges depare = indexDepareEdges(chart);
  const DetectionContext ctx{&chart, &q, spacing, detail, &hard, &params, &land, &depare};
  result.compartments = coastCompartments(ctx, walls, result);
  const Frame frame = evidenceFrame(chart, q);
  appendCorridorCompartments(ctx, frame, contours, result);
  appendReachCompartments(ctx, result);
  describeInterior(chart, q, result);
  orderByGeometry(result);
  linkJunctions(result);
  assignRelations(result.compartments);
  return result;
}

void writeWaterCompartments(std::ostream &out, const WaterCompartmentSet &result)
{
  out << "# leadline water compartments v4 (#119); integer grid coordinates, metre measures\n";
  out << "SET detailM=" << result.detailM << " compartments=" << result.compartments.size()
      << " junctions=" << result.junctions.size() << " coastChains=" << result.coastChains
      << " noWaterSideEvidence=" << result.chainsWithoutWaterSideEvidence
      << " rejectedCoastPairs=" << result.rejectedCoastPairs << " shallowCorridors=" << result.shallowCorridors
      << " withBarriers=" << result.compartmentsWithBarriers << " unusableReachRings=" << result.unusableReachRings
      << " unlinkedReachEnds=" << result.unlinkedReachEnds << " unchartedReaches=" << result.unchartedReaches
      << " rejectedShores=" << result.rejectedShores.size() << " contourLines=" << result.contourLines << "\n";
  for (const RejectedShore &r : result.rejectedShores)
  {
    out << "REJECTEDSHORE " << static_cast<int>(r.source) << " " << r.objectIndex << " "
        << static_cast<int>(r.crossesSource) << " " << r.crossesObject << "\n";
  }
  const auto precision = out.precision(10);
  for (const WaterCompartment &c : result.compartments)
  {
    writeOneCompartment(out, c);
    writeOneCompartmentDetail(out, c);
  }
  std::for_each(result.junctions.begin(), result.junctions.end(),
                [&](const WaterJunction &j) { writeJunction(out, j); });
  out.precision(precision);
}

} // namespace leadline
