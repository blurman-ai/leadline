#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <set>
#include <utility>
#include <vector>

#include "chart_reader.h"
#include "densify.h"
#include "interpolate/extremum_limiter.h"
#include "interpolate/tension_surface.h"
#include "stage4.h"
#include "test_harness.h"

using namespace leadline;

namespace
{

constexpr int kSide = 41;
constexpr int kMiddle = kSide / 2;
constexpr double kPlain = 10.0;
constexpr double kTolerance = 0.05;

int at(int x, int y) { return y * kSide + x; }

// A square of water 10 m deep, soundings all along its edge.
struct Pool
{
  LimiterMesh mesh;
  std::vector<double> depth = std::vector<double>(static_cast<std::size_t>(kSide) * kSide, kPlain);
};

Pool pool()
{
  Pool out;
  for (int y = 0; y < kSide; ++y)
  {
    for (int x = 0; x < kSide; ++x)
    {
      const bool edge = x == 0 || y == 0 || x == kSide - 1 || y == kSide - 1;
      out.mesh.role.push_back(edge ? LimiterRole::Sounding : LimiterRole::Free);
      out.mesh.worldAt.push_back({100.0 * x, 100.0 * y});
      if (x > 0)
      {
        out.mesh.edges.push_back({at(x - 1, y), at(x, y), 1.0});
      }
      if (y > 0)
      {
        out.mesh.edges.push_back({at(x, y - 1), at(x, y), 1.0});
      }
    }
  }
  return out;
}

// A round swing of `height` metres, 4 cells in radius, as a spline leaves it.
void swing(Pool &p, int cx, int cy, double height)
{
  for (int y = cy - 4; y <= cy + 4; ++y)
  {
    for (int x = cx - 4; x <= cx + 4; ++x)
    {
      const double r = std::hypot(x - cx, y - cy) / 4.0;
      p.depth[static_cast<std::size_t>(at(x, y))] += r < 1.0 ? height * (1.0 - r * r) : 0.0;
    }
  }
}

double most(const std::vector<UnchartedExtremum> &extrema)
{
  double out = 0.0;
  for (const UnchartedExtremum &e : extrema)
  {
    out = std::max(out, e.excess);
  }
  return out;
}

// A ring of 10 m soundings, a ring of 20 m soundings in it, and nothing charted in the middle.
SparseChart slopeIntoEmptyWater()
{
  SparseChart chart;
  for (int k = 0; k < 24; ++k)
  {
    const double angle = k * std::acos(-1.0) / 12.0;
    for (const auto &[radius, depth] : {std::pair{2000.0, 10.0}, std::pair{1400.0, 20.0}})
    {
      chart.soundings.push_back(
          {{std::llround(radius * std::cos(angle)), std::llround(radius * std::sin(angle))}, depth});
    }
  }
  return chart;
}

// Deepest hollow of the finished surface that has no sounding in it.
double deepestUnchartedHollow(bool limit)
{
  SurfaceParams params;
  params.tension.limitExtrema = limit;
  const SurfaceBuild surface = buildSurface(slopeIntoEmptyWater(), surface::SurfaceMethod::Tension, params);
  LimiterMesh mesh;
  std::set<std::pair<int, int>> edges;
  for (const Triangle &t : surface.tin.ct.mesh.triangles)
  {
    for (const auto &[a, b] : {std::pair{t.a, t.b}, std::pair{t.b, t.c}, std::pair{t.c, t.a}})
    {
      edges.insert(std::minmax(a, b));
    }
  }
  for (const auto &[u, v] : edges)
  {
    mesh.edges.push_back({u, v, 1.0});
  }
  mesh.role.assign(surface.tin.depth.size(), LimiterRole::Free);
  std::fill(mesh.role.begin(), mesh.role.begin() + surface.originalNodeCount, LimiterRole::Sounding);
  mesh.worldAt.resize(surface.tin.depth.size());
  return most(unchartedExtrema(mesh, surface.tin.depth, 1.0));
}

} // namespace

