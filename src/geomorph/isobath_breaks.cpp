#include "geomorph/isobath_breaks.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <limits>
#include <map>
#include <utility>

namespace leadline
{

namespace
{

using GridKey = std::pair<std::int64_t, std::int64_t>;

GridKey keyOf(Point p) { return {p.x, p.y}; }

class BreakFinder
{
public:
  BreakFinder(const std::vector<ShoreEdge> &lines, const GridMetric &metric) : metric_(metric)
  {
    std::map<GridKey, bool> isobath;
    for (const ShoreEdge &e : lines)
    {
      next_[keyOf(e.a)].push_back(e.b);
      next_[keyOf(e.b)].push_back(e.a);
      isobath[keyOf(e.a)] = isobath[keyOf(e.b)] = e.bothSides;
    }
    for (const auto &[p, neighbours] : next_)
    {
      if (neighbours.size() == 1 && isobath[p])
      {
        loose_.push_back({p.first, p.second});
      }
    }
  }

  [[nodiscard]] std::vector<Segment> find(const HardLines &chartLines) const
  {
    std::vector<std::size_t> nearest;
    std::transform(loose_.begin(), loose_.end(), std::back_inserter(nearest), [&](Point p) { return nearestTo(p); });
    std::vector<Segment> out;
    for (std::size_t i = 0; i < loose_.size(); ++i)
    {
      const std::size_t j = nearest[i];
      if (i < j && j < loose_.size() && nearest[j] == i && runsTowards(loose_[i], loose_[j]) &&
          runsTowards(loose_[j], loose_[i]) && closureClear(loose_[i], loose_[j], chartLines))
      {
        out.push_back({loose_[i], loose_[j]});
      }
    }
    return out;
  }

private:
  // Equal distances go to the end that comes first by place, for both ends alike.
  [[nodiscard]] std::size_t nearestTo(Point p) const
  {
    std::size_t best = loose_.size();
    double bestM = std::numeric_limits<double>::infinity();
    for (std::size_t i = 0; i < loose_.size(); ++i)
    {
      const double d = metric_.distance(p, loose_[i]);
      if (loose_[i] != p && d < bestM)
      {
        best = i;
        bestM = d;
      }
    }
    return best;
  }

  // The line that ends at `end`, seen from one break length back, heads for `other`. A line shorter than the break has
  // no direction to go by.
  [[nodiscard]] bool runsTowards(Point end, Point other) const
  {
    const double gap = metric_.distance(end, other);
    Point back = end;
    Point at = next_.at(keyOf(end)).front();
    double along = metric_.distance(back, at);
    while (along < gap)
    {
      const std::vector<Point> &step = next_.at(keyOf(at));
      if (step.size() != 2 || at == other)
      {
        return false;
      }
      const Point onward = step[0] == back ? step[1] : step[0];
      along += metric_.distance(at, onward);
      back = std::exchange(at, onward);
    }
    const double t = (along - gap) / metric_.distance(back, at);
    const double fx = static_cast<double>(at.x) + t * static_cast<double>(back.x - at.x);
    const double fy = static_cast<double>(at.y) + t * static_cast<double>(back.y - at.y);
    const double ux = (static_cast<double>(end.x) - fx) * metric_.x, uy = (static_cast<double>(end.y) - fy) * metric_.y;
    const double vx = static_cast<double>(other.x - end.x) * metric_.x;
    const double vy = static_cast<double>(other.y - end.y) * metric_.y;
    return ux * vx + uy * vy > std::fabs(ux * vy - uy * vx);
  }

  const GridMetric &metric_;
  std::map<GridKey, std::vector<Point>> next_;
  std::vector<Point> loose_;
};

} // namespace

std::vector<Segment> findIsobathBreaks(const std::vector<ShoreEdge> &lines, const GridMetric &metric,
                                       const HardLines &chartLines)
{
  return BreakFinder(lines, metric).find(chartLines);
}

} // namespace leadline
