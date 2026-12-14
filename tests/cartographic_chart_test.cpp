// 095 — synthetic chart as honest cartographic sparse input. Invariants of NEW formulation:
// chart carries cartographic marks (pits/banks/thalweg) + neatline support for triangulation, NOT
// regular DEM grid (else naive partially sees truth, JOURNEY §58). Print numbers to stderr —
// also baseline report for task 096.
#include <cmath>
#include <cstddef>
#include <cstdio>

#include "seabed.h"
#include "seabed_sampling.h"
#include "stage4.h"
#include "test_harness.h"
#include "validate/error_metrics.h"

using namespace leadline;

namespace
{

constexpr int kN = 401;
constexpr double kD = 2.5;
constexpr double kHi = (kN - 1) * kD; // world extent 0..1000 (as in headline_gate)
constexpr int kSoundingStep = 10;     // buildStage4Mesh::soundingStep

Stage4Mesh scene()
{
  const TruthField truth = sampleSeabed(SeabedParams{}, GridSpec{kN, kN, 0.0, 0.0, kD, kD});
  return buildStage4Mesh(truth);
}

bool onNeatline(double wx, double wy)
{
  return std::fabs(wx) < 1.0 || std::fabs(wx - kHi) < 1.0 || std::fabs(wy) < 1.0 || std::fabs(wy - kHi) < 1.0;
}

} // namespace

// Chart carries BOTH types of points: cartographic observations and neatline support for triangulation.
LL_TEST(cartographic_chart_carries_both_sounding_roles)
{
  const Stage4Mesh m = scene();
  int carto = 0;
  int support = 0;
  for (const Sounding &s : m.chart.soundings)
  {
    (s.role == SoundingRole::NeatlineSupport ? support : carto)++;
  }
  std::fprintf(stderr, "  095 roles: cartographic=%d neatline-support=%d total=%zu\n", carto, support,
               m.chart.soundings.size());
  CHECK(carto > 0);
  CHECK(support > 0);
}

// Role semantics: support lies on field edge (support for open triangulation), cartographic — interior.
LL_TEST(neatline_support_on_boundary_cartographic_in_interior)
{
  const Stage4Mesh m = scene();
  for (const Sounding &s : m.chart.soundings)
  {
    const double wx = m.quant.toWorldX(s.pos.x);
    const double wy = m.quant.toWorldY(s.pos.y);
    if (s.role == SoundingRole::NeatlineSupport)
    {
      CHECK(onNeatline(wx, wy)); // support — only on edge
    }
    else
    {
      CHECK(!onNeatline(wx, wy)); // observation — strictly interior
    }
  }
}

// Cartographic soundings cover both channel and outside background (project region classifier).
LL_TEST(cartographic_soundings_cover_channel_and_outside)
{
  const Stage4Mesh m = scene();
  const SeabedParams p;
  int inChannel = 0;
  int outside = 0;
  for (const Sounding &s : m.chart.soundings)
  {
    if (s.role != SoundingRole::Cartographic)
    {
      continue;
    }
    const double wx = m.quant.toWorldX(s.pos.x);
    const double wy = m.quant.toWorldY(s.pos.y);
    (regionOf(p, wx, wy) == Region::Channel ? inChannel : outside)++;
  }
  std::fprintf(stderr, "  095 cartographic: channel=%d outside=%d\n", inChannel, outside);
  CHECK(inChannel > 0);
  CHECK(outside > 0);
}

// Cartographic marks sit on real relief (shoals and pits), not on flat background:
// depth spread >= isobath interval (5 m) -> both bank and pit/channel exist.
LL_TEST(cartographic_soundings_span_relief)
{
  const Stage4Mesh m = scene();
  double lo = 1e18;
  double hi = -1e18;
  for (const Sounding &s : m.chart.soundings)
  {
    if (s.role != SoundingRole::Cartographic)
    {
      continue;
    }
    lo = std::min(lo, s.depth);
    hi = std::max(hi, s.depth);
  }
  std::fprintf(stderr, "  095 cartographic depth span: [%.2f .. %.2f] = %.2f m\n", lo, hi, hi - lo);
  CHECK(hi - lo >= 5.0);
}

// NOT a regular DEM grid: cartographic soundings far fewer than regular
// sample at same step would give (root of §58 defect — naive ceased to be honest baseline).
LL_TEST(cartographic_soundings_are_not_a_regular_grid)
{
  const Stage4Mesh m = scene();
  int carto = 0;
  for (const Sounding &s : m.chart.soundings)
  {
    carto += (s.role == SoundingRole::Cartographic) ? 1 : 0;
  }
  const int regular = (kN / kSoundingStep) * (kN / kSoundingStep); // what regular sample would give
  std::fprintf(stderr, "  095 not-a-grid: cartographic=%d vs regular-grid=%d\n", carto, regular);
  CHECK(carto * 4 < regular);
}

// 094/095: 5 m isobath at dock does NOT coincide with wall — contour and wall remain separate objects
// (no vertex of 5 m contour lies exactly on wall vertex).
LL_TEST(five_meter_isobath_not_coincident_with_wall)
{
  const Stage4Mesh m = scene();
  REQUIRE(!m.chart.walls.empty());
  int fiveMeterSegs = 0;
  int coincident = 0;
  for (const Contour &c : m.chart.contours)
  {
    if (std::fabs(c.level - 5.0) > 1e-9)
    {
      continue;
    }
    for (const Segment &s : c.segments)
    {
      ++fiveMeterSegs;
      for (const Wall &w : m.chart.walls)
      {
        for (const Point &wp : w.line)
        {
          coincident += (s.a == wp || s.b == wp) ? 1 : 0;
        }
      }
    }
  }
  std::fprintf(stderr, "  095 5m-isobath: segs=%d coincident-with-wall-vertex=%d\n", fiveMeterSegs, coincident);
  REQUIRE(fiveMeterSegs > 0);
  CHECK(coincident == 0);
}
