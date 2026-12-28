#include "interpolate/channel_bed_mesh.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <utility>
#include <vector>

#include "geomorph/channel_bed.h"
#include "geomorph/segment_index.h"
#include "interpolate/tension_surface.h"
#include "predicates.h"

namespace leadline
{

namespace
{

bool onSegment(Point a, Point b, Point p)
{
  return orient2d(a, b, p) == 0 && std::min(a.x, b.x) <= p.x && p.x <= std::max(a.x, b.x) &&
         std::min(a.y, b.y) <= p.y && p.y <= std::max(a.y, b.y);
}

class BedInserter
{
public:
  explicit BedInserter(TensionOdtCache &cache) : cache_(cache)
  {
    for (std::size_t i = 0; i < cache.input.nodes.size(); ++i)
    {
      nodeAt_.emplace(keyOf(cache.input.nodes[i]), static_cast<int>(i));
    }
    for (const ConstraintSegment &c : cache.input.constraints)
    {
      charted_.emplace_back(node(c.u), node(c.v));
    }
    index_.build(charted_);
    cache.bedMeshNode.resize(cache.input.nodes.size(), 0);
    cache.bedTarget.resize(cache.input.nodes.size(), std::numeric_limits<double>::quiet_NaN());
    cache.bedMost.resize(cache.input.nodes.size(), std::numeric_limits<double>::quiet_NaN());
  }

  void insert(const ChannelBed &bed)
  {
    int last = -1;
    for (std::size_t i = 0; i < bed.line.size(); ++i)
    {
      const int here = nodeFor(bed, i);
      if (last >= 0)
      {
        join(last, here);
      }
      last = here;
    }
  }

private:
  using Key = std::pair<std::int64_t, std::int64_t>;
  using Line = std::pair<Point, Point>;

  static Key keyOf(Point p) { return {p.x, p.y}; }
  [[nodiscard]] Point node(int i) const { return cache_.input.nodes[static_cast<std::size_t>(i)]; }

  // Node at `p`, new unless the mesh has one there.
  int nodeFor(const ChannelBed &bed, std::size_t at)
  {
    const Point p = bed.line[at];
    const double target = bed.depth[at];
    const auto known = nodeAt_.find(keyOf(p));
    if (known != nodeAt_.end())
    {
      const auto i = static_cast<std::size_t>(known->second);
      cache_.bedMeshNode[i] = 1;
      if (known->second >= cache_.fixedNodes && std::isfinite(target))
      {
        cache_.bedTarget[i] = target; // a free node of the density field; a charted one keeps its depth
        cache_.bedMost[i] = bed.most[at];
        cache_.input.depth[i] = target;
      }
      return known->second;
    }
    const int id = static_cast<int>(cache_.input.nodes.size());
    nodeAt_.emplace(keyOf(p), id);
    cache_.input.nodes.push_back(p);
    cache_.input.depth.push_back(std::isfinite(target) ? target : bed.charted[at]);
    cache_.input.wallNode.push_back(false);
    cache_.bedMeshNode.push_back(1);
    cache_.bedTarget.push_back(target);
    cache_.bedMost.push_back(bed.most[at]);
    ++cache_.freeNodes;
    return id;
  }

  // Line of the chart, or of a bed already placed, that crosses a->b.
  [[nodiscard]] std::optional<Line> obstacle(Point a, Point b) const
  {
    std::optional<Line> found;
    const auto crosses = [&](const Line &l) { return segProperlyCross(a, b, l.first, l.second); };
    const auto take = [&](std::size_t i)
    {
      found = crosses(charted_[i]) ? std::optional<Line>(charted_[i]) : std::nullopt;
      return found.has_value();
    };
    if (index_.anyAlong(a, b, take))
    {
      return found;
    }
    const auto it = std::find_if(placed_.begin(), placed_.end(), crosses);
    return it != placed_.end() ? std::optional<Line>(*it) : std::nullopt;
  }

  void link(int u, int v)
  {
    if (u != v)
    {
      cache_.input.constraints.push_back({u, v, false});
      placed_.emplace_back(node(u), node(v));
    }
  }

  void join(int u, int v)
  {
    const std::optional<Line> across = obstacle(node(u), node(v));
    if (!across)
    {
      link(u, v);
      return;
    }
    for (const Point through : {across->first, across->second})
    {
      if (!obstacle(node(u), through) && !obstacle(through, node(v)))
      {
        const int via = nodeAt_.at(keyOf(through));
        link(u, via);
        link(via, v);
        return;
      }
    }
  }

