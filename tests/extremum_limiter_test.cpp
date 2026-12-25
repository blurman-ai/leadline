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

// Helper for #270 tests: square pool with a closed Line ring of radius `half` around (kMiddle, kMiddle) at `level`.
Pool poolWithClosedRing(int half, double level, double swingHeight)
{
  Pool p = pool();
  p.mesh.closedLine.assign(p.depth.size(), 0);
  p.mesh.onFrame.assign(p.depth.size(), 0);
  for (int y = 0; y < kSide; ++y)
  {
    for (int x = 0; x < kSide; ++x)
    {
      if (x == 0 || y == 0 || x == kSide - 1 || y == kSide - 1)
      {
        p.mesh.onFrame[static_cast<std::size_t>(at(x, y))] = 1;
      }
    }
  }
  swing(p, kMiddle, kMiddle, swingHeight);
  // Mark exterior of the ring shallower for deep rings (swingHeight > 0) or deeper for shoals (swingHeight < 0),
  // matching a real chart where surrounding water confirms the ring's side.
  const double extDepth = swingHeight > 0.0 ? std::max(0.0, level - 2.0) : level + 2.0;
  for (int y = 0; y < kSide; ++y)
  {
    for (int x = 0; x < kSide; ++x)
    {
      if (std::abs(x - kMiddle) > half || std::abs(y - kMiddle) > half)
      {
        p.depth[static_cast<std::size_t>(at(x, y))] = extDepth;
      }
    }
  }
  for (int k = -half; k <= half; ++k)
  {
    for (const int i : {at(kMiddle + k, kMiddle - half), at(kMiddle + k, kMiddle + half),
                        at(kMiddle - half, kMiddle + k), at(kMiddle + half, kMiddle + k)})
    {
      const auto idx = static_cast<std::size_t>(i);
      p.mesh.role[idx] = LimiterRole::Line;
      p.mesh.closedLine[idx] = 1;
      p.depth[idx] = level;
    }
  }
  return p;
}

LimiterRun closedRingRun()
{
  LimiterRun run;
  run.limitClosedRingHollows = true;
  return run;
}

// #270: deep closed isobath with no sounding, bed, or deeper contour ramps from L to L + 0.1 m at the skeleton.
LL_TEST(limiter_caps_deep_closed_ring_without_sounding)
{
  Pool p = poolWithClosedRing(5, kPlain, 5.0);
  const auto top = static_cast<std::size_t>(at(kMiddle, kMiddle));
  const auto nearRim = static_cast<std::size_t>(at(kMiddle + 4, kMiddle));
  CHECK(p.depth[top] == kPlain + 5.0);
  const LimiterStats stats = limitUnchartedExtrema(p.mesh, kTolerance, p.depth, closedRingRun());
  CHECK(stats.closedRingHollows == 1);
  CHECK(stats.closedRingNodes > 0);
  CHECK(stats.ambiguousClosedRings == 0);
  for (int y = kMiddle - 4; y <= kMiddle + 4; ++y)
  {
    for (int x = kMiddle - 4; x <= kMiddle + 4; ++x)
    {
      const double z = p.depth[static_cast<std::size_t>(at(x, y))];
      CHECK(z > kPlain); // no flat triangle at L touching any interior free vertex
      CHECK(z <= kPlain + 0.1 + 1e-12);
    }
  }
  CHECK(std::abs(p.depth[top] - (kPlain + 0.1)) < 1e-12); // skeleton reaches L + 0.1 m
  CHECK(p.depth[nearRim] < p.depth[top]);                 // ramps inward from ring to skeleton
}

// #270: fractional feet-chart level (12 ft = 3.6576 m): stays strictly below 13 ft (3.9624 m).
LL_TEST(limiter_fractional_feet_ring_creates_no_inner_isobath)
{
  constexpr double kTwelveFeetM = 3.6576;
  constexpr double kThirteenFeetM = 3.9624;
  Pool p = poolWithClosedRing(5, kTwelveFeetM, 5.0);
  for (int y = kMiddle - 4; y <= kMiddle + 4; ++y)
    for (int x = kMiddle - 4; x <= kMiddle + 4; ++x)
      p.depth[static_cast<std::size_t>(at(x, y))] = kTwelveFeetM + 2.0;
  const LimiterStats stats = limitUnchartedExtrema(p.mesh, kTolerance, p.depth, closedRingRun());
  CHECK(stats.closedRingHollows == 1);
  for (int y = kMiddle - 4; y <= kMiddle + 4; ++y)
    for (int x = kMiddle - 4; x <= kMiddle + 4; ++x)
    {
      const double z = p.depth[static_cast<std::size_t>(at(x, y))];
      CHECK(z > kTwelveFeetM);
      CHECK(z < kThirteenFeetM);
    }
}

