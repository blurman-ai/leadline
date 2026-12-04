#include <algorithm>
#include <cmath>
#include <cstdint>
#include <random>
#include <vector>

#include "geomorph/segment_index.h"
#include "test_harness.h"

using namespace leadline;

namespace
{

// Deterministic pseudo-random segment soup over a ~1e6-unit grid plus a few long chords.
std::vector<std::pair<Point, Point>> soup(std::size_t n, std::uint64_t seed)
{
  std::mt19937_64 rng(seed);
  std::uniform_int_distribution<std::int64_t> ux(0, 1000000), uy(0, 1000000);
  std::vector<std::pair<Point, Point>> out;
  for (std::size_t i = 0; i < n; ++i)
  {
    out.push_back({Point{ux(rng), uy(rng)}, Point{ux(rng), uy(rng)}});
  }
  out.push_back({Point{0, 500000}, Point{1000000, 500000}}); // long chord across the bbox
  return out;
}

double bruteDist2(const std::vector<std::pair<Point, Point>> &segs, const std::array<double, 2> &p)
{
  double best = std::numeric_limits<double>::max();
  for (const auto &[a, b] : segs)
  {
    const double ex = static_cast<double>(b.x - a.x);
    const double ey = static_cast<double>(b.y - a.y);
    const double len2 = ex * ex + ey * ey;
    double t = 0.0;
    if (len2 > 0.0)
    {
      t = ((p[0] - static_cast<double>(a.x)) * ex + (p[1] - static_cast<double>(a.y)) * ey) / len2;
      t = std::clamp(t, 0.0, 1.0);
    }
    const double dx = static_cast<double>(a.x) + t * ex - p[0];
    const double dy = static_cast<double>(a.y) + t * ey - p[1];
    best = std::min(best, dx * dx + dy * dy);
  }
  return best;
}

} // namespace

LL_TEST(segment_index_nearest_matches_bruteforce)
{
  const auto segs = soup(500, 42);
  SegmentIndex idx;
  idx.build(segs);
  REQUIRE(!idx.empty());
  std::mt19937_64 rng(7);
  std::uniform_real_distribution<double> ux(0.0, 1000000.0), uy(0.0, 1000000.0);
  for (int k = 0; k < 300; ++k)
  {
    const std::array<double, 2> p{ux(rng), uy(rng)};
    std::array<double, 2> q{};
    REQUIRE(idx.nearest(p, q));
    const double got = (q[0] - p[0]) * (q[0] - p[0]) + (q[1] - p[1]) * (q[1] - p[1]);
    const double want = bruteDist2(segs, p);
    CHECK(std::abs(got - want) <= 1e-6 * std::max(1.0, want)); // tree == linear scan
  }
}

LL_TEST(segment_index_nearest_deterministic)
{
  const auto segs = soup(300, 1234);
  SegmentIndex a;
  SegmentIndex b;
  a.build(segs);
  b.build(segs); // same input twice -> identical answers (bit-for-bit)
  std::mt19937_64 rng(99);
  std::uniform_real_distribution<double> ux(-100000.0, 1100000.0), uy(-100000.0, 1100000.0);
  for (int k = 0; k < 100; ++k)
  {
    const std::array<double, 2> p{ux(rng), uy(rng)};
    std::array<double, 2> qa{};
    std::array<double, 2> qb{};
    REQUIRE(a.nearest(p, qa));
    REQUIRE(b.nearest(p, qb));
    CHECK(qa == qb);
  }
}

LL_TEST(segment_index_crosses_any_barriers)
{
  // Two walls forming a corridor mouth; a segment between the walls must not count as crossing.
  std::vector<std::pair<Point, Point>> walls = {{{100, 0}, {100, 400}}, {{200, 0}, {200, 400}}};
  SegmentIndex idx;
  idx.build(walls);
  std::array<double, 2> p{150, 100};
  std::array<double, 2> q{150, 300};
  CHECK(!idx.crossesAny(p, q)); // parallel inside the corridor
  CHECK(idx.crossesAny(std::array<double, 2>{50, 200}, std::array<double, 2>{250, 200}));   // through both walls
  CHECK(idx.crossesAny(std::array<double, 2>{150, 100}, std::array<double, 2>{300, 100}));  // out through x=200
  CHECK(!idx.crossesAny(std::array<double, 2>{300, 100}, std::array<double, 2>{400, 100})); // clear water
  CHECK(!idx.crossesAny(std::array<double, 2>{100, 200}, std::array<double, 2>{200, 200})); // endpoint touch only
}

LL_TEST(segment_index_crosses_any_descends_from_root_in_packed_tree)
{
  // More than one leaf: x=200 is packed outside the first leaf, so starting traversal at node 0
  // (a leaf) misses it. The crossing query must descend from the root, exactly like nearest().
  std::vector<std::pair<Point, Point>> walls;
  for (int x = 0; x <= 230; x += 10)
  {
    walls.push_back({Point{x, 0}, Point{x, 100}});
  }
  SegmentIndex idx;
  idx.build(walls);
  CHECK(idx.crossesAny(std::array<double, 2>{195, 50}, std::array<double, 2>{205, 50}));
  CHECK(!idx.crossesAny(std::array<double, 2>{196, 50}, std::array<double, 2>{199, 50}));
}

LL_TEST(segment_index_nearest_with_id_reports_source_segment)
{
  std::vector<std::pair<Point, Point>> segs = {{{0, 0}, {100, 0}}, {{0, 500}, {100, 500}}, {{0, 900}, {100, 900}}};
  SegmentIndex idx;
  idx.build(segs);
  std::array<double, 2> q{};
  std::size_t id = 999;
  REQUIRE(idx.nearestWithId({50, 480}, q, id));
  CHECK(id == 1); // the middle segment owns the nearest point
  CHECK(std::abs(q[1] - 500.0) < 1e-6);
  // The id-bearing query agrees with plain nearest() on the same point.
  std::array<double, 2> plain{};
  REQUIRE(idx.nearest({50, 480}, plain));
  CHECK(std::abs(plain[0] - q[0]) < 1e-9 && std::abs(plain[1] - q[1]) < 1e-9);
  REQUIRE(idx.nearestWithId({50, -30}, q, id));
  CHECK(id == 0);
}

LL_TEST(segment_index_empty_and_single)
{
  SegmentIndex idx;
  CHECK(idx.empty());
  std::array<double, 2> q{};
  CHECK(!idx.nearest({1.0, 1.0}, q));
  idx.build({{Point{10, 10}, Point{20, 20}}});
  REQUIRE(idx.nearest({15, 11}, q));
  // Nearest point on the (10,10)-(20,20) diagonal from (15,11) is (13,13), not (15,11).
  CHECK(std::abs(q[0] - 13.0) < 1e-6 && std::abs(q[1] - 13.0) < 1e-6);
}
