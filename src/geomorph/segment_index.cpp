#include "geomorph/segment_index.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <limits>
#include <numeric>
#include <queue>
#include <tuple>
#include <utility>

#include "predicates.h"
#include "profile/profiler.h"

namespace leadline
{

namespace
{

using Vec2 = std::array<double, 2>;

double dist2ToSeg(const Vec2 &p, const SegmentIndex::Seg &s)
{
  const double ex = s.b[0] - s.a[0];
  const double ey = s.b[1] - s.a[1];
  const double len2 = ex * ex + ey * ey;
  double t = 0.0;
  if (len2 > 0.0)
  {
    t = ((p[0] - s.a[0]) * ex + (p[1] - s.a[1]) * ey) / len2;
    t = std::clamp(t, 0.0, 1.0);
  }
  const double dx = s.a[0] + t * ex - p[0];
  const double dy = s.a[1] + t * ey - p[1];
  return dx * dx + dy * dy;
}

// Sign of the z-component of (b-a) x (c-a); 0 exactly on the line.
double orientSign(const Vec2 &a, const Vec2 &b, const Vec2 &c)
{
  const double v = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]);
  return v > 0.0 ? 1.0 : (v < 0.0 ? -1.0 : 0.0);
}

bool segmentsProperCross(const SegmentIndex::Seg &s, const Vec2 &p, const Vec2 &q)
{
  const double s1 = orientSign(s.a, s.b, p);
  const double s2 = orientSign(s.a, s.b, q);
  if (s1 == 0.0 || s2 == 0.0 || s1 == s2)
  {
    return false;
  }
  const double s3 = orientSign(p, q, s.a);
  const double s4 = orientSign(p, q, s.b);
  return s3 != 0.0 && s4 != 0.0 && s3 != s4;
}

// Deterministic best-first heap order: strictly closer first; distance ties by node index.
bool heapAfter(const std::pair<double, int> &x, const std::pair<double, int> &y)
{
  return x.first > y.first || (x.first == y.first && x.second > y.second);
}

// STR packing key: the coordinate midpoint of an interval (segment extent or node bbox extent).
double midCoord(double a, double b) { return 0.5 * (a + b); }

} // namespace

void SegmentIndex::build(const std::vector<std::pair<Point, Point>> &segs)
{
  std::vector<std::pair<Vec2, Vec2>> segsD;
  segsD.reserve(segs.size());
  for (const auto &[a, b] : segs)
  {
    segsD.push_back({Vec2{static_cast<double>(a.x), static_cast<double>(a.y)},
                     Vec2{static_cast<double>(b.x), static_cast<double>(b.y)}});
  }
  build(segsD);
}

void SegmentIndex::build(const std::vector<std::pair<Vec2, Vec2>> &segsD)
{
  LL_PROFILE_SCOPE("segment_index.build");
  segs_.clear();
  segOrder_.clear();
  nodes_.clear();
  children_.clear();
  segs_.reserve(segsD.size());
  for (const auto &[a, b] : segsD)
  {
    segs_.push_back(Seg{a, b});
  }
  if (segs_.empty())
  {
    return;
  }
  packLeaves();
  std::size_t levelFirst = 0;
  std::size_t levelCount = nodes_.size();
  while (levelCount > 1)
  {
    const std::size_t parentsBefore = nodes_.size();
    packUpper(levelFirst, levelCount);
    levelFirst = parentsBefore; // the parents packUpper just appended are the next level
    levelCount = nodes_.size() - levelFirst;
  }
}

// Sort-Tile-Recursive grouping shared by leaves and upper nodes: sort by center x, cut vertical
// slices, sort each slice by center y, then cut it into cap-sized groups. Sorting one axis alone
// makes every node span nearly the whole chart on the other axis, so bbox pruning degenerates to a
// near-full tree walk (Leutenegger, Lopez & Edgington 1997).
template <typename CenterX, typename CenterY>
std::vector<std::vector<std::size_t>> strGroups(std::vector<std::size_t> order, std::size_t cap, CenterX centerX,
                                                CenterY centerY)
{
  const auto lessX = [&centerX](std::size_t i, std::size_t j)
  { return centerX(i) != centerX(j) ? centerX(i) < centerX(j) : i < j; };
  const auto lessY = [&centerX, &centerY](std::size_t i, std::size_t j)
  {
    return centerY(i) != centerY(j) ? centerY(i) < centerY(j)
                                    : (centerX(i) != centerX(j) ? centerX(i) < centerX(j) : i < j);
  };
  std::sort(order.begin(), order.end(), lessX);
  const std::size_t groupCount = (order.size() + cap - 1) / cap;
  const std::size_t slices = static_cast<std::size_t>(std::ceil(std::sqrt(static_cast<double>(groupCount))));
  const std::size_t sliceItems = slices * cap;
  std::vector<std::vector<std::size_t>> groups;
  for (std::size_t first = 0; first < order.size(); first += sliceItems)
  {
    const std::size_t last = std::min(order.size(), first + sliceItems);
    std::sort(order.begin() + static_cast<std::ptrdiff_t>(first), order.begin() + static_cast<std::ptrdiff_t>(last),
              lessY);
    for (std::size_t group = first; group < last; group += cap)
    {
      const std::size_t end = std::min(last, group + cap);
      groups.emplace_back(order.begin() + static_cast<std::ptrdiff_t>(group),
                          order.begin() + static_cast<std::ptrdiff_t>(end));
    }
  }
  return groups;
}

