// #288: the surface is a function of the chart, not of the order in which the chart lists its objects or of the way it
// is turned by right angles; and it puts no top and no bottom where the chart has none.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <vector>

#include "chart_ops.h"
#include "chart_quantizer.h"
#include "compartment_checks.h"
#include "densify.h"
#include "depare_contour.h"
#include "geomorph/confidence.h"
#include "interpolate/curved_tin.h"
#include "interpolate/sample.h"
#include "test_harness.h"

using namespace leadline;

namespace
{

constexpr double kSideM = 500.0;

double slope(double x, double y) { return 20.0 + 0.04 * x + 0.008 * y; }

enum class Listed : char
{
  Forward,
  Backward
};

// Seven rows of seven soundings on an even slope and two charted isobaths across it. With `plane` the isobaths lie on
// the slope; else they run straight up the chart and disagree with it by up to 4 m. `loose`: no four soundings on one
// circle, for of those the Delaunay triangulation is not one but two, and a turned chart may get the other.
SparseChart slopeChart(Listed listed, int quarterTurns, bool plane, bool loose = false)
{
  SparseChart chart;
  chart.scaleX = chart.scaleY = 1000.0;
  const Quantizer q = quantizerFromChart(chart);
  const auto placed = [&](double x, double y)
  {
    for (int k = 0; k < quarterTurns; ++k)
    {
      const double turned = kSideM - y;
      y = x;
      x = turned;
    }
    return q.toGrid(x, y);
  };
  for (int j = 0; j < 7; ++j)
  {
    for (int i = 0; i < 7; ++i)
    {
      const double x = std::floor(kSideM * i / 6.0) + (loose && i % 6 != 0 ? (i * 7 + j * 5) % 11 : 0);
      const double y = std::floor(kSideM * j / 6.0) + (loose && j % 6 != 0 ? (i * 3 + j * 8) % 13 : 0);
      chart.soundings.push_back({placed(x, y), slope(x, y)});
    }
  }
  for (const double level : {25.0, 35.0})
  {
    std::vector<Point> line;
    for (double y = 0.0; y <= kSideM; y += 50.0)
    {
      line.push_back(placed((level - 20.0 - (plane ? 0.008 * y : 0.0)) / 0.04, y));
    }
    if (listed == Listed::Backward)
    {
      std::reverse(line.begin(), line.end());
    }
    chart.contours.push_back({level, lineSegments(line)});
  }
  if (listed == Listed::Backward)
  {
    std::reverse(chart.soundings.begin(), chart.soundings.end());
    std::reverse(chart.contours.begin(), chart.contours.end());
  }
  return chart;
}

SurfaceBuild built(const SparseChart &chart)
{
  SurfaceParams params;
  params.densify.interval = 2.0;
  params.densify.maxDepth = 40.0;
  return buildSurface(chart, surface::kDefaultSurfaceMethod, params);
}

std::size_t pieces(const SurfaceBuild &b)
{
  std::size_t n = 0;
  for (const IsoLevel &l : b.isobaths)
  {
    n += l.segs.size();
  }
  return n;
}

struct Node
{
  double x = 0.0;
  double y = 0.0;
  double z = 0.0;
};

// Vertices of the solved surface on the unturned chart, in one order.
std::vector<Node> nodesOf(const SurfaceBuild &b, const SparseChart &chart, int quarterTurns)
{
  const Quantizer q = quantizerFromChart(chart);
  const TinField &tin = b.tin;
  std::vector<Node> out;
  for (std::size_t i = 0; i < tin.depth.size(); ++i)
  {
    double x = q.toWorldX(tin.ct.mesh.vertices[i].x);
    double y = q.toWorldY(tin.ct.mesh.vertices[i].y);
    for (int k = 0; k < quarterTurns; ++k)
    {
      const double back = kSideM - x;
      x = y;
      y = back;
    }
    out.push_back({std::round(x * 1000.0), std::round(y * 1000.0), tin.depth[i]});
  }
  std::sort(out.begin(), out.end(),
            [](const Node &a, const Node &b) { return std::array{a.x, a.y} < std::array{b.x, b.y}; });
  return out;
}

void checkSame(int quarterTurns, Listed listed)
{
  const SparseChart first = slopeChart(Listed::Forward, 0, false, true);
  const SparseChart second = slopeChart(listed, quarterTurns, false, true);
  const SurfaceBuild one = built(first);
  const SurfaceBuild two = built(second);
  const std::vector<Node> a = nodesOf(one, first, 0);
  const std::vector<Node> b = nodesOf(two, second, quarterTurns);
  std::printf("  turns=%d nodes %zu %zu pieces %zu %zu\n", quarterTurns, a.size(), b.size(), pieces(one), pieces(two));
  CHECK(pieces(one) == pieces(two));
  CHECK(a.size() == b.size());
  double apart = 0.0;
  double deeper = 0.0;
  for (std::size_t i = 0; i < std::min(a.size(), b.size()); ++i)
  {
    apart = std::max(apart, std::hypot(a[i].x - b[i].x, a[i].y - b[i].y));
    deeper = std::max(deeper, std::abs(a[i].z - b[i].z));
  }
  std::printf("  apart=%g grid steps, %g m\n", apart, deeper);
  CHECK(apart <= (quarterTurns == 0 ? 0.0 : 1.0));
  CHECK(deeper < 1e-3); // the solver stops at a ten-thousandth of the largest step
}

} // namespace

