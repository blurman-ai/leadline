#include "interpolate/line_bend.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace leadline
{

namespace
{

using Vec = std::array<double, 2>;

class ChartedLines
{
public:
  ChartedLines(const std::vector<Vec> &nodesM, const std::vector<ConstraintSegment> &lines)
      : nodes_(&nodesM), next_(nodesM.size())
  {
    for (const ConstraintSegment &c : lines)
    {
      if (!c.wall && length(offset(c.u, c.v)) > 0.0)
      {
        next_[static_cast<std::size_t>(c.u)].push_back(c.v);
        next_[static_cast<std::size_t>(c.v)].push_back(c.u);
      }
    }
  }

  [[nodiscard]] bool passes(int node) const { return next_[static_cast<std::size_t>(node)].size() == 2; }

  [[nodiscard]] Vec bendAt(int node, double reachM) const
  {
    const std::vector<int> &sides = next_[static_cast<std::size_t>(node)];
    const double reach = std::min(reachM, 0.5 * ringLength(node, 2.0 * reachM));
    const Vec a = towards(node, sides[0], reach);
    const Vec b = towards(node, sides[1], reach);
    return {a[0] + b[0], a[1] + b[1]};
  }

private:
  static double length(const Vec &v) { return std::hypot(v[0], v[1]); }

  [[nodiscard]] Vec offset(int from, int to) const
  {
    const Vec &a = (*nodes_)[static_cast<std::size_t>(from)];
    const Vec &b = (*nodes_)[static_cast<std::size_t>(to)];
    return {b[0] - a[0], b[1] - a[1]};
  }

  [[nodiscard]] int after(int from, int node) const
  {
    const std::vector<int> &sides = next_[static_cast<std::size_t>(node)];
    return sides[0] == from ? sides[1] : sides[0];
  }

  // The way round a ring, or `mostM` where the line is no ring or is longer.
  [[nodiscard]] double ringLength(int start, double mostM) const
  {
    int from = start;
    int node = next_[static_cast<std::size_t>(start)][0];
    double gone = length(offset(from, node));
    while (gone < mostM && node != start && passes(node))
    {
      const int to = after(from, node);
      gone += length(offset(node, to));
      from = node;
      node = to;
    }
    return node == start ? std::min(gone, mostM) : mostM;
  }

  // Unit vector from `start` to the place `reachM` along the line that leaves by `node`.
  [[nodiscard]] Vec towards(int start, int node, double reachM) const
  {
    int from = start;
    double left = reachM;
    double side = length(offset(from, node));
    while (side < left && passes(node))
    {
      left -= side;
      const int to = after(from, node);
      from = node;
      node = to;
      side = length(offset(from, node));
    }
    const double t = std::min(1.0, left / side);
    const Vec base = offset(start, from);
    const Vec step = offset(from, node);
    const Vec v{base[0] + t * step[0], base[1] + t * step[1]};
    const double len = length(v);
    return len > 0.0 ? Vec{v[0] / len, v[1] / len} : Vec{0.0, 0.0};
  }

  const std::vector<Vec> *nodes_;
  std::vector<std::vector<int>> next_;
};

} // namespace

std::vector<Vec> lineBends(const std::vector<Vec> &nodesM, const std::vector<ConstraintSegment> &lines,
                           const std::vector<double> &reachM)
{
  const ChartedLines charted(nodesM, lines);
  std::vector<Vec> out(nodesM.size(), {0.0, 0.0});
  for (std::size_t i = 0; i < std::min(out.size(), reachM.size()); ++i)
  {
    if (std::isfinite(reachM[i]) && reachM[i] > 0.0 && charted.passes(static_cast<int>(i)))
    {
      out[i] = charted.bendAt(static_cast<int>(i), reachM[i]);
    }
  }
  return out;
}

} // namespace leadline
