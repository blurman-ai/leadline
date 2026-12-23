#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <vector>

#include "geomorph/ring_topology.h"
#include "test_harness.h"

using namespace leadline;

namespace
{

// Independent oracle: on a 0..5 lattice two crossings of one segment are at least 1/2500 of its length
// apart, so sampling 5003 interior points, each exact after scaling by 5003, cannot step over a piece.
constexpr std::int64_t kSamples = 5003;

RingSide bruteSide(const std::vector<Point> &ring, Point p)
{
  int winding = 0;
  for (std::size_t i = 0; i < ring.size(); ++i)
  {
    const Point a = ring[i];
    const Point b = ring[(i + 1) % ring.size()];
    const std::int64_t turn = (b.x - a.x) * (p.y - a.y) - (b.y - a.y) * (p.x - a.x);
    if (turn == 0 && (a.x - p.x) * (b.x - p.x) <= 0 && (a.y - p.y) * (b.y - p.y) <= 0)
    {
      return RingSide::Boundary;
    }
    winding += a.y <= p.y && b.y > p.y && turn > 0 ? 1 : 0;
    winding -= a.y > p.y && b.y <= p.y && turn < 0 ? 1 : 0;
  }
  return winding != 0 ? RingSide::Inside : RingSide::Outside;
}

bool sampleReaches(const std::vector<Point> &ring, Point a, Point b, RingSide side)
{
  std::vector<Point> big;
  for (const Point &p : ring)
  {
    big.push_back({p.x * kSamples, p.y * kSamples});
  }
  for (std::int64_t k = 0; k <= kSamples; ++k)
  {
    const Point p{a.x * (kSamples - k) + b.x * k, a.y * (kSamples - k) + b.y * k};
    if (bruteSide(big, p) == side)
    {
      return true;
    }
  }
  return false;
}

struct Lattice
{
  std::uint32_t state = 119;
  std::int64_t next()
  {
    state = state * 1664525U + 1013904223U;
    return static_cast<std::int64_t>((state >> 16U) % 6U);
  }
  Point point()
  {
    const std::int64_t x = next();
    return {x, next()};
  }
};

const std::vector<Point> &combRing()
{
  static const std::vector<Point> ring{{0, 0}, {60, 0}, {60, 40}, {40, 40}, {40, 10}, {20, 10}, {20, 40}, {0, 40}};
  return ring;
}

} // namespace

LL_TEST(ring_topology_segment_sides_match_a_sampling_oracle)
{
  Lattice rnd;
  int rings = 0;
  int mismatches = 0;
  int entering = 0;
  for (int trial = 0; trial < 400; ++trial)
  {
    std::vector<Point> ring;
    for (int k = 0; k < 4 + trial % 3; ++k)
    {
      ring.push_back(rnd.point());
    }
    if (!ringIsSimple(ring))
    {
      continue;
    }
    ++rings;
    const Point a = rnd.point();
    const Point b = rnd.point();
    const bool enters = RingRegion(ring).entered(a, b);
    entering += enters ? 1 : 0;
    mismatches += enters != sampleReaches(ring, a, b, RingSide::Inside) ? 1 : 0;
    mismatches += RingRegion(ring).left(a, b) != sampleReaches(ring, a, b, RingSide::Outside) ? 1 : 0;
  }
  std::fprintf(stderr, "  simple rings=%d entering=%d mismatches=%d\n", rings, entering, mismatches);
  CHECK(rings >= 50);
  CHECK(entering >= 10 && entering < rings);
  CHECK(mismatches == 0);
}

LL_TEST(ring_topology_passes_through_vertices_exactly)
{
  // The chord y=40 touches the comb only along its two teeth tops: it never enters, and leaves between them.
  CHECK(!RingRegion(combRing()).entered({0, 40}, {60, 40}));
  CHECK(RingRegion(combRing()).left({0, 40}, {60, 40}));
  CHECK(!RingRegion(combRing()).left({0, 40}, {20, 40}));
  // Both endpoints on the boundary, middle strictly inside.
  CHECK(RingRegion(combRing()).entered({0, 5}, {60, 5}));
  CHECK(!RingRegion(combRing()).left({0, 5}, {60, 5}));
}

LL_TEST(ring_topology_containment_needs_edges_not_only_vertices)
{
  // Every vertex of the bar lies in the comb, but the bar spans the gap between the teeth.
  const std::vector<Point> bar{{5, 20}, {55, 20}, {55, 30}, {5, 30}};
  CHECK(
      std::all_of(bar.begin(), bar.end(), [](Point p) { return RingRegion(combRing()).side(p) == RingSide::Inside; }));
  CHECK(!RingRegion(combRing()).contains(bar));
  CHECK(RingRegion(combRing()).contains({{0, 0}, {20, 0}, {20, 40}, {0, 40}}));
  CHECK(RingRegion(combRing()).contains(combRing()));
}

LL_TEST(ring_topology_rejects_non_simple_rings)
{
  CHECK(ringIsSimple(combRing()));
  CHECK(!ringIsSimple({{0, 0}, {10, 10}, {10, 0}, {0, 10}}));         // bow tie
  CHECK(!ringIsSimple({{0, 0}, {10, 0}, {5, 0}, {5, 10}}));           // fold back
  CHECK(!ringIsSimple({{0, 0}, {10, 0}, {10, 10}, {5, 0}, {0, 10}})); // vertex on an edge
  CHECK(!ringIsSimple({{0, 0}, {10, 0}, {10, 0}, {0, 10}}));          // zero edge
  CHECK(!ringIsSimple({{0, 0}, {10, 0}}));                            // no area
}

LL_TEST(ring_topology_area_side_holds_for_every_edge_and_a_hole)
{
  // A counter-clockwise outer ring keeps its area on the left; a counter-clockwise hole keeps it on the right.
  std::vector<Segment> area;
  for (std::size_t i = 0; i < combRing().size(); ++i)
  {
    area.push_back({combRing()[i], combRing()[(i + 1) % combRing().size()]});
  }
  const std::vector<Point> hole{{45, 2}, {50, 3}, {48, 8}};
  for (std::size_t i = 0; i < hole.size(); ++i)
  {
    area.push_back({hole[(i + 1) % hole.size()], hole[i]}); // stored direction must not matter
  }
  for (std::size_t i = 0; i < combRing().size(); ++i)
  {
    const Point a = combRing()[i];
    const Point b = combRing()[(i + 1) % combRing().size()];
    CHECK(areaLeftOfEdge(area, a, b));
    CHECK(!areaLeftOfEdge(area, b, a));
  }
  for (std::size_t i = 0; i < hole.size(); ++i)
  {
    CHECK(!areaLeftOfEdge(area, hole[i], hole[(i + 1) % hole.size()]));
    CHECK(areaLeftOfEdge(area, hole[(i + 1) % hole.size()], hole[i]));
  }
}
