#include "geomorph/shore_turn.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>

namespace leadline
{

namespace
{

constexpr double kDegPerRad = 180.0 / 3.14159265358979323846;

} // namespace

ShoreTurn::ShoreTurn(const std::vector<Point> &line, const GridMetric &metric)
    : line_(line), metric_(metric), arc_(line.size(), 0.0)
{
  for (std::size_t i = 1; i < line.size(); ++i)
  {
    arc_[i] = arc_[i - 1] + metric.distance(line[i - 1], line[i]);
  }
}

// Position at `arcM`, relative to the first vertex of the line. `link` is where the search starts and moves on.
ShoreTurn::Vec ShoreTurn::along(std::size_t &link, double arcM) const
{
  while (link + 2 < arc_.size() && arc_[link + 1] < arcM)
  {
    ++link;
  }
  const Point a = line_[link], b = line_[link + 1];
  const double length = arc_[link + 1] - arc_[link];
  const double t = length > 0.0 ? std::clamp((arcM - arc_[link]) / length, 0.0, 1.0) : 0.0;
  return {(static_cast<double>(a.x - line_.front().x) + t * static_cast<double>(b.x - a.x)) * metric_.x,
          (static_cast<double>(a.y - line_.front().y) + t * static_cast<double>(b.y - a.y)) * metric_.y};
}

// The next place where an end of the window passes a vertex; `last` once there is none before it. `back` and `front`
// are the vertices that each end will pass next.
double ShoreTurn::nextPlace(double at, double windowM, double last, std::size_t &back, std::size_t &front) const
{
  while (arc_[back] <= at && back + 1 < arc_.size())
  {
    ++back;
  }
  while (arc_[front] - windowM <= at && front + 1 < arc_.size())
  {
    ++front;
  }
  const double next = std::min(arc_[back], arc_[front] - windowM);
  return next > at ? std::min(next, last) : last;
}

double ShoreTurn::between(int start, int end, double windowM) const
{
  const double last = arc_[static_cast<std::size_t>(end)] - windowM;
  std::size_t back = static_cast<std::size_t>(start), front = back; // links under the two ends of the window
  std::size_t nextBack = back, nextFront = back;
  std::optional<double> heading;
  double leftmost = 0.0;
  double turn = 0.0;
  for (double at = arc_[back]; at <= last;)
  {
    const Vec a = along(back, at), b = along(front, at + windowM);
    if (a.x != b.x || a.y != b.y)
    {
      const double raw = std::atan2(b.y - a.y, b.x - a.x) * kDegPerRad;
      const double now = heading ? raw + 360.0 * std::round((*heading - raw) / 360.0) : raw;
      leftmost = heading ? std::min(leftmost, now) : now;
      turn = std::max(turn, now - leftmost);
      heading = now;
    }
    at = at < last ? nextPlace(at, windowM, last, nextBack, nextFront) : last + 1.0;
  }
  return turn;
}

} // namespace leadline
