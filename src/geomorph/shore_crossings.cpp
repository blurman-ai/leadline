#include "geomorph/shore_crossings.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <numeric>
#include <set>
#include <tuple>
#include <utility>

#include "geomorph/segment_index.h"
#include "predicates.h"

namespace leadline
{

namespace
{

bool crossProperly(const Segment &s, const Segment &t)
{
  return orient2d(s.a, s.b, t.a) * orient2d(s.a, s.b, t.b) < 0 && orient2d(t.a, t.b, s.a) * orient2d(t.a, t.b, s.b) < 0;
}

struct ShoreLink
{
  Segment seg;
  int line = -1;
};

std::vector<ShoreLink> linksOf(const std::vector<std::vector<Segment>> &lines)
{
  std::vector<ShoreLink> out;
  for (std::size_t i = 0; i < lines.size(); ++i)
  {
    std::transform(lines[i].begin(), lines[i].end(), std::back_inserter(out),
                   [&](const Segment &s) { return ShoreLink{s, static_cast<int>(i)}; });
  }
  return out;
}

// Per line: the lines it crosses, itself included.
std::vector<std::set<int>> crossedLines(const std::vector<std::vector<Segment>> &lines)
{
  const std::vector<ShoreLink> links = linksOf(lines);
  std::vector<std::pair<Point, Point>> ends;
  std::transform(links.begin(), links.end(), std::back_inserter(ends),
                 [](const ShoreLink &l) { return std::make_pair(l.seg.a, l.seg.b); });
  SegmentIndex index;
  index.build(ends);
  std::vector<std::set<int>> out(lines.size());
  for (const ShoreLink &link : links)
  {
    const auto collect = [&](std::size_t other)
    {
      if (crossProperly(link.seg, links[other].seg))
      {
        out[static_cast<std::size_t>(link.line)].insert(links[other].line);
      }
      return false; // go on with the next one
    };
    static_cast<void>(index.anyAlong(link.seg.a, link.seg.b, collect));
  }
  return out;
}

using Rank = std::tuple<double, std::int64_t, std::int64_t, std::int64_t, std::int64_t>;

// The longest line first; lines of the same length by their extent.
Rank rankOf(const std::vector<Segment> &line, const GridMetric &metric)
{
  if (line.empty())
  {
    return {};
  }
  double length = 0.0;
  Point low = line.front().a;
  Point high = low;
  for (const Segment &s : line)
  {
    length += metric.distance(s.a, s.b);
    low = {std::min({low.x, s.a.x, s.b.x}), std::min({low.y, s.a.y, s.b.y})};
    high = {std::max({high.x, s.a.x, s.b.x}), std::max({high.y, s.a.y, s.b.y})};
  }
  return {-length, low.x, low.y, high.x, high.y};
}

} // namespace

std::vector<CrossingShore> findCrossingShores(const std::vector<std::vector<Segment>> &lines, const GridMetric &metric)
{
  const std::vector<std::set<int>> crossed = crossedLines(lines);
  std::vector<Rank> rank;
  std::transform(lines.begin(), lines.end(), std::back_inserter(rank),
                 [&](const std::vector<Segment> &line) { return rankOf(line, metric); });
  std::vector<int> order(lines.size());
  std::iota(order.begin(), order.end(), 0);
  std::stable_sort(order.begin(), order.end(),
                   [&](int a, int b) { return rank[static_cast<std::size_t>(a)] < rank[static_cast<std::size_t>(b)]; });
  std::vector<int> kept; // the longest first
  std::vector<CrossingShore> out;
  for (const int line : order)
  {
    const std::set<int> &others = crossed[static_cast<std::size_t>(line)];
    const auto first = std::find_if(kept.begin(), kept.end(), [&](int k) { return others.count(k) != 0; });
    if (others.count(line) == 0 && first == kept.end())
    {
      kept.push_back(line);
      continue;
    }
    out.push_back({line, others.count(line) != 0 ? line : *first});
  }
  std::sort(out.begin(), out.end(), [](const CrossingShore &a, const CrossingShore &b) { return a.line < b.line; });
  return out;
}

} // namespace leadline
