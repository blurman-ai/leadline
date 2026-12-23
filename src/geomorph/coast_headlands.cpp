#include "geomorph/coast_headlands.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <utility>

namespace leadline
{

namespace
{

constexpr double kDegPerRad = 180.0 / 3.14159265358979323846;

class Coast
{
public:
  Coast(const std::vector<Point> &line, const GridMetric &metric)
      : line_(&line), metric_(&metric), closed_(line.size() > 2 && line.front() == line.back())
  {
    arc_.assign(line.size(), 0.0);
    for (std::size_t i = 1; i < line.size(); ++i)
    {
      arc_[i] = arc_[i - 1] + metric.distance(line[i - 1], line[i]);
    }
  }

  [[nodiscard]] double length() const { return arc_.back(); }
  [[nodiscard]] double arc(std::size_t i) const { return arc_[i]; }
  [[nodiscard]] std::size_t size() const { return arc_.size(); }

  // Turn at every vertex over the window, in degrees; negative towards the sea. The ends of an open line have
  // no turn, because one side of the window is empty there.
  [[nodiscard]] std::vector<double> turns(double windowM) const
  {
    std::vector<double> out(size(), 0.0);
    const std::size_t skip = closed_ ? 0 : 1;
    for (std::size_t i = skip; i + skip < size(); ++i)
    {
      const auto [bx, by] = offset(i, at(arc_[i] - windowM));
      const auto [fx, fy] = offset(i, at(arc_[i] + windowM));
      out[i] = std::atan2(by * fx - bx * fy, -(bx * fx + by * fy)) * kDegPerRad;
    }
    return out;
  }

  // Turn between the two links that meet at a vertex.
  [[nodiscard]] std::vector<double> linkTurns() const
  {
    std::vector<double> out(size(), 0.0);
    const std::size_t last = size() - 1;
    for (std::size_t i = closed_ ? 0 : 1; i < (closed_ ? size() : last); ++i)
    {
      const auto [bx, by] = offset(i, {i > 0 ? i - 1 : last - 1, 0.0});
      const auto [fx, fy] = offset(i, {i < last ? i : 0, 1.0});
      out[i] = std::atan2(by * fx - bx * fy, -(bx * fx + by * fy)) * kDegPerRad;
    }
    return out;
  }

private:
  struct Place
  {
    std::size_t edge = 0;
    double t = 0.0;
  };

  [[nodiscard]] Place at(double s) const
  {
    if (closed_)
    {
      s -= std::floor(s / length()) * length();
    }
    s = std::clamp(s, 0.0, length());
    const auto next = std::upper_bound(arc_.begin() + 1, arc_.end() - 1, s);
    const std::size_t edge = static_cast<std::size_t>(next - arc_.begin()) - 1;
    const double link = arc_[edge + 1] - arc_[edge];
    return {edge, link > 0.0 ? (s - arc_[edge]) / link : 0.0};
  }

  [[nodiscard]] std::pair<double, double> offset(std::size_t from, Place to) const
  {
    const Point o = (*line_)[from], a = (*line_)[to.edge], b = (*line_)[to.edge + 1];
    const double x = static_cast<double>(a.x - o.x) + to.t * static_cast<double>(b.x - a.x);
    const double y = static_cast<double>(a.y - o.y) + to.t * static_cast<double>(b.y - a.y);
    return {x * metric_->x, y * metric_->y};
  }

  const std::vector<Point> *line_;
  const GridMetric *metric_;
  bool closed_ = false;
  std::vector<double> arc_;
};

// Most seaward turn within the window around `apex`; equal turns resolve to the first vertex met.
std::size_t sharpestNear(const Coast &coast, const std::vector<double> &turns, std::size_t apex, double windowM)
{
  std::size_t best = apex;
  for (std::size_t k = apex; k > 0 && coast.arc(apex) - coast.arc(k - 1) <= windowM; --k)
  {
    best = turns[k - 1] < turns[best] ? k - 1 : best;
  }
  for (std::size_t k = apex + 1; k < coast.size() && coast.arc(k) - coast.arc(apex) <= windowM; ++k)
  {
    best = turns[k] < turns[best] ? k : best;
  }
  return best;
}

// No vertex within the window turns further seaward. Of equal turns the first along the line counts.
bool isApex(const Coast &coast, const std::vector<double> &turns, std::size_t i, double windowM)
{
  for (std::size_t k = i; k > 0 && coast.arc(i) - coast.arc(k - 1) <= windowM; --k)
  {
    if (turns[k - 1] <= turns[i])
    {
      return false;
    }
  }
  for (std::size_t k = i + 1; k < coast.size() && coast.arc(k) - coast.arc(i) <= windowM; ++k)
  {
    if (turns[k] < turns[i])
    {
      return false;
    }
  }
  return true;
}

// Headlands of the coarsest window computed so far, each followed down to the finest one and there to the
// sharpest corner: two corners closer than a window turn the coast most between them, where there may be a vertex
// or not.
std::vector<int> trackedHeadlands(const Coast &coast, const std::vector<std::vector<double>> &turns,
                                  const std::vector<double> &linkTurns, const HeadlandRules &rules)
{
  const auto windowOf = [&](std::size_t level) { return std::ldexp(rules.finestWindowM, static_cast<int>(level)); };
  const std::size_t top = turns.size() - 1;
  std::vector<int> found;
  for (std::size_t i = 0; i < coast.size(); ++i)
  {
    if (turns[top][i] > -rules.minTurnDeg || !isApex(coast, turns[top], i, windowOf(top)))
    {
      continue;
    }
    std::size_t place = i;
    for (std::size_t level = top; level-- > 0;)
    {
      place = sharpestNear(coast, turns[level], place, windowOf(level));
    }
    found.push_back(static_cast<int>(sharpestNear(coast, linkTurns, place, rules.finestWindowM)));
  }
  std::sort(found.begin(), found.end());
  found.erase(std::unique(found.begin(), found.end()), found.end());
  return found;
}

} // namespace

std::vector<HeadlandLevel> findHeadlands(const std::vector<Point> &line, const GridMetric &metric,
                                         const HeadlandRules &rules)
{
  std::vector<HeadlandLevel> out;
  const Coast coast(line, metric);
  if (line.size() < 3 || !(rules.finestWindowM > 0.0) || !(coast.length() > 0.0))
  {
    return out;
  }
  const std::vector<double> linkTurns = coast.linkTurns();
  std::vector<std::vector<double>> turns;
  for (double window = rules.finestWindowM; out.empty() || window <= 0.5 * coast.length(); window *= 2.0)
  {
    turns.push_back(coast.turns(window));
    out.push_back({window, trackedHeadlands(coast, turns, linkTurns, rules)});
  }
  return out;
}

} // namespace leadline
