#include "geomorph/charted_lines.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <limits>
#include <map>
#include <set>

#include "chart_reader.h"
#include "geomorph/ring_topology.h"
#include "geomorph/water_faces.h"
#include "predicates.h"
#include "tin_field.h"

namespace leadline
{

namespace
{

constexpr double kShore = -std::numeric_limits<double>::infinity();

std::array<double, 2> between(Point a, Point b, double t)
{
  return {static_cast<double>(a.x) + t * static_cast<double>(b.x - a.x),
          static_cast<double>(a.y) + t * static_cast<double>(b.y - a.y)};
}

// Share of the way from a to b at which the line p-q is met; both ends of a line that runs along the way lie on it.
double crossingAt(Point a, Point b, Point p, Point q)
{
  const auto side = [&](Point r)
  {
    return static_cast<double>(b.x - a.x) * static_cast<double>(r.y - a.y) -
           static_cast<double>(b.y - a.y) * static_cast<double>(r.x - a.x);
  };
  const auto along = [&](Point r)
  {
    return (static_cast<double>(b.x - a.x) * static_cast<double>(r.x - a.x) +
            static_cast<double>(b.y - a.y) * static_cast<double>(r.y - a.y)) /
           (dist(a, b) * dist(a, b));
  };
  const double sp = side(p);
  const double sq = side(q);
  const double t = sp == sq ? 0.5 : sp / (sp - sq);
  return std::clamp((1.0 - t) * along(p) + t * along(q), 0.0, 1.0);
}

// The segment p-q is met by the way from a to b elsewhere than at a or b alone.
bool meets(Point a, Point b, Point p, Point q)
{
  const auto within = [&](Point r) { return r != a && r != b && segmentsTouch(a, b, r, r); };
  const bool along =
      orient2d(a, b, p) == 0 && orient2d(a, b, q) == 0 && segmentsTouch(p, q, a, a) && segmentsTouch(p, q, b, b);
  return segProperlyCross(a, b, p, q) || within(p) || within(q) || along;
}

AreaIndex landOf(const SparseChart &chart)
{
  std::vector<AreaIndex::Edge> edges;
  for (std::size_t area = 0; area < chart.land.size(); ++area)
  {
    for (const Segment &s : chart.land[area].boundary)
    {
      edges.push_back({s.a, s.b, static_cast<int>(area)});
    }
  }
  return AreaIndex(edges);
}

// Shallowest depth that a side of a triangle is charted with: at a sounding, or all along a charted line.
class ToldOnSide
{
public:
  explicit ToldOnSide(const TinField &surface) : onLine_(surface.ct.mesh.vertices.size(), 0)
  {
    for (const ConstraintSegment &c : surface.ct.constrained)
    {
      onLine_[static_cast<std::size_t>(c.u)] = onLine_[static_cast<std::size_t>(c.v)] = 1;
      charted_.insert(std::minmax(c.u, c.v));
    }
  }

  double operator()(std::pair<int, int> side, std::pair<double, double> depth) const
  {
    const bool line = charted_.count(std::minmax(side.first, side.second)) != 0;
    const auto at = [&](int v, double z)
    { return line || onLine_[static_cast<std::size_t>(v)] == 0 ? z : std::numeric_limits<double>::infinity(); };
    return std::min(at(side.first, depth.first), at(side.second, depth.second));
  }