// #270: ambiguous exterior side (both shallower and deeper outside) leaves the ring untouched and counts it.
LL_TEST(limiter_counts_ambiguous_closed_ring_and_leaves_it_alone)
{
  Pool p = poolWithClosedRing(5, kPlain, 5.0);
  p.depth[static_cast<std::size_t>(at(kMiddle + 6, kMiddle))] = kPlain + 3.0; // deeper on one side
  const std::vector<double> before = p.depth;
  const LimiterStats stats = limitUnchartedExtrema(p.mesh, kTolerance, p.depth, closedRingRun());
  CHECK(stats.closedRingHollows == 0);
  CHECK(stats.ambiguousClosedRings == 1);
  CHECK(p.depth == before);
}

// #270: a closed ring with a sounding inside (even separated from the hollow) stays untouched.
LL_TEST(limiter_keeps_closed_ring_with_sounding)
{
  Pool p = poolWithClosedRing(5, kPlain, 5.0);
  p.mesh.role[static_cast<std::size_t>(at(kMiddle + 4, kMiddle + 4))] = LimiterRole::Sounding;
  const std::vector<double> before = p.depth;
  const LimiterStats stats = limitUnchartedExtrema(p.mesh, kTolerance, p.depth, closedRingRun());
  CHECK(stats.closedRingHollows == 0);
  CHECK(p.depth == before);
}

// #270: a closed ring containing a channel bed (#258/#262) stays untouched.
LL_TEST(limiter_keeps_closed_ring_with_bed)
{
  Pool p = poolWithClosedRing(5, kPlain, 5.0);
  p.mesh.role[static_cast<std::size_t>(at(kMiddle + 4, kMiddle + 4))] = LimiterRole::Bed;
  const std::vector<double> before = p.depth;
  const LimiterStats stats = limitUnchartedExtrema(p.mesh, kTolerance, p.depth, closedRingRun());
  CHECK(stats.closedRingHollows == 0);
  CHECK(p.depth == before);
}

// #270: nested deeper contour blocks capping the outer ring; the inner empty ring caps to its own level.
LL_TEST(limiter_keeps_outer_nested_closed_ring)
{
  Pool p = poolWithClosedRing(6, kPlain, 15.0);
  for (int y = kMiddle - 5; y <= kMiddle + 5; ++y)
  {
    for (int x = kMiddle - 5; x <= kMiddle + 5; ++x)
    {
      p.depth[static_cast<std::size_t>(at(x, y))] = kPlain + 5.0;
    }
  }
  for (int y = kMiddle - 1; y <= kMiddle + 1; ++y)
  {
    for (int x = kMiddle - 1; x <= kMiddle + 1; ++x)
    {
      p.depth[static_cast<std::size_t>(at(x, y))] = kPlain + 12.0;
    }
  }
  for (int k = -2; k <= 2; ++k)
  {
    for (const int i : {at(kMiddle + k, kMiddle - 2), at(kMiddle + k, kMiddle + 2), at(kMiddle - 2, kMiddle + k),
                        at(kMiddle + 2, kMiddle + k)})
    {
      const auto idx = static_cast<std::size_t>(i);
      p.mesh.role[idx] = LimiterRole::Line;
      p.mesh.closedLine[idx] = 1;
      p.depth[idx] = kPlain + 10.0;
    }
  }
  const auto innerTop = static_cast<std::size_t>(at(kMiddle, kMiddle));
  const auto outerAnnulus = static_cast<std::size_t>(at(kMiddle + 4, kMiddle));
  p.depth[innerTop] = kPlain + 18.0;
  p.depth[outerAnnulus] = kPlain + 8.0;
  const LimiterStats stats = limitUnchartedExtrema(p.mesh, kTolerance, p.depth, closedRingRun());
  CHECK(stats.closedRingHollows == 1);
  CHECK(p.depth[innerTop] > kPlain + 10.0);
  CHECK(p.depth[innerTop] <= kPlain + 10.1 + 1e-12);
  CHECK(p.depth[outerAnnulus] > kPlain + 2.0); // outer ring NOT capped at kPlain (10 m)
}

// #270: open rings, coastline rings (depth 0), and hollows touching the frame stay untouched.
LL_TEST(limiter_keeps_open_and_shore_and_frame_rings)
{
  {
    Pool p = poolWithClosedRing(5, kPlain, 5.0);
    p.mesh.closedLine[static_cast<std::size_t>(at(kMiddle, kMiddle - 5))] = 0;
    const std::vector<double> before = p.depth;
    CHECK(limitUnchartedExtrema(p.mesh, kTolerance, p.depth, closedRingRun()).closedRingHollows == 0);
    CHECK(p.depth == before);
  }
  {
    Pool p = poolWithClosedRing(5, 0.0, 5.0);
    const std::vector<double> before = p.depth;
    CHECK(limitUnchartedExtrema(p.mesh, kTolerance, p.depth, closedRingRun()).closedRingHollows == 0);
    CHECK(p.depth == before);
  }
  {
    Pool p = poolWithClosedRing(5, kPlain, 5.0);
    p.mesh.onFrame[static_cast<std::size_t>(at(kMiddle, kMiddle))] = 1;
    const std::vector<double> before = p.depth;
    CHECK(limitUnchartedExtrema(p.mesh, kTolerance, p.depth, closedRingRun()).closedRingHollows == 0);
    CHECK(p.depth == before);
  }
}