LL_TEST(limiter_takes_out_a_hollow_and_a_hump_without_a_sounding)
{
  Pool p = pool();
  for (std::size_t i = 0; i < p.depth.size(); ++i)
  {
    p.depth[i] += 1e-7 * p.mesh.worldAt[i][0] * p.mesh.worldAt[i][0]; // a curved bottom, so not a harmonic one
  }
  swing(p, 10, 10, 5.0);
  swing(p, 30, 10, -5.0);
  const std::vector<double> before = p.depth;
  const LimiterStats stats = limitUnchartedExtrema(p.mesh, kTolerance, p.depth);
  CHECK(stats.hollows == 1);
  CHECK(stats.humps == 1);
  CHECK(most(unchartedExtrema(p.mesh, p.depth, 1.0)) <= kTolerance);
  CHECK(most(unchartedExtrema(p.mesh, p.depth, -1.0)) <= kTolerance);
  CHECK(stats.movedNodes > 0);
  CHECK(p.depth[static_cast<std::size_t>(at(10, 35))] == before[static_cast<std::size_t>(at(10, 35))]);
}

LL_TEST(limiter_keeps_a_pit_with_a_sounding_and_a_bed)
{
  for (const LimiterRole role : {LimiterRole::Sounding, LimiterRole::Line})
  {
    Pool p = pool();
    swing(p, kMiddle, kMiddle, 5.0);
    p.mesh.role[static_cast<std::size_t>(at(kMiddle, kMiddle))] = role;
    const std::vector<double> before = p.depth;
    CHECK(limitUnchartedExtrema(p.mesh, kTolerance, p.depth).hollows == 0);
    CHECK(p.depth == before);
  }
  Pool p = pool();
  swing(p, kMiddle, kMiddle, 5.0);
  const auto top = static_cast<std::size_t>(at(kMiddle, kMiddle));
  p.mesh.role[top] = LimiterRole::Bed;
  limitUnchartedExtrema(p.mesh, kTolerance, p.depth);
  CHECK(p.depth[top] == kPlain + 5.0);
}

// #262: a free vertex beside a bed went 7 m below the bed and every sounding of it.
LL_TEST(limiter_holds_the_water_beside_a_bed_to_the_bed)
{
  Pool p = pool();
  swing(p, kMiddle, kMiddle, 5.0);
  p.mesh.role[static_cast<std::size_t>(at(kMiddle, kMiddle))] = LimiterRole::Bed;
  const auto beside = static_cast<std::size_t>(at(kMiddle + 1, kMiddle));
  p.depth[beside] = kPlain + 12.0;
  CHECK(limitUnchartedExtrema(p.mesh, kTolerance, p.depth).hollows == 1);
  CHECK(p.depth[beside] <= kPlain + 5.0 + kTolerance);
}

// Review of #267: out of rounds the extremum stayed and nobody was told.
LL_TEST(limiter_out_of_rounds_leaves_no_extremum)
{
  Pool p = pool();
  swing(p, kMiddle, kMiddle, 5.0);
  Pool enough = p;
  CHECK(limitUnchartedExtrema(enough.mesh, kTolerance, enough.depth).outOfRounds == 0);
  CHECK(limitUnchartedExtrema(p.mesh, kTolerance, p.depth, LimiterRun{1, {}}).outOfRounds > 0);
  for (const double sign : {1.0, -1.0})
  {
    const std::vector<UnchartedExtremum> left = unchartedExtrema(p.mesh, p.depth, sign);
    CHECK(std::all_of(left.begin(), left.end(),
                      [](const UnchartedExtremum &e) { return e.inLine || e.excess <= kTolerance; }));
  }
}

// Review of #267: the limiter ran last and took water from past an isobath back to the other side of it. A bound holds,
// but not where it is the bound that makes the extremum.
LL_TEST(limiter_stays_in_the_bounds_that_make_no_extremum)
{
  const auto top = static_cast<std::size_t>(at(kMiddle, kMiddle));
  const auto limited = [&](double least)
  {
    Pool p = pool();
    swing(p, kMiddle, kMiddle, 5.0);
    LimiterRun run;
    run.bound = [&](std::vector<double> &depth) { depth[top] = std::max(depth[top], least); };
    CHECK(limitUnchartedExtrema(p.mesh, kTolerance, p.depth, run).outOfRounds == 0);
    return p.depth[top];
  };
  CHECK(limited(kPlain + 0.8 * kTolerance) >= kPlain + 0.8 * kTolerance);
  CHECK(limited(kPlain + 1.0) <= kPlain + kTolerance);
}