  [[nodiscard]] bool isSounding(int v) const { return onLine_[static_cast<std::size_t>(v)] == 0; }

private:
  std::vector<char> onLine_;
  std::set<std::pair<int, int>> charted_;
};

} // namespace

double surely(double depth) { return std::isinf(depth) ? depth : depth - (0.5 + 0.01 * std::abs(depth)); }

ChartedLines::ChartedLines(const SparseChart &chart, const TinField &base, const TinField &surface)
    : land_(landOf(chart))
{
  for (const ConstraintSegment &c : base.ct.constrained)
  {
    const auto u = static_cast<std::size_t>(c.u);
    const auto v = static_cast<std::size_t>(c.v);
    lines_.emplace_back(base.ct.mesh.vertices[u], base.ct.mesh.vertices[v]);
    depth_.push_back(c.wall ? kShore : std::max(base.depth[u], base.depth[v]));
  }
  for (const LandArea &area : chart.land)
  {
    for (const Segment &s : area.boundary)
    {
      lines_.emplace_back(s.a, s.b);
      depth_.push_back(kShore);
    }
  }
  index_.build(lines_);
  addSides(surface);
  addFaces(surface);
}

void ChartedLines::addSides(const TinField &surface)
{
  const std::vector<std::array<double, 3>> depths = cornerDepths(surface);
  const ToldOnSide told(surface);
  std::map<std::pair<int, int>, std::pair<double, double>> known; // a side has the same depths in both triangles, but
  for (std::size_t f = 0; f < depths.size(); ++f)                 // beside a coast
  {
    const Triangle &t = surface.ct.mesh.triangles[f];
    const std::array<int, 3> v{t.a, t.b, t.c};
    for (std::size_t k = 0; k < 3; ++k)
    {
      const std::size_t next = (k + 1) % 3;
      const auto twin = known.find({v[next], v[k]});
      if (twin != known.end() && twin->second == std::pair{depths[f][next], depths[f][k]})
      {
        continue;
      }
      known.emplace(std::pair{v[k], v[next]}, std::pair{depths[f][k], depths[f][next]});
      sides_.emplace_back(surface.ct.mesh.vertices[static_cast<std::size_t>(v[k])],
                          surface.ct.mesh.vertices[static_cast<std::size_t>(v[next])]);
      sideDepth_.emplace_back(depths[f][k], depths[f][next]);
      sideTold_.push_back(told({v[k], v[next]}, sideDepth_.back()));
    }
  }
  sideIndex_.build(sides_);
}

void ChartedLines::addFaces(const TinField &surface)
{
  const std::vector<std::array<double, 3>> depths = cornerDepths(surface);
  const ToldOnSide told(surface);
  std::vector<std::pair<Point, Point>> boxes;
  for (std::size_t f = 0; f < depths.size(); ++f)
  {
    const Triangle &t = surface.ct.mesh.triangles[f];
    const std::array<int, 3> v{t.a, t.b, t.c};
    Face face{{}, depths[f], std::numeric_limits<double>::infinity()};
    for (std::size_t k = 0; k < 3; ++k)
    {
      face.corner[k] = surface.ct.mesh.vertices[static_cast<std::size_t>(v[k])];
      face.told = told.isSounding(v[k]) ? std::min(face.told, depths[f][k]) : face.told;
    }
    const auto [left, right] = std::minmax({face.corner[0].x, face.corner[1].x, face.corner[2].x});
    const auto [low, high] = std::minmax({face.corner[0].y, face.corner[1].y, face.corner[2].y});
    boxes.emplace_back(Point{left, low}, Point{right, high});
    faces_.push_back(face);
  }
  faceIndex_.build(boxes);
}

std::optional<ChartedLines::Met> ChartedLines::insideAt(Point p) const
{
  std::optional<Met> out;
  static_cast<void>(faceIndex_.anyAlong(
      p, p,
      [&](std::size_t f)
      {
        const auto &[c, z, told] = faces_[f];
        std::array<double, 3> part{}; // twice the area opposite to each corner
        for (std::size_t k = 0; k < 3; ++k)
        {
          const Point a = c[(k + 1) % 3];
          const Point b = c[(k + 2) % 3];
          part[k] = static_cast<double>(b.x - a.x) * static_cast<double>(p.y - a.y) -
                    static_cast<double>(b.y - a.y) * static_cast<double>(p.x - a.x);
          if (!(part[k] > dist(a, b)))
          {
            return false;
          }
        }
        out = Met{1.0, (part[0] * z[0] + part[1] * z[1] + part[2] * z[2]) / (part[0] + part[1] + part[2]), told};
        return true;
      }));
  return out && !std::isnan(out->depth) ? out : std::nullopt;
}

bool ChartedLines::clear(Point a, Point b) const
{
  return !index_.anyAlong(a, b, [&](std::size_t i) { return segmentsTouch(a, b, lines_[i].first, lines_[i].second); });
}

bool ChartedLines::goesDown(Point a, Point b, double level) const
{
  return !index_.anyAlong(a, b, [&](std::size_t i)
                          { return depth_[i] <= level && meets(a, b, lines_[i].first, lines_[i].second); });
}

bool ChartedLines::descends(Point a, Point b, double level) const
{
  if (!goesDown(a, b, level))
  {
    return false;
  }
  constexpr double kSame = 1e-9;     // two sides of one line that meet on the way
  std::map<std::size_t, double> met; // where on the way, per line
  (void)index_.anyAlong(a, b,
                        [&](std::size_t i)
                        {
                          const auto [p, q] = lines_[i];
                          if (segmentsTouch(a, b, p, q))
                          {
                            met.emplace(i, crossingAt(a, b, p, q));
                          }
                          return false;
                        });
  std::vector<std::pair<double, double>> way;
  std::transform(met.begin(), met.end(), std::back_inserter(way),
                 [&](const auto &m) { return std::pair{m.second, depth_[m.first]}; });
  std::sort(way.begin(), way.end());
  return std::adjacent_find(way.begin(), way.end(), [kSame](const auto &first, const auto &second)
                            { return second.first > first.first + kSame && second.second <= first.second; }) ==
         way.end();
}

bool ChartedLines::holds(Point a, Point b, double least) const
{
  return std::isinf(least) ||
         !sideIndex_.anyAlong(a, b,
                              [&](std::size_t i)
                              {
                                const auto [p, q] = sides_[i];
                                if (!segmentsTouch(a, b, p, q))
                                {
                                  return false;
                                }
                                const double t = crossingAt(p, q, a, b);
                                return (1.0 - t) * sideDepth_[i].first + t * sideDepth_[i].second < least;
                              });
}

std::vector<ChartedLines::Met> ChartedLines::sidesMet(Point a, Point b) const
{
  std::vector<Met> way;
  const auto meet = [&](std::size_t i)
  {
    const auto [p, q] = sides_[i];
    if (segmentsTouch(a, b, p, q))
    {
      const double t = crossingAt(p, q, a, b);
      way.push_back({crossingAt(a, b, p, q), (1.0 - t) * sideDepth_[i].first + t * sideDepth_[i].second, sideTold_[i]});
    }
    return false;
  };
  static_cast<void>(sideIndex_.anyAlong(a, b, meet));
  // A side along the way has no crossing; it is met at its ends by others.
  way.erase(std::remove_if(way.begin(), way.end(), [](const Met &m) { return !(m.at > 1e-9) || std::isnan(m.depth); }),
            way.end());
  std::sort(way.begin(), way.end(), [](const Met &x, const Met &y) { return x.at < y.at; });
  return way;
}

ChartedLines::Descent ChartedLines::descent(Point a, Point b, double reached) const
{
  Descent out{reached};
  std::vector<Met> way = sidesMet(a, b);
  if (const std::optional<Met> end = insideAt(b))
  {
    way.push_back(*end);
  }
  for (const Met &m : way)
  {
    if (std::max(m.depth, m.told) < surely(out.reached))
    {
      out.climbs = true;
      return out;
    }
    out.reached = std::max(out.reached, m.depth);
  }
  return out;
}

double ChartedLines::deepestAcross(Point a, Point b) const
{
  double out = -std::numeric_limits<double>::infinity();
  for (const Met &m : sidesMet(a, b))
  {
    out = std::max(out, m.depth);
  }
  return out;
}

bool ChartedLines::keepsOffCoast(Point a, Point b) const { return goesDown(a, b, kShore); }

// A third of the way is a place that no edge of land touches if none is met on the way.
bool ChartedLines::staysWet(Point a, Point b) const
{
  return keepsOffCoast(a, b) && (land_.empty() || a == b || !land_.holdsCentroid(a, b, b));
}

double ChartedLines::distance(const std::array<double, 2> &p) const
{
  std::array<double, 2> on{};
  return index_.nearest(p, on) ? std::hypot(on[0] - p[0], on[1] - p[1]) : 0.0;
}

double ChartedLines::distance(Point p) const { return distance(between(p, p, 0.0)); }

bool ChartedLines::passesBy(Point a, Point p, Point b) const
{
  const double free = distance(between(a, b, 0.5));
  return free > distance(p) && dist(a, b) < 2.0 * free;
}

bool ChartedLines::widensEvenly(Point a, Point b) const
{
  constexpr int kSteps = 8;
  const double first = distance(a);
  const double last = distance(b);
  for (int k = 1; k < kSteps; ++k)
  {
    const double t = static_cast<double>(k) / kSteps;
    if (distance(between(a, b, t)) < (1.0 - t) * first + t * last)
    {
      return false;
    }
  }
  return clear(a, b);
}

Point ChartedLines::middleOf(Point a, Point b) const
{
  constexpr int kSteps = 16;
  double best = 0.5;
  double most = distance(between(a, b, best));
  const auto offer = [&](double t)
  {
    const double d = distance(between(a, b, t));
    if (d > most)
    {
      best = t;
      most = d;
    }
  };
  for (int k = 1; k < kSteps; ++k)
  {
    offer(static_cast<double>(k) / kSteps);
  }
  for (double h = 0.5 / kSteps; h > 1e-3; h *= 0.5)
  {
    const double from = best;
    offer(from - h);
    offer(from + h);
  }
  const std::array<double, 2> p = between(a, b, best);
  return {std::llround(p[0]), std::llround(p[1])};
}

} // namespace leadline