// Build triangle list and constrained level edges for a square Pool (for exact 2-colouring tests).
void attachGridFaces(Pool &p)
{
  p.mesh.faces.clear();
  p.mesh.levelEdges.clear();
  for (int y = 0; y < kSide - 1; ++y)
  {
    for (int x = 0; x < kSide - 1; ++x)
    {
      const int a = at(x, y), b = at(x + 1, y), c = at(x + 1, y + 1), d = at(x, y + 1);
      const bool lineA = p.mesh.role[static_cast<std::size_t>(a)] == LimiterRole::Line;
      const bool lineC = p.mesh.role[static_cast<std::size_t>(c)] == LimiterRole::Line;
      if (lineA && lineC)
      {
        p.mesh.faces.push_back({a, b, d});
        p.mesh.faces.push_back({b, c, d});
      }
      else
      {
        p.mesh.faces.push_back({a, b, c});
        p.mesh.faces.push_back({a, c, d});
      }
    }
  }
  for (const LimiterEdge &e : p.mesh.edges)
  {
    const auto u = static_cast<std::size_t>(e.u);
    const auto v = static_cast<std::size_t>(e.v);
    if (p.mesh.role[u] == LimiterRole::Line && p.mesh.role[v] == LimiterRole::Line &&
        std::abs(p.depth[u] - p.depth[v]) <= 1e-9)
      p.mesh.levelEdges.push_back(std::minmax(e.u, e.v));
  }
  std::sort(p.mesh.levelEdges.begin(), p.mesh.levelEdges.end());
}

// #270: shoal closed isobath with no shallower chart level stays untouched and is counted.
LL_TEST(limiter_keeps_shoal_closed_ring)
{
  Pool p = poolWithClosedRing(5, kPlain, -5.0);
  const std::vector<double> before = p.depth;
  const LimiterStats stats = limitUnchartedExtrema(p.mesh, kTolerance, p.depth, closedRingRun());
  CHECK(stats.closedRingShoals == 0);
  CHECK(stats.closedRingNoNextLevel == 1);
  CHECK(p.depth == before);
}

// #270: shoal closed ring (5 m) with next shallower chart level 2 m ramps from 5.0 m to 2.1 m at its skeleton.
LL_TEST(limiter_ramps_shoal_closed_ring_to_next_level_minus_01)
{
  Pool p = poolWithClosedRing(5, 5.0, -3.0);
  for (int y = kMiddle - 4; y <= kMiddle + 4; ++y)
    for (int x = kMiddle - 4; x <= kMiddle + 4; ++x)
      p.depth[static_cast<std::size_t>(at(x, y))] = 4.0; // interior strictly shallower than 5.0 m
  p.mesh.chartLevels = {2.0, 5.0, 10.0};
  const auto top = static_cast<std::size_t>(at(kMiddle, kMiddle));
  const auto nearRim = static_cast<std::size_t>(at(kMiddle + 4, kMiddle));
  const LimiterStats stats = limitUnchartedExtrema(p.mesh, kTolerance, p.depth, closedRingRun());
  CHECK(stats.closedRingShoals == 1);
  CHECK(stats.closedRingShoalNodes > 0);
  CHECK(std::abs(p.depth[top] - 2.1) < 1e-12);
  CHECK(p.depth[nearRim] > p.depth[top]);
  CHECK(p.depth[nearRim] < 5.0);
}