void SegmentIndex::packLeaves()
{
  std::vector<std::size_t> order(segs_.size());
  std::iota(order.begin(), order.end(), std::size_t{0});
  const auto centerX = [this](std::size_t i) { return midCoord(segs_[i].a[0], segs_[i].b[0]); };
  const auto centerY = [this](std::size_t i) { return midCoord(segs_[i].a[1], segs_[i].b[1]); };
  const auto groups = strGroups(std::move(order), kLeafCap, centerX, centerY);
  segOrder_.clear();
  for (const std::vector<std::size_t> &group : groups)
  {
    Node n;
    n.first = static_cast<int>(segOrder_.size());
    n.count = static_cast<int>(group.size());
    segOrder_.insert(segOrder_.end(), group.begin(), group.end());
    appendNode(n);
  }
}

// Parents are appended after their already built children, whose flattened lists live in children_.
void SegmentIndex::packUpper(std::size_t levelFirst, std::size_t levelCount)
{
  std::vector<std::size_t> order(levelCount);
  std::iota(order.begin(), order.end(), levelFirst);
  const auto centerX = [this](std::size_t i) { return midCoord(nodes_[i].mn[0], nodes_[i].mx[0]); };
  const auto centerY = [this](std::size_t i) { return midCoord(nodes_[i].mn[1], nodes_[i].mx[1]); };
  for (const std::vector<std::size_t> &group : strGroups(std::move(order), kNodeCap, centerX, centerY))
  {
    Node n;
    n.count = static_cast<int>(group.size());
    n.child = static_cast<int>(children_.size());
    children_.insert(children_.end(), group.begin(), group.end());
    appendNode(n);
  }
}

// Append a node and compute its bbox (children precede parents, so the bbox is final here).
void SegmentIndex::appendNode(const Node &n)
{
  nodes_.push_back(n);
  finishNode(static_cast<int>(nodes_.size()) - 1);
}

// Grow [mn, mx] to include p.
void growBbox(Vec2 &mn, Vec2 &mx, const Vec2 &p)
{
  mn[0] = std::min(mn[0], p[0]);
  mn[1] = std::min(mn[1], p[1]);
  mx[0] = std::max(mx[0], p[0]);
  mx[1] = std::max(mx[1], p[1]);
}

// Recompute a node's bbox from its leaf entries or children (children precede parents in nodes_).
void SegmentIndex::finishNode(int nodeIdx)
{
  Node &n = nodes_[static_cast<std::size_t>(nodeIdx)];
  Vec2 mn{std::numeric_limits<double>::max(), std::numeric_limits<double>::max()};
  Vec2 mx{std::numeric_limits<double>::lowest(), std::numeric_limits<double>::lowest()};
  if (n.child < 0)
  {
    for (int k = 0; k < n.count; ++k)
    {
      const Seg &s = segs_[segOrder_[static_cast<std::size_t>(n.first + k)]];
      growBbox(mn, mx, s.a);
      growBbox(mn, mx, s.b);
    }
  }
  else
  {
    for (int k = 0; k < n.count; ++k)
    {
      const Node &c = nodes_[static_cast<std::size_t>(children_[static_cast<std::size_t>(n.child + k)])];
      growBbox(mn, mx, c.mn);
      growBbox(mn, mx, c.mx);
    }
  }
  n.mn = mn;
  n.mx = mx;
}

double SegmentIndex::bboxDist2(const Vec2 &p, const Node &n)
{
  const double dx = p[0] < n.mn[0] ? n.mn[0] - p[0] : (p[0] > n.mx[0] ? p[0] - n.mx[0] : 0.0);
  const double dy = p[1] < n.mn[1] ? n.mn[1] - p[1] : (p[1] > n.mx[1] ? p[1] - n.mx[1] : 0.0);
  return dx * dx + dy * dy;
}

