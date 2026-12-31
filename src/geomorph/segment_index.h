#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <utility>
#include <vector>

#include "point.h"

namespace leadline
{

// Grow an axis-aligned bounding box [mn, mx] to include p. Shared tiny geometry helper (the index's
// own packing and validate/strip_bench's per-component boxes).
void growBbox(std::array<double, 2> &mn, std::array<double, 2> &mx, const std::array<double, 2> &p);

// Static STR-packed R-tree over 2D segments for nearest-point and crossing queries (#150).
// `nearestPointOnLines` scans every segment of a level per query; the Hormann profile needs 2 rung
// queries + 2-4 slope queries per sample, per face, per pass — ~1e10 distance tests on a 20k-vertex
// ENC cell (69 s wall on JP44MONC). The tree answers each query in O(log S) with bbox pruning.
//
// All coordinates are CHART GRID units (the integer chart grid read as doubles; near-isotropic by
// construction, task 133). Determinism: STR packing sorts by a deterministic key, nearest descends
// a (bboxDistance2, nodeIndex)-ordered heap, and segment comparisons keep insertion order — the
// same input always yields the same answer (equidistant ties resolve to the lowest segment index).
// `crossesAny` is a barrier-guard heuristic: proper sign change on both sides of both segments
// (double orientation arithmetic is fine here; exact predicates remain src/predicates' business).
class SegmentIndex
{
public:
  SegmentIndex() = default;

  struct Seg
  {
    std::array<double, 2> a{};
    std::array<double, 2> b{};
  };

  // (Re)build over `segs` (integer-grid endpoint pairs; a closed ring's closing segment is the
  // caller's responsibility, matching ContourLine handling elsewhere). Decimal coordinates are
  // supported for world-metre metrics (validate/strip_bench); the Point overload is a converter.
  void build(const std::vector<std::pair<Point, Point>> &segs);
  void build(const std::vector<std::pair<std::array<double, 2>, std::array<double, 2>>> &segsD);

  [[nodiscard]] bool empty() const { return segs_.empty(); }

  // Nearest point on any indexed segment (grid units); false when the index is empty.
  [[nodiscard]] bool nearest(const std::array<double, 2> &p, std::array<double, 2> &out) const;

  // Same query additionally reporting the insertion-order index of the segment the nearest point
  // lies on, so callers can map hits back to source geometry (polyline/component identity).
  [[nodiscard]] bool nearestWithId(const std::array<double, 2> &p, std::array<double, 2> &out,
                                   std::size_t &segId) const;

  // The nearest indexed segment within `reach` that `accept` takes: offers insertion ordinals in order of distance
  // (ties by ordinal) and stops at the first one taken. Its distance, or a negative number.
  [[nodiscard]] double nearestAccepted(const std::array<double, 2> &p, double reach,
                                       const std::function<bool(std::size_t)> &accept) const;

  // Proper crossing of the open segment p->q with any indexed segment (endpoint touches do not
  // count as crossing). Grid units.
  [[nodiscard]] bool crossesAny(const std::array<double, 2> &p, const std::array<double, 2> &q) const;

  [[nodiscard]] bool crossesInteger(Point a, Point b) const; // Proper crossing, after integer build.

  // Offer to `accept` every indexed segment (insertion ordinal) that can touch the closed segment a->b,
  // stopping at the first accepted one. Subtrees are skipped by exact integer signs, so no touching
  // segment is ever missed; the caller's exact predicate decides contact (#119). Integer build only.
  [[nodiscard]] bool anyAlong(Point a, Point b, const std::function<bool(std::size_t)> &accept) const;

private:
  struct Node
  {
    std::array<double, 2> mn{};
    std::array<double, 2> mx{};
    int first = 0;  // leaf: first entry index in segOrder_; internal: first child node index
    int count = 0;  // leaf: entry count; internal: child count
    int child = -1; // internal: first child node index; leaf: -1
  };

  void packLeaves();
  void packUpper(std::size_t levelFirst, std::size_t levelCount);
  void finishNode(int nodeIdx);
  void appendNode(const Node &n);
  [[nodiscard]] static double bboxDist2(const std::array<double, 2> &p, const Node &n);
  [[nodiscard]] static bool bboxOverlap(const Node &n, const std::array<double, 2> &p, const std::array<double, 2> &q);
  [[nodiscard]] static bool boxMeetsSegment(const Node &n, Point a, Point b);
  [[nodiscard]] std::size_t nearestSeg(const std::array<double, 2> &p) const;
  void leafBest(const std::array<double, 2> &p, const Node &n, double &bestD2, std::size_t &bestSeg) const;
  void pushChildren(const std::array<double, 2> &p, const Node &n, double bestD2,
                    std::vector<std::pair<double, int>> &heap) const;
  [[nodiscard]] bool leafCrosses(const std::array<double, 2> &p, const std::array<double, 2> &q, const Node &n) const;

  static constexpr int kLeafCap = 8;
  static constexpr int kNodeCap = 4;

  std::vector<Seg> segs_;
  std::vector<std::size_t> segOrder_; // STR leaf order: consecutive kLeafCap entries form a leaf
  std::vector<Node> nodes_;
  std::vector<int> children_; // flattened child lists (internal node i owns [child, child+count))
};

} // namespace leadline