// #270: 2-colouring resolves a closed ring surrounded by an empty ring of the SAME level.
LL_TEST(limiter_two_colors_ring_among_same_level_rings)
{
  Pool p = poolWithClosedRing(4, 10.0, 5.0);
  // Add an outer empty closed ring at the exact same level 10.0 (radius 8); set annulus (5..7) to 10.0 (no evidence).
  for (int y = 0; y < kSide; ++y)
  {
    for (int x = 0; x < kSide; ++x)
    {
      const int r = std::max(std::abs(x - kMiddle), std::abs(y - kMiddle));
      const auto idx = static_cast<std::size_t>(at(x, y));
      if (r == 8)
      {
        p.mesh.role[idx] = LimiterRole::Line;
        p.mesh.closedLine[idx] = 1;
        p.depth[idx] = 10.0;
      }
      else if (r > 4 && r < 8)
      {
        p.mesh.role[idx] = LimiterRole::Free;
        p.depth[idx] = 10.0;
      }
      else if (r > 8)
      {
        // Beyond the outer 10 m ring: deeper water (15 m) -> annulus is shallower (<10), inner ring is DEEP (>10).
        p.depth[idx] = 15.0;
      }
    }
  }
  // Place an exact 10.0 m sounding inside the annulus: must NOT vote for either side.
  const auto exactSnd = static_cast<std::size_t>(at(kMiddle + 6, kMiddle));
  p.mesh.role[exactSnd] = LimiterRole::Sounding;
  p.depth[exactSnd] = 10.0;
  attachGridFaces(p);
  const auto top = static_cast<std::size_t>(at(kMiddle, kMiddle));
  const LimiterStats stats = limitUnchartedExtrema(p.mesh, kTolerance, p.depth, closedRingRun());
  CHECK(stats.closedRingContradictions == 0);
  CHECK(stats.closedRingHollows == 1);
  CHECK(std::abs(p.depth[top] - 10.1) < 1e-12);
}

// #270: contradictory 2-colouring evidence outside a ring is counted and left untouched.
LL_TEST(limiter_counts_contradictory_closed_ring_with_faces)
{
  Pool p = poolWithClosedRing(5, kPlain, 5.0);
  const auto conflict = static_cast<std::size_t>(at(kMiddle + 6, kMiddle));
  p.mesh.role[conflict] = LimiterRole::Sounding;
  p.depth[conflict] = kPlain + 3.0;
  attachGridFaces(p);
  const std::vector<double> before = p.depth;
  const LimiterStats stats = limitUnchartedExtrema(p.mesh, kTolerance, p.depth, closedRingRun());
  CHECK(stats.closedRingHollows == 0);
  CHECK(stats.closedRingContradictions == 1);
  CHECK(p.depth == before);
}

// #270 SWE review: uniform 10.05 m inside a 10.0 m deep ring must NOT stay flat; it ramps to 10.1 m at skeleton.
LL_TEST(limiter_ramps_uniform_10_05_pocket_to_10_1)
{
  Pool p = poolWithClosedRing(5, 10.0, 0.05);
  for (int y = kMiddle - 4; y <= kMiddle + 4; ++y)
    for (int x = kMiddle - 4; x <= kMiddle + 4; ++x)
      p.depth[static_cast<std::size_t>(at(x, y))] = 10.05;
  p.depth[static_cast<std::size_t>(at(kMiddle, kMiddle))] = 10.2; // seed hollow above tolerance so sweep sees pocket
  const auto top = static_cast<std::size_t>(at(kMiddle, kMiddle));
  const auto nearRim = static_cast<std::size_t>(at(kMiddle + 4, kMiddle));
  const LimiterStats stats = limitUnchartedExtrema(p.mesh, kTolerance, p.depth, closedRingRun());
  CHECK(stats.closedRingHollows == 1);
  CHECK(std::abs(p.depth[top] - 10.1) < 1e-12);
  CHECK(p.depth[nearRim] < p.depth[top]);
  CHECK(p.depth[nearRim] > 10.0);
}

// #270 SWE review: an island (shore z == 0) inside a closed deep ring is chart data; leave pocket untouched.
LL_TEST(limiter_keeps_closed_ring_with_island)
{
  Pool p = poolWithClosedRing(5, kPlain, 5.0);
  const auto island = static_cast<std::size_t>(at(kMiddle + 3, kMiddle + 3));
  p.mesh.role[island] = LimiterRole::Line;
  p.depth[island] = 0.0;
  const std::vector<double> before = p.depth;
  const LimiterStats stats = limitUnchartedExtrema(p.mesh, kTolerance, p.depth, closedRingRun());
  CHECK(stats.closedRingHollows == 0);
  CHECK(p.depth == before);
}

// #270 SWE review: an exact sounding sitting right on the closed ring does not vote and leaves depth clean.
LL_TEST(limiter_handles_exact_sounding_on_ring)
{
  Pool p = poolWithClosedRing(5, kPlain, 5.0);
  const auto onRing = static_cast<std::size_t>(at(kMiddle + 5, kMiddle));
  p.mesh.role[onRing] = LimiterRole::Sounding;
  p.depth[onRing] = kPlain;
  attachGridFaces(p);
  const auto top = static_cast<std::size_t>(at(kMiddle, kMiddle));
  const LimiterStats stats = limitUnchartedExtrema(p.mesh, kTolerance, p.depth, closedRingRun());
  CHECK(stats.closedRingContradictions == 0);
  CHECK(p.depth[onRing] == kPlain);
  CHECK(p.depth[top] <= kPlain + 5.0);
}