// Second review: a bound that makes no extremum yielded with its neighbour, and everywhere when the rounds ran out.
LL_TEST(limiter_keeps_the_bounds_beside_one_that_yields)
{
  const auto top = static_cast<std::size_t>(at(kMiddle, kMiddle));
  const auto beside = static_cast<std::size_t>(at(kMiddle + 1, kMiddle));
  const auto far = static_cast<std::size_t>(at(5, 5));
  const double least = kPlain + 0.6 * kTolerance;
  for (const int rounds : {1, 100})
  {
    Pool p = pool();
    swing(p, kMiddle, kMiddle, 5.0);
    LimiterRun run;
    run.mostRounds = rounds;
    run.bound = [&](std::vector<double> &depth)
    {
      depth[top] = std::max(depth[top], kPlain + 1.0);
      depth[beside] = std::max(depth[beside], least);
      depth[far] = std::max(depth[far], least);
    };
    run.bound(p.depth);
    CHECK((limitUnchartedExtrema(p.mesh, kTolerance, p.depth, run).outOfRounds > 0) == (rounds == 1));
    CHECK(p.depth[beside] >= least);
    CHECK(p.depth[far] >= least);
    CHECK((p.depth[top] <= kPlain + kTolerance) == (rounds == 100));
  }
}

// Vertices all at one place have no radius to spread the share over.
LL_TEST(limiter_ends_on_an_extremum_without_a_radius)
{
  LimiterMesh mesh;
  mesh.edges = {{0, 1, 1.0}, {1, 2, 1.0}};
  mesh.role = {LimiterRole::Sounding, LimiterRole::Free, LimiterRole::Sounding};
  mesh.worldAt.assign(3, {0.0, 0.0});
  std::vector<double> depth{10.0, 20.0, 10.0};
  const LimiterStats stats = limitUnchartedExtrema(mesh, kTolerance, depth);
  CHECK(stats.outOfRounds == 0);
  CHECK(stats.rounds < 10);
  CHECK(std::abs(depth[1] - 10.0) <= kTolerance);
}

// Inside a closed isobath the chart itself says that the bottom goes on past the level.
LL_TEST(limiter_keeps_the_water_inside_a_closed_line)
{
  Pool p = pool();
  swing(p, kMiddle, kMiddle, 5.0);
  for (int k = -5; k <= 5; ++k)
  {
    for (const int i : {at(kMiddle + k, kMiddle - 5), at(kMiddle + k, kMiddle + 5), at(kMiddle - 5, kMiddle + k),
                        at(kMiddle + 5, kMiddle + k)})
    {
      p.mesh.role[static_cast<std::size_t>(i)] = LimiterRole::Line;
    }
  }
  const std::vector<double> before = p.depth;
  const std::vector<UnchartedExtremum> found = unchartedExtrema(p.mesh, p.depth, 1.0);
  REQUIRE(!found.empty());
  CHECK(std::all_of(found.begin(), found.end(), [](const UnchartedExtremum &e) { return e.inLine; }));
  limitUnchartedExtrema(p.mesh, kTolerance, p.depth);
  CHECK(p.depth == before);
}

// A slope that the chart does have goes through: the surface is not pulled to the harmonic function away from extrema.
LL_TEST(limiter_leaves_a_surface_without_extrema_alone)
{
  Pool p = pool();
  for (int y = 0; y < kSide; ++y)
  {
    for (int x = 0; x < kSide; ++x)
    {
      p.depth[static_cast<std::size_t>(at(x, y))] = 0.01 * x * x;
    }
  }
  const std::vector<double> before = p.depth;
  CHECK(limitUnchartedExtrema(p.mesh, kTolerance, p.depth).rounds == 0);
  CHECK(p.depth == before);
}

LL_TEST(tension_surface_does_not_dive_where_no_sounding_is)
{
  CHECK(TensionSurfaceParams{}.limitExtrema);
  CHECK(deepestUnchartedHollow(false) > 0.5);
  CHECK(deepestUnchartedHollow(true) <= kTolerance + 1e-6);
}

// The confidence layer (#257) reads from the surface where the limiter was.
LL_TEST(tension_surface_tells_which_vertices_the_limiter_moved)
{
  SurfaceParams plain;
  plain.tension.limitExtrema = false;
  const SurfaceBuild before = buildSurface(slopeIntoEmptyWater(), surface::SurfaceMethod::Tension, plain);
  const SurfaceBuild after = buildSurface(slopeIntoEmptyWater(), surface::SurfaceMethod::Tension, {});
  CHECK(before.tin.limited.empty());
  REQUIRE(after.tin.limited.size() == after.tin.depth.size());
  int moved = 0;
  for (std::size_t v = 0; v < after.tin.depth.size(); ++v)
  {
    CHECK((after.tin.limited[v] != 0) == (std::abs(after.tin.depth[v] - before.tin.depth[v]) > kTolerance));
    moved += after.tin.limited[v];
  }
  CHECK(moved > 0);
}
