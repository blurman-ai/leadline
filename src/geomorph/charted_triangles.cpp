#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <set>
#include <utility>

#include "geomorph/depth_evidence.h"
#include "interpolate/strip_common.h"

namespace leadline
{

namespace
{

using Vec2 = std::array<double, 2>;
using Key = std::pair<std::int64_t, std::int64_t>;

Vec2 world(const Quantizer &q, Point p) { return {q.toWorldX(p.x), q.toWorldY(p.y)}; }

double dot(Vec2 a, Vec2 b) { return a[0] * b[0] + a[1] * b[1]; }

// The contour interval that holds a depth; past the ladder its nearest one, 0 without two levels.
double intervalAt(const std::vector<double> &levels, double depth)
{
  if (levels.size() < 2)
  {
    return 0.0;
  }
  const auto up = std::upper_bound(levels.begin() + 1, levels.end() - 1, depth);
  return *up - *(up - 1);
}

// A piece of a charted line as a sounding sees it.
struct Bank
{
  double level = 0.0;
  Vec2 towards{}; // from the sounding to the middle of the piece
  Vec2 facing{};  // normal of the piece on the side of the sounding
};

Bank bankSeen(Vec2 from, Vec2 a, Vec2 b, double level)
{
  const Vec2 towards{(a[0] + b[0]) / 2.0 - from[0], (a[1] + b[1]) / 2.0 - from[1]};
  const Vec2 normal{b[1] - a[1], a[0] - b[0]};
  const double sign = dot(normal, towards) > 0.0 ? -1.0 : 1.0;
  return {level, towards, {sign * normal[0], sign * normal[1]}};
}

// Two pieces of one level that face each other: the line turns by more than 90 degrees between them, the limit of #119.
bool haveOppositeBanks(const std::vector<Bank> &banks)
{
  const auto opposite = [](const Bank &a, const Bank &b)
  { return a.level == b.level && dot(a.towards, b.towards) < 0.0 && dot(a.facing, b.facing) < 0.0; };
  return std::any_of(banks.begin(), banks.end(),
                     [&](const Bank &a) {
                       return std::any_of(banks.begin(), banks.end(), [&](const Bank &b) { return opposite(a, b); });
                     });
}

} // namespace

ChartedTriangles::ChartedTriangles(const SparseChart &chart, const TinField &tin, const Dcel &dcel, const Quantizer &q)
{
  setKinds(chart, tin);
  judge(chart, tin, dcel, soundingsInChannels(tin, dcel, q));
  measureGaps(dcel, q);
}

void ChartedTriangles::setKinds(const SparseChart &chart, const TinField &tin)
{
  std::set<Key> sounded;
  std::set<Key> lined;
  for (const Sounding &s : chart.soundings)
  {
    sounded.emplace(s.pos.x, s.pos.y);
  }
  for (const Contour &c : chart.contours)
  {
    for (const Segment &s : c.segments)
    {
      if (!s.restored)
      {
        lined.emplace(s.a.x, s.a.y);
        lined.emplace(s.b.x, s.b.y);
      }
    }
  }
  for (const Point p : tin.ct.mesh.vertices)
  {
    const Kind onLine = lined.contains({p.x, p.y}) ? Kind::Isobath : Kind::Shore;
    kind_.push_back(sounded.contains({p.x, p.y}) ? Kind::Sounding : onLine);
  }
}

// Per vertex: 1 for a sounding with a shore or a branch of one isobath on two opposite sides of it.
std::vector<char> ChartedTriangles::soundingsInChannels(const TinField &tin, const Dcel &dcel, const Quantizer &q) const
{
  const auto levelOf = [&](int v)
  { return kind_[static_cast<std::size_t>(v)] == Kind::Isobath ? tin.depth[static_cast<std::size_t>(v)] : 0.0; };
  std::vector<std::vector<Bank>> seen(kind_.size());
  for (const HalfEdge &e : dcel.halfEdges)
  {
    const HalfEdge &next = dcel.halfEdges[static_cast<std::size_t>(e.next)];
    const int apex = dcel.halfEdges[static_cast<std::size_t>(next.next)].origin;
    if (e.constrained && isSounding(apex) && !isSounding(e.origin) && !isSounding(next.origin))
    {
      const auto at = [&](int v) { return world(q, dcel.vertices[static_cast<std::size_t>(v)]); };
      const double level = std::min(levelOf(e.origin), levelOf(next.origin));
      seen[static_cast<std::size_t>(apex)].push_back(bankSeen(at(apex), at(e.origin), at(next.origin), level));
    }
  }
  std::vector<char> out;
  std::transform(seen.begin(), seen.end(), std::back_inserter(out),
                 [](const std::vector<Bank> &banks) { return static_cast<char>(haveOppositeBanks(banks)); });
  return out;
}

void ChartedTriangles::judge(const SparseChart &chart, const TinField &tin, const Dcel &dcel,
                             const std::vector<char> &inChannel)
{
  const std::vector<double> levels = strip_detail::ladderLevels(chart);
  for (std::size_t f = 0; f < tin.ct.mesh.triangles.size(); ++f)
  {
    const Triangle &t = tin.ct.mesh.triangles[f];
    const std::array<int, 3> v{t.a, t.b, t.c};
    const auto depth = [&](int i) { return tin.depth[static_cast<std::size_t>(i)]; };
    const auto [low, high] = std::minmax({depth(t.a), depth(t.b), depth(t.c)});
    const auto soundings = std::count_if(v.begin(), v.end(), [&](int i) { return isSounding(i); });
    const bool charted =
        std::none_of(v.begin(), v.end(), [&](int i) { return kind_[static_cast<std::size_t>(i)] == Kind::Shore; });
    const bool channel = soundings < 3 && std::any_of(v.begin(), v.end(), [&](int i)
                                                      { return inChannel[static_cast<std::size_t>(i)] != 0; });
    // The side between two vertices of lines is a line, or it crosses from one branch to another.
    const auto crosses = [&](std::size_t k)
    {
      const HalfEdge &e = dcel.halfEdges[3 * f + k];
      return !e.constrained && !isSounding(e.origin) &&
             !isSounding(dcel.halfEdges[static_cast<std::size_t>(e.next)].origin);
    };
    const bool agree = high - low <= intervalAt(levels, (low + high) / 2.0);
    bounded_.push_back(charted && soundings > 0 && agree && !channel && !crosses(0) && !crosses(1) && !crosses(2));
  }
}

std::vector<std::pair<Vec2, Vec2>> ChartedTriangles::chartedPieces(const Dcel &dcel, const Quantizer &q) const
{
  std::vector<std::pair<Vec2, Vec2>> data;
  for (const HalfEdge &e : dcel.halfEdges)
  {
    if (e.constrained)
    {
      const int end = dcel.halfEdges[static_cast<std::size_t>(e.next)].origin;
      data.emplace_back(world(q, dcel.vertices[static_cast<std::size_t>(e.origin)]),
                        world(q, dcel.vertices[static_cast<std::size_t>(end)]));
    }
  }
  for (std::size_t v = 0; v < kind_.size(); ++v)
  {
    if (kind_[v] == Kind::Sounding)
    {
      data.emplace_back(world(q, dcel.vertices[v]), world(q, dcel.vertices[v]));
    }
  }
  return data;
}

void ChartedTriangles::measureGaps(const Dcel &dcel, const Quantizer &q)
{
  SegmentIndex index;
  index.build(chartedPieces(dcel, q));
  const auto freeWidth = [&](Vec2 a, Vec2 b)
  {
    const Vec2 middle{(a[0] + b[0]) / 2.0, (a[1] + b[1]) / 2.0};
    Vec2 nearest = middle;
    (void)index.nearest(middle, nearest);
    return 2.0 * std::hypot(nearest[0] - middle[0], nearest[1] - middle[1]);
  };
  gapM_.assign(bounded_.size(), 0.0);
  for (const HalfEdge &e : dcel.halfEdges)
  {
    const int end = dcel.halfEdges[static_cast<std::size_t>(e.next)].origin;
    double &gap = gapM_[static_cast<std::size_t>(e.face)];
    gap = e.constrained ? gap
                        : std::max(gap, freeWidth(world(q, dcel.vertices[static_cast<std::size_t>(e.origin)]),
                                                  world(q, dcel.vertices[static_cast<std::size_t>(end)])));
  }
}

} // namespace leadline
