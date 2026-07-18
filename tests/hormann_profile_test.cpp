#include <array>
#include <cstdint>
#include <vector>

#include "chart.h"
#include "interpolate/hormann_profile.h"
#include "test_harness.h"

using namespace leadline;

namespace
{

// Chart with horizontal open isobaths at given (level, y) rungs; vertices every 100 grid units.
SparseChart rungChart(const std::vector<std::array<double, 2>> &rungs)
{
  SparseChart chart;
  chart.scaleX = 1000.0;
  for (const std::array<double, 2> &r : rungs)
  {
    Contour c{r[0], {}};
    for (std::int64_t x = 0; x < 1000; x += 100)
    {
      c.segments.push_back(
          Segment{Point{x, static_cast<std::int64_t>(r[1])}, Point{x + 100, static_cast<std::int64_t>(r[1])}});
    }
    chart.contours.push_back(c);
  }
  return chart;
}

} // namespace

// Known answer (eq. 2 / eq. 4): between two rungs on a UNIFORM ladder the one-sided slopes equal
// the strip slope, so C1 == LINEAR == the exact shortest-distance interpolation.
LL_TEST(hormann_uniform_strip_is_linear)
{
  const LevelLines ll = buildLevelLines(rungChart({{10.0, 0.0}, {20.0, 1000.0}}));
  const HormannSample hs = hormannAt(ll, {500.0, 250.0}, 10.0, 20.0);
  REQUIRE(hs.ok);
  CHECK(hs.lin == 12.5); // d1=250, d2=750 -> (20*250 + 750*10)/1000
  CHECK(hs.c1 == 12.5);  // uniform ladder: eq. 5 slopes reproduce the strip slope exactly
}

// Non-uniform ladder: the eq. 5 slope at the shared rung differs from the strip slope, so C1 bends
// away from linear — and stays INSIDE the strip bracket (monotone Gregory-Delbourgo, eq. 4).
LL_TEST(hormann_c1_bends_and_keeps_bracket)
{
  // Rungs 10@y=0, 20@y=1000, 30@y=1250: much steeper beyond the 20-rung.
  const LevelLines ll = buildLevelLines(rungChart({{10.0, 0.0}, {20.0, 1000.0}, {30.0, 1250.0}}));
  bool bent = false;
  for (double y = 100.0; y < 1000.0; y += 100.0)
  {
    const HormannSample hs = hormannAt(ll, {500.0, y}, 10.0, 20.0);
    REQUIRE(hs.ok);
    CHECK(hs.c1 >= 10.0); // bracket by construction
    CHECK(hs.c1 <= 20.0);
    bent = bent || (hs.c1 != hs.lin);
  }
  CHECK(bent); // the profile actually uses the neighbour-rung information
}

// Strip picking by reference depth + honest refusal outside the ladder span.
LL_TEST(hormann_at_depth_picks_strip_and_refuses_edges)
{
  const LevelLines ll = buildLevelLines(rungChart({{10.0, 0.0}, {20.0, 1000.0}}));
  CHECK(hormannAtDepth(ll, {500.0, 250.0}, 12.0).ok);
  CHECK(!hormannAtDepth(ll, {500.0, 250.0}, 5.0).ok);  // shallower than the ladder: datum strip
  CHECK(!hormannAtDepth(ll, {500.0, 250.0}, 25.0).ok); // deeper than the ladder: headroom strip
}

LL_TEST(hormann_deterministic)
{
  const LevelLines ll = buildLevelLines(rungChart({{10.0, 0.0}, {20.0, 1000.0}, {30.0, 1250.0}}));
  const HormannSample a = hormannAt(ll, {370.0, 630.0}, 10.0, 20.0);
  const HormannSample b = hormannAt(ll, {370.0, 630.0}, 10.0, 20.0);
  REQUIRE(a.ok);
  CHECK(a.lin == b.lin);
  CHECK(a.c1 == b.c1);
}