bool SegmentIndex::bboxOverlap(const Node &n, const Vec2 &p, const Vec2 &q)
{
  const double mnX = std::min(p[0], q[0]);
  const double mxX = std::max(p[0], q[0]);
  const double mnY = std::min(p[1], q[1]);
  const double mxY = std::max(p[1], q[1]);
  return n.mn[0] <= mxX && n.mx[0] >= mnX && n.mn[1] <= mxY && n.mx[1] >= mnY;
}

// Clamped projection of p onto segment s.
void projectOnSeg(const Vec2 &p, const SegmentIndex::Seg &s, Vec2 &out)
{
  const double ex = s.b[0] - s.a[0];
  const double ey = s.b[1] - s.a[1];
  const double len2 = ex * ex + ey * ey;
  double t = len2 > 0.0 ? ((p[0] - s.a[0]) * ex + (p[1] - s.a[1]) * ey) / len2 : 0.0;
  t = std::clamp(t, 0.0, 1.0);
  out = {s.a[0] + t * ex, s.a[1] + t * ey};
}

// Leaf scan: merge the leaf's segments into the (distance, segment-index) best.
void SegmentIndex::leafBest(const Vec2 &p, const Node &n, double &bestD2, std::size_t &bestSeg) const
{
  for (int k = 0; k < n.count; ++k)
  {
    const std::size_t si = segOrder_[static_cast<std::size_t>(n.first + k)];
    const double sd = dist2ToSeg(p, segs_[si]);
    if (sd < bestD2 || (sd == bestD2 && si < bestSeg))
    {
      bestD2 = sd;
      bestSeg = si;
    }
  }
}

void SegmentIndex::pushChildren(const Vec2 &p, const Node &n, double bestD2,
                                std::vector<std::pair<double, int>> &heap) const
{
  for (int k = 0; k < n.count; ++k)
  {
    const int c = children_[static_cast<std::size_t>(n.child + k)];
    const double d2 = bboxDist2(p, nodes_[static_cast<std::size_t>(c)]);
    if (d2 <= bestD2)
    {
      heap.push_back({d2, c});
      std::push_heap(heap.begin(), heap.end(), heapAfter);
    }
  }
}

std::pair<double, int> popMinHeap(std::vector<std::pair<double, int>> &heap)
{
  std::pop_heap(heap.begin(), heap.end(), heapAfter);
  const auto top = heap.back();
  heap.pop_back();
  return top;
}

bool SegmentIndex::nearest(const Vec2 &p, Vec2 &out) const
{
  std::size_t segId = 0;
  return nearestWithId(p, out, segId);
}

// Best-first descent returning the nearest segment's insertion ordinal: the heap pops the closest
// bbox first, so `bestD2` tightens quickly and any subtree with bboxDist2 > bestD2 cannot hold a
// closer segment (prune). `>` keeps equal-distance subtrees alive so the lowest-segment-index
// tie-break sees every equidistant candidate.
std::size_t SegmentIndex::nearestSeg(const Vec2 &p) const
{
  LL_PROFILE_SCOPE("segment_index.nearest_seg");
  std::vector<std::pair<double, int>> heap;
  double bestD2 = std::numeric_limits<double>::max();
  std::size_t bestSeg = 0;
  heap.push_back({bboxDist2(p, nodes_.back()), static_cast<int>(nodes_.size()) - 1}); // nodes_.back() = root
  while (!heap.empty())
  {
    const auto [d2, idx] = popMinHeap(heap);
    if (d2 > bestD2)
    {
      break;
    }
    const Node &n = nodes_[static_cast<std::size_t>(idx)];
    if (n.child < 0)
    {
      leafBest(p, n, bestD2, bestSeg);
    }
    else
    {
      pushChildren(p, n, bestD2, heap);
    }
  }
  return bestSeg;
}

bool SegmentIndex::nearestWithId(const Vec2 &p, Vec2 &out, std::size_t &segId) const
{
  if (segs_.empty())
  {
    return false;
  }
  segId = nearestSeg(p);
  projectOnSeg(p, segs_[segId], out);
  return true;
}

