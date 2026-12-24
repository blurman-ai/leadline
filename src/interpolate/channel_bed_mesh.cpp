#include "interpolate/channel_bed_mesh.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <optional>
#include <utility>

#include "geomorph/channel_bed.h"
#include "geomorph/segment_index.h"
#include "interpolate/tension_surface.h"
#include "predicates.h"

namespace leadline
{

namespace
{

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
    cache.bedTarget.resize(cache.input.nodes.size(), std::numeric_limits<double>::quiet_NaN());
  }

  void insert(const ChannelBed &bed)
  {
    int last = -1;
    for (std::size_t i = 0; i < bed.line.size(); ++i)
    {
      const int here = nodeFor(bed.line[i], bed.depth[i], bed.charted[i]);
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
  int nodeFor(Point p, double target, double charted)
  {
    const auto known = nodeAt_.find(keyOf(p));
    if (known != nodeAt_.end())
    {
      return known->second;
    }
    const int id = static_cast<int>(cache_.input.nodes.size());
    nodeAt_.emplace(keyOf(p), id);
    cache_.input.nodes.push_back(p);
    cache_.input.depth.push_back(std::isfinite(target) ? target : charted);
    if (!cache_.input.wallNode.empty())
    {
      cache_.input.wallNode.push_back(false);
    }
    cache_.bedTarget.push_back(target);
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

  // At least one end is free: that is how a link is told from a line of the chart afterwards.
  void link(int u, int v)
  {
    if (u != v && std::max(u, v) >= cache_.originalNodes)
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

} // namespace

void forgetBedEdges(TensionOdtCache &cache)
{
  const auto ofBed = [&](const ConstraintSegment &c) { return std::max(c.u, c.v) >= cache.originalNodes; };
  std::erase_if(cache.input.constraints, ofBed);
  std::erase_if(cache.ct.constrained, ofBed);
}

void insertChannelBeds(const std::vector<ChannelBed> &beds, TensionOdtCache &cache)
{
  if (beds.empty())
  {
    return;
  }
  BedInserter inserter(cache);
  std::for_each(beds.begin(), beds.end(), [&](const ChannelBed &bed) { inserter.insert(bed); });
}

} // namespace leadline
