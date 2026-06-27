#include <cmath>
#include <vector>

#include "chart.h"
#include "point.h"
#include "test_harness.h"
#include "validate/section_probe.h"

using namespace leadline;

namespace
{

bool near(double a, double b, double eps = 1e-6) { return std::fabs(a - b) < eps; }

SparseChart chartWithContourAt(Point a, Point b)
{
  Contour c;
  c.level = 10.0;
  c.segments.push_back(Segment{a, b});
  SparseChart chart;
  chart.contours.push_back(c);
  return chart;
}

} // namespace

// Contour present → contour mode, side = 4*s, s = nearest segment length.
LL_TEST(probe_region_contour_mode)
{
  // vertical segment at x=10, y in [-50,50] (length 100); centre (0,0) → contour mode, s = 100.
  const SparseChart chart = chartWithContourAt(Point{10, -50}, Point{10, 50});
  const ProbeRegion r = probeRegion(chart, Point{0, 0});
  CHECK(r.contourMode);
  CHECK(near(r.sGrid, 100.0));
  CHECK(near(r.dcGrid, 10.0));
  CHECK(near(r.side, 400.0)); // 4 * s
}

// Any source contour present → size from s (its vertex step), even if a sounding is nearer and the
// contour is far. s is the chart's stable density measure; d off a lone sounding must not drive the window.
LL_TEST(probe_region_uses_s_when_any_contour_present)
{
  SparseChart chart = chartWithContourAt(Point{1000, -5}, Point{1000, 5});            // far, length 10
  chart.soundings.push_back(Sounding{Point{0, 30}, 7.0, SoundingRole::Cartographic}); // nearer, but ignored for sizing
  const ProbeRegion r = probeRegion(chart, Point{0, 0});
  CHECK(r.contourMode);
  CHECK(near(r.sGrid, 10.0));
  CHECK(near(r.side, 40.0)); // 4 * s, NOT 4 * d
}

// Only on a contour-free chart does the nearest-datum fallback apply: side = 4*d.
LL_TEST(probe_region_fallback_when_no_contours)
{
  SparseChart chart; // soundings only
  chart.soundings.push_back(Sounding{Point{0, 30}, 7.0, SoundingRole::Cartographic});
  const ProbeRegion r = probeRegion(chart, Point{0, 0});
  CHECK(!r.contourMode);
  CHECK(near(r.dGrid, 30.0));
  CHECK(near(r.side, 120.0)); // 4 * d
}

// NeatlineSupport soundings are scaffolding, not data — excluded from the nearest-datum search (095).
LL_TEST(probe_region_ignores_neatline_support)
{
  SparseChart chart;                                                                    // no contours
  chart.soundings.push_back(Sounding{Point{0, 5}, 0.0, SoundingRole::NeatlineSupport}); // near but ignored
  chart.soundings.push_back(Sounding{Point{0, 40}, 7.0, SoundingRole::Cartographic});   // the real datum
  const ProbeRegion r = probeRegion(chart, Point{0, 0});
  CHECK(near(r.dGrid, 40.0));
}

// Determinism: same chart + centre → identical region (no wall-clock / hash-order).
LL_TEST(probe_region_deterministic)
{
  const SparseChart chart = chartWithContourAt(Point{10, -50}, Point{10, 50});
  const ProbeRegion a = probeRegion(chart, Point{0, 0});
  const ProbeRegion b = probeRegion(chart, Point{0, 0});
  CHECK(a.side == b.side && a.charLen == b.charLen && a.contourMode == b.contourMode);
}

// Central-difference normal on an analytic planar slope z = 2*x + 3*y → gradient is exactly (2,3).
LL_TEST(central_gradient_matches_analytic_slope)
{
  const int n = 5;
  std::vector<double> wx(n), wy(n), z(static_cast<std::size_t>(n * n));
  std::vector<char> valid(static_cast<std::size_t>(n * n), 1);
  for (int k = 0; k < n; ++k)
  {
    wx[k] = 10.0 * k;
    wy[k] = 10.0 * k;
  }
  for (int j = 0; j < n; ++j)
  {
    for (int i = 0; i < n; ++i)
    {
      z[static_cast<std::size_t>(j * n + i)] = 2.0 * wx[i] + 3.0 * wy[j];
    }
  }
  const GridView v{z, valid, n, wx, wy};
  const Grad2 a = centralGradient(v, 2, 2); // interior
  CHECK(a.ok && near(a.gx, 2.0) && near(a.gy, 3.0));
  const Grad2 b = centralGradient(v, 0, 0); // border (one-sided) still exact on a plane
  CHECK(b.ok && near(b.gx, 2.0) && near(b.gy, 3.0));
}

// An off-mesh neighbour makes the gradient undefined → false (probe marks the node n/a).
LL_TEST(central_gradient_false_on_invalid_neighbor)
{
  const int n = 5;
  std::vector<double> wx(n), wy(n), z(static_cast<std::size_t>(n * n), 0.0);
  std::vector<char> valid(static_cast<std::size_t>(n * n), 1);
  for (int k = 0; k < n; ++k)
  {
    wx[k] = 10.0 * k;
    wy[k] = 10.0 * k;
  }
  valid[static_cast<std::size_t>(2 * n + 3)] = 0;                  // node (i=3,j=2) off-mesh
  CHECK(!centralGradient(GridView{z, valid, n, wx, wy}, 2, 2).ok); // query (2,2) needs (3,2)
}

// probeTrust: coverage rollup from grid validity + edges + geo sections (#103/#104 R1)
LL_TEST(probe_trust)
{
  // full window: all on-mesh, sections exist, edges measurable
  CHECK(probeTrust(100, 100, 40, 51, true).coverage == ProbeCoverage::Full);
  // weak: < 60% nodes on-mesh
  CHECK(probeTrust(50, 100, 40, 51, true).coverage == ProbeCoverage::Weak);
  // weak: all edges sliver (measured == 0), even if nodes on-mesh (case BANK-1)
  CHECK(probeTrust(100, 100, 0, 51, true).coverage == ProbeCoverage::Weak);
  // partial: some off-mesh / some edges sliver
  CHECK(probeTrust(80, 100, 18, 51, true).coverage == ProbeCoverage::Partial);
  // partial: nodes exist, but geo-sections didn't settle -> not Full
  CHECK(probeTrust(100, 100, 40, 51, false).coverage == ProbeCoverage::Partial);
}