LL_TEST(surface_does_not_depend_on_the_order_of_the_chart) { checkSame(0, Listed::Backward); }

LL_TEST(surface_does_not_depend_on_a_quarter_turn_of_the_chart)
{
  checkSame(1, Listed::Forward);
  checkSame(2, Listed::Backward);
}

LL_TEST(surface_of_a_plane_stays_a_plane_when_its_faces_are_curved)
{
  const SparseChart chart = slopeChart(Listed::Forward, 0, true, true);
  const Quantizer q = quantizerFromChart(chart);
  TinField tin = built(chart).tin;
  const auto want = [&q](Point p) { return slope(q.toWorldX(p.x), q.toWorldY(p.y)); };
  std::transform(tin.ct.mesh.vertices.begin(), tin.ct.mesh.vertices.end(), tin.depth.begin(), want);
  const std::vector<bool> water(tin.ct.mesh.triangles.size(), false);
  const CurvingStats stats = curveTin(tin, water, {25.0, 35.0});
  const TinField drawn = drawTin(tin, {.turnDeg = 0.0}).tin;
  double off = 0.0;
  for (std::size_t i = 0; i < drawn.depth.size(); ++i)
  {
    off = std::max(off, std::abs(drawn.depth[i] - want(drawn.ct.mesh.vertices[i])));
  }
  CHECK(stats.limitedSlopes == 0);
  CHECK(stats.extremaRounds == 1);
  CHECK(drawn.depth.size() > tin.depth.size());
  CHECK(off < 1e-9);
}

LL_TEST(surface_adds_no_top_or_bottom_where_isobaths_and_soundings_disagree)
{
  for (const int turns : {0, 1})
  {
    const SurfaceBuild b = built(slopeChart(Listed::Forward, turns, false));
    std::printf("  left=%d worst=%g m\n", b.tensionStats.curvedExtremaLeft, b.tensionStats.curvedExtremaWorstM);
    CHECK(b.tensionStats.curvedExtremaLeft == 0);
  }
}

// #292: an isobath restored on the border of two depth areas shapes the surface as a charted one does, and the drawn
// surface still knows that it is not charted.
LL_TEST(surface_takes_a_restored_isobath_as_a_charted_one)
{
  SparseChart restored = slopeChart(Listed::Forward, 0, false, true);
  const Quantizer q = quantizerFromChart(restored);
  const auto area = [&q](double x0, double x1, double least, double most)
  {
    std::vector<Point> ring;
    for (double y = 0.0; y <= kSideM; y += 50.0)
      ring.push_back(q.toGrid(x0, y));
    for (double y = kSideM; y >= 0.0; y -= 50.0)
      ring.push_back(q.toGrid(x1, y));
    ring.push_back(ring.front());
    return DeparePolygon{least, most, lineSegments(ring)};
  };
  restored.depare = {area(0, 250, 0.0, 30.0), area(250, kSideM, 30.0, 50.0)};
  std::erase_if(restored.soundings, [&q](const Sounding &s) { return std::abs(q.toWorldX(s.pos.x) - 250.0) < 40.0; });
  SparseChart charted = withRestoredIsobaths(restored);
  std::size_t marked = 0;
  for (Contour &c : charted.contours)
  {
    for (Segment &s : c.segments)
    {
      marked += s.restored ? 1 : 0;
      s.restored = false;
    }
  }
  CHECK(marked == 10);
  const SurfaceBuild one = built(restored);
  const SurfaceBuild two = built(charted);
  CHECK(one.tin.depth == two.tin.depth);
  CHECK(one.landMask == two.landMask);
  CHECK(pieces(one) == pieces(two));

  const TinField drawn = drawTin(one.tin, {.undrawn = &one.landMask}).tin;
  const ConfidenceLayer less = ConfidenceField(restored).layer(drawn, restored.land);
  const ConfidenceLayer more = ConfidenceField(charted).layer(drawn, charted.land);
  int onLine = 0;
  for (std::size_t i = 0; i < drawn.depth.size(); ++i)
  {
    const Point p = drawn.ct.mesh.vertices[i];
    if (p.x == q.toGrid(250, 0).x && q.toWorldY(p.y) > 100.0 && q.toWorldY(p.y) < 400.0)
    {
      ++onLine;
      CHECK(std::abs(drawn.depth[i] - 30.0) < 1e-9);
      CHECK(less.vertices[i].value < more.vertices[i].value);
    }
  }
  CHECK(onLine > 0);
}