  TensionOdtCache &cache_;
  std::map<Key, int> nodeAt_;
  std::vector<Line> charted_;
  std::vector<Line> placed_;
  SegmentIndex index_;
};

// A bed may run along a line of the chart; then the triangulation reports the edge twice. It stays a wall if it was
// one.
void mergeRepeated(std::vector<ConstraintSegment> &edges)
{
  std::map<std::pair<int, int>, std::size_t> first;
  std::vector<ConstraintSegment> out;
  for (const ConstraintSegment &c : edges)
  {
    const auto [it, fresh] = first.emplace(std::minmax(c.u, c.v), out.size());
    if (fresh)
    {
      out.push_back(c);
    }
    out[it->second].wall = out[it->second].wall || c.wall;
  }
  edges = std::move(out);
}

std::vector<std::pair<Point, Point>> linksOf(const std::vector<ChannelBed> &beds)
{
  std::vector<std::pair<Point, Point>> links;
  for (const ChannelBed &bed : beds)
  {
    for (std::size_t i = 0; i + 1 < bed.line.size(); ++i)
    {
      links.emplace_back(bed.line[i], bed.line[i + 1]);
    }
  }
  return links;
}

// A free vertex of the mesh on a link of a bed would split it and hold a depth of its own there. The bed has its own
// vertices, so such a vertex goes. Free vertices are the last ones and no constraint names them yet.
void clearLinks(const std::vector<ChannelBed> &beds, TensionOdtCache &cache)
{
  const std::vector<std::pair<Point, Point>> links = linksOf(beds);
  SegmentIndex index;
  index.build(links);
  const auto splits = [&](Point p)
  {
    return index.anyAlong(
        p, p, [&](std::size_t i)
        { return p != links[i].first && p != links[i].second && onSegment(links[i].first, links[i].second, p); });
  };
  CdtInput &in = cache.input;
  auto kept = static_cast<std::size_t>(cache.fixedNodes);
  for (std::size_t i = kept; i < in.nodes.size(); ++i)
  {
    if (!splits(in.nodes[i]))
    {
      in.nodes[kept] = in.nodes[i];
      in.depth[kept++] = in.depth[i];
    }
  }
  cache.freeNodes -= static_cast<int>(in.nodes.size() - kept);
  in.nodes.resize(kept);
  in.depth.resize(kept);
  in.wallNode.resize(kept); // no free vertex lies on a wall
}

} // namespace

// A line of the chart is split where a free node lies on it, so the ends of an edge do not tell whose it is: it belongs
// to the chart if it runs along one of the charted constraints.
void forgetBedEdges(TensionOdtCache &cache)
{
  std::vector<ConstraintSegment> &all = cache.input.constraints;
  const auto count = static_cast<std::size_t>(cache.chartedConstraints);
  if (cache.chartedConstraints < 0 || all.size() <= count)
  {
    return;
  }
  all.resize(count);
  const auto at = [&](int v) { return cache.input.nodes[static_cast<std::size_t>(v)]; };
  std::set<std::pair<int, int>> whole;
  std::vector<std::pair<Point, Point>> lines;
  for (const ConstraintSegment &c : all)
  {
    whole.insert(std::minmax(c.u, c.v));
    lines.emplace_back(at(c.u), at(c.v));
  }
  SegmentIndex index;
  index.build(lines);
  const auto charted = [&](const ConstraintSegment &c)
  {
    const Point a = at(c.u);
    const Point b = at(c.v);
    const auto along = [&](std::size_t i)
    { return onSegment(lines[i].first, lines[i].second, a) && onSegment(lines[i].first, lines[i].second, b); };
    return whole.count(std::minmax(c.u, c.v)) > 0 || index.anyAlong(a, b, along);
  };
  std::erase_if(cache.ct.constrained, [&](const ConstraintSegment &c) { return !charted(c); });
  mergeRepeated(cache.ct.constrained);
}

std::size_t insertChannelBeds(const std::vector<ChannelBed> &beds, TensionOdtCache &cache)
{
  if (beds.empty())
  {
    return cache.input.nodes.size();
  }
  clearLinks(beds, cache);
  const std::size_t before = cache.input.nodes.size();
  cache.chartedConstraints = static_cast<int>(cache.input.constraints.size());
  BedInserter inserter(cache);
  std::for_each(beds.begin(), beds.end(), [&](const ChannelBed &bed) { inserter.insert(bed); });
  return before;
}

} // namespace leadline
