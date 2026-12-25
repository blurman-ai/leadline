#include "geomorph/charted_lines.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <limits>
#include <map>

#include "chart_reader.h"
#include "geomorph/ring_topology.h"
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
  return (1.0 - t) * along(p) + t * along(q);
}

} // namespace

ChartedLines::ChartedLines(const SparseChart &chart, const TinField &base)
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
}

bool ChartedLines::clear(Point a, Point b) const
{
  return !index_.anyAlong(a, b, [&](std::size_t i) { return segmentsTouch(a, b, lines_[i].first, lines_[i].second); });
}

bool ChartedLines::goesDown(Point a, Point b, double level) const
{
  return !index_.anyAlong(a, b, [&](std::size_t i)
                          { return depth_[i] <= level && segProperlyCross(a, b, lines_[i].first, lines_[i].second); });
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
  return std::adjacent_find(way.begin(), way.end(), [](const auto &first, const auto &second)
                            { return second.first > first.first + kSame && second.second <= first.second; }) ==
         way.end();
}

bool ChartedLines::staysWet(Point a, Point b) const { return goesDown(a, b, kShore); }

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
