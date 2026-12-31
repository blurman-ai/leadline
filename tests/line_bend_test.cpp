// #316: the turn of a charted line belongs to its shape and not to the number of its vertices.

#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <vector>

#include "cdt.h"
#include "interpolate/line_bend.h"
#include "test_harness.h"

using namespace leadline;

namespace
{

constexpr double kPi = 3.14159265358979323846;
constexpr double kRadiusM = 500.0;
constexpr double kReachM = 200.0;

using Places = std::vector<std::array<double, 2>>;

struct Line
{
  Places nodes;
  std::vector<ConstraintSegment> sides;
};

Line lineThrough(const Places &placesM, bool ring)
{
  Line out{placesM, {}};
  const int n = static_cast<int>(placesM.size());
  for (int i = 0; i + 1 < n + (ring ? 1 : 0); ++i)
  {
    out.sides.push_back({i, (i + 1) % n, false});
  }
  return out;
}

// Half a circle in `sides` sides, even in number: the vertex in the middle is the top of it.
Line headland(int sides)
{
  Places places;
  for (int i = 0; i <= sides; ++i)
  {
    const double a = kPi * i / sides;
    places.push_back({kRadiusM * std::cos(a), kRadiusM * std::sin(a)});
  }
  return lineThrough(places, false);
}

std::array<double, 2> bendAt(const Line &in, std::size_t node, double reachM)
{
  return lineBends(in.nodes, in.sides, std::vector<double>(in.nodes.size(), reachM))[node];
}

} // namespace

LL_TEST(bend_of_a_headland_does_not_depend_on_its_vertices)
{
  // On a circle the way to a place s metres along turns by s / 2r from the tangent, so the sum is 2 sin(s / 2r).
  const double exact = 2.0 * std::sin(kReachM / (2.0 * kRadiusM));
  for (const int sides : {16, 32, 128, 1024})
  {
    const std::array<double, 2> bend = bendAt(headland(sides), static_cast<std::size_t>(sides / 2), kReachM);
    CHECK(std::abs(bend[0]) < 1e-3);
    CHECK(std::abs(-bend[1] - exact) < 0.03 * exact); // towards the land inside the half circle
  }
}

LL_TEST(bend_is_the_same_with_more_vertices_on_the_same_sides)
{
  const Places bare{{0, 0}, {300, 40}, {420, 200}, {600, 220}};
  Places split;
  for (std::size_t i = 0; i + 1 < bare.size(); ++i)
  {
    for (int k = 0; k < 10; ++k)
    {
      const double t = 0.1 * k;
      split.push_back({bare[i][0] + t * (bare[i + 1][0] - bare[i][0]), bare[i][1] + t * (bare[i + 1][1] - bare[i][1])});
    }
  }
  split.push_back(bare.back());
  for (const std::size_t node : {1U, 2U})
  {
    const std::array<double, 2> a = bendAt(lineThrough(bare, false), node, 250.0);
    const std::array<double, 2> b = bendAt(lineThrough(split, false), 10 * node, 250.0);
    CHECK(std::hypot(a[0], a[1]) > 0.1);
    CHECK(std::hypot(a[0] - b[0], a[1] - b[1]) < 1e-9);
  }
}

LL_TEST(bend_goes_no_further_than_the_line)
{
  const Line straight = lineThrough({{0, 0}, {100, 0}, {300, 0}}, false);
  CHECK(std::hypot(bendAt(straight, 1, 1e6)[0], bendAt(straight, 1, 1e6)[1]) < 1e-9);
  CHECK(bendAt(straight, 0, 50.0)[0] == 0.0); // an end has one side only
  CHECK(bendAt(headland(16), 8, std::numeric_limits<double>::infinity())[1] == 0.0);

  // A ring smaller than the reach is all headland: both ways end at the far side.
  const Line ring = lineThrough({{0, 0}, {10, 0}, {10, 10}, {0, 10}}, true);
  const std::array<double, 2> bend = bendAt(ring, 0, 1e6);
  CHECK(std::abs(bend[0] - std::sqrt(2.0)) < 1e-9);
  CHECK(std::abs(bend[1] - std::sqrt(2.0)) < 1e-9);

  Line wall = headland(16);
  for (ConstraintSegment &c : wall.sides)
  {
    c.wall = true;
  }
  CHECK(bendAt(wall, 8, kReachM)[1] == 0.0);
}