double SegmentIndex::nearestAccepted(const Vec2 &p, double reach, const std::function<bool(std::size_t)> &accept) const
{
  // Distance, whether it is a segment, its number: boxes first among equals, so that ties between segments resolve by
  // ordinal.
  using Entry = std::tuple<double, bool, std::size_t>;
  std::priority_queue<Entry, std::vector<Entry>, std::greater<>> queue;
  if (!segs_.empty())
  {
    queue.emplace(bboxDist2(p, nodes_.back()), false, nodes_.size() - 1);
  }
  while (!queue.empty() && std::get<0>(queue.top()) <= reach * reach)
  {
    const auto [d2, segment, id] = queue.top();
    queue.pop();
    if (segment && accept(id))
    {
      return std::sqrt(d2);
    }
    const Node box = segment ? Node{} : nodes_[id];
    for (int k = 0; k < box.count; ++k)
    {
      const bool leaf = box.child < 0;
      const std::size_t next = leaf ? segOrder_[static_cast<std::size_t>(box.first + k)]
                                    : static_cast<std::size_t>(children_[static_cast<std::size_t>(box.child + k)]);
      queue.emplace(leaf ? dist2ToSeg(p, segs_[next]) : bboxDist2(p, nodes_[next]), leaf, next);
    }
  }
  return -1.0;
}

// Leaf test: proper crossing of p->q with any of the leaf's segments (packed order).
bool SegmentIndex::leafCrosses(const Vec2 &p, const Vec2 &q, const Node &n) const
{
  for (int k = 0; k < n.count; ++k)
  {
    if (segmentsProperCross(segs_[segOrder_[static_cast<std::size_t>(n.first + k)]], p, q))
    {
      return true;
    }
  }
  return false;
}

bool SegmentIndex::crossesAny(const Vec2 &p, const Vec2 &q) const
{
  LL_PROFILE_SCOPE("segment_index.crosses_any");
  if (segs_.empty())
  {
    return false;
  }
  // Depth-first over overlapping subtrees, children in packed order: the first crossing found is
  // deterministic, and most queries return from the top levels.
  std::vector<int> stack{static_cast<int>(nodes_.size()) - 1}; // nodes_.back() = root, as in nearest()
  while (!stack.empty())
  {
    const int idx = stack.back();
    stack.pop_back();
    const Node &n = nodes_[static_cast<std::size_t>(idx)];
    if (!bboxOverlap(n, p, q))
    {
      continue;
    }
    if (n.child < 0 && leafCrosses(p, q, n))
    {
      return true;
    }
    for (int k = 0; n.child >= 0 && k < n.count; ++k)
    {
      stack.push_back(children_[static_cast<std::size_t>(n.child + k)]);
    }
  }
  return false;
}

// Node boxes of an integer build have integer corners, so the separating-line test is exact.
bool SegmentIndex::boxMeetsSegment(const Node &n, Point a, Point b)
{
  if (!bboxOverlap(n, {static_cast<double>(a.x), static_cast<double>(a.y)},
                   {static_cast<double>(b.x), static_cast<double>(b.y)}))
  {
    return false;
  }
  const Point lo{static_cast<std::int64_t>(n.mn[0]), static_cast<std::int64_t>(n.mn[1])};
  const Point hi{static_cast<std::int64_t>(n.mx[0]), static_cast<std::int64_t>(n.mx[1])};
  const std::array<int, 4> side{orient2d(a, b, lo), orient2d(a, b, hi), orient2d(a, b, {lo.x, hi.y}),
                                orient2d(a, b, {hi.x, lo.y})};
  return !std::all_of(side.begin(), side.end(), [](int v) { return v > 0; }) &&
         !std::all_of(side.begin(), side.end(), [](int v) { return v < 0; });
}

bool SegmentIndex::crossesInteger(Point a, Point b) const
{
  return anyAlong(a, b,
                  [&](std::size_t i)
                  {
                    const Seg &s = segs_[i];
                    const Point c{static_cast<std::int64_t>(s.a[0]), static_cast<std::int64_t>(s.a[1])};
                    const Point d{static_cast<std::int64_t>(s.b[0]), static_cast<std::int64_t>(s.b[1])};
                    return segProperlyCross(a, b, c, d);
                  });
}

bool SegmentIndex::anyAlong(Point a, Point b, const std::function<bool(std::size_t)> &accept) const
{
  std::vector<int> stack;
  if (!segs_.empty())
  {
    stack.push_back(static_cast<int>(nodes_.size()) - 1);
  }
  while (!stack.empty())
  {
    const Node &n = nodes_[static_cast<std::size_t>(stack.back())];
    stack.pop_back();
    if (!boxMeetsSegment(n, a, b))
    {
      continue;
    }
    for (int k = 0; k < n.count; ++k)
    {
      if (n.child >= 0)
      {
        stack.push_back(children_[static_cast<std::size_t>(n.child + k)]);
      }
      else if (accept(segOrder_[static_cast<std::size_t>(n.first + k)]))
      {
        return true;
      }
    }
  }
  return false;
}

} // namespace leadline
