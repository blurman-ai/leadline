// #288: the water between the shore and the first soundings is water. It gets a surface like the rest of the chart.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>
#include <utility>
#include <vector>

#include "cdt.h"
#include "chart_ops.h"
#include "chart_quantizer.h"
#include "compartment_checks.h"
#include "contour_tin.h"
#include "densify.h"
#include "geomorph/chart_forms.h"
#include "interpolate/chart_object_mesh.h"
#include "land_mask.h"
#include "test_harness.h"
#include "tin_build.h"

using namespace leadline;

namespace
{

constexpr double kLengthM = 3000.0;
constexpr double kFirstRowM = 200.0; // from the shore to the first soundings
constexpr double kStepM = 50.0;      // between the vertices of the shore

double shoreAt(double x) { return 120.0 * std::sin(x / 250.0); }
double bottom(double x, double y) { return 0.03 * (y - shoreAt(x)); }

// A winding shore, land south of it, three rows of soundings off it and one charted isobath past them.
SparseChart shoreChart(WallType type = WallType::Coastline, double heightM = 0.0)
{
  SparseChart chart;
  chart.scaleX = chart.scaleY = 100.0;
  const Quantizer q = quantizerFromChart(chart);
  std::vector<Point> line;
  for (double x = 0.0; x <= kLengthM; x += kStepM)
  {
    line.push_back(q.toGrid(x, shoreAt(x)));
  }
  chart.walls.push_back(Wall{line, type, heightM});
  std::vector<Point> ring = line;
  ring.push_back(q.toGrid(kLengthM, -500.0));
  ring.push_back(q.toGrid(0.0, -500.0));
  ring.push_back(line.front());
  chart.land.push_back(LandArea{lineSegments(ring)});
  for (int row = 1; row <= 3; ++row)
  {
    for (double x = 100.0; x < kLengthM; x += 200.0)
    {
      const double y = shoreAt(x) + kFirstRowM * row;
      const double z = type == WallType::Quay ? 12.0 : bottom(x, y);
      chart.soundings.push_back({q.toGrid(x, y), z});
    }
  }
  std::vector<Point> isobath;
  for (double x = 0.0; x <= kLengthM; x += kStepM)
  {
    isobath.push_back(q.toGrid(x, shoreAt(x) + 4.0 * kFirstRowM));
  }
  chart.contours.push_back({24.0, lineSegments(isobath)});
  return chart;
}

using P2 = std::array<double, 2>;

double sharpestTurn(const std::vector<P2> &line, double chord)
{
  std::vector<P2> even = {line.front()};
  double worst = 0.0;
  for (const P2 &p : line)
  {
    while (std::hypot(p[0] - even.back()[0], p[1] - even.back()[1]) >= chord)
    {
      const P2 a = even.back();
      const double s = chord / std::hypot(p[0] - a[0], p[1] - a[1]);
      even.push_back({a[0] + s * (p[0] - a[0]), a[1] + s * (p[1] - a[1])});
    }
  }
  for (std::size_t i = 2; i < even.size(); ++i)
  {
    const P2 u = {even[i - 1][0] - even[i - 2][0], even[i - 1][1] - even[i - 2][1]};
    const P2 w = {even[i][0] - even[i - 1][0], even[i][1] - even[i - 1][1]};
    worst = std::max(worst, std::abs(std::atan2(u[0] * w[1] - u[1] * w[0], u[0] * w[0] + u[1] * w[1])) * 57.29578);
  }
  return worst;
}

// The segments of a level away from the ends of the chart, joined end to end into lines.
std::vector<std::vector<P2>> joined(const IsoLevel &iso, const Quantizer &q)
{
  using Key = std::pair<long long, long long>;
  std::map<Key, std::vector<Key>> next;
  std::map<Key, P2> place;
  const auto keyOf = [&](double x, double y)
  {
    const Key k = {std::llround(16.0 * x), std::llround(16.0 * y)};
    place[k] = {x / q.scaleX(), y / q.scaleY()};
    return k;
  };
  for (const IsoSeg &g : iso.segs)
  {
    const Key a = keyOf(g.ax, g.ay);
    const Key b = keyOf(g.bx, g.by);
    const double middle = 0.5 * (place[a][0] + place[b][0]);
    if (a != b && middle > 300.0 && middle < kLengthM - 300.0)
    {
      next[a].push_back(b);
      next[b].push_back(a);
    }
  }
  std::vector<std::vector<P2>> lines;
  std::set<Key> seen;
  for (const auto &[start, around] : next)
  {
    if (around.size() != 1 || !seen.insert(start).second)
    {
      continue;
    }
    std::vector<P2> line = {place[start]};
    Key here = start;
    for (bool on = true; on;)
    {
      const auto &to = next[here];
      const auto it = std::find_if(to.begin(), to.end(), [&](const Key &k) { return seen.count(k) == 0; });
      on = it != to.end();
      if (on)
      {
        here = *it;
        seen.insert(here);
        line.push_back(place[here]);
      }
    }
    lines.push_back(line);
  }
  return lines;
}

} // namespace

LL_TEST(shore_strip_has_vertices_between_the_shore_and_the_first_soundings)
{
  const SparseChart chart = shoreChart();
  const CdtInput in = cdtInputFromChart(chart);
  const TinField base = buildTinField(delaunayConstrained(in.nodes, in.constraints), in.depth);
  const TensionSurfaceResult s = buildTensionSurface(base, in, chart, classifyChart(base, chart));
  const Quantizer q = quantizerFromChart(chart);
  int between = 0;
  for (std::size_t i = in.nodes.size(); i < s.input.nodes.size(); ++i)
  {
    const double off = q.toWorldY(s.input.nodes[i].y) - shoreAt(q.toWorldX(s.input.nodes[i].x));
    between += off > 0.1 * kFirstRowM && off < 0.9 * kFirstRowM ? 1 : 0;
  }
  std::printf("    vertices between: %d\n", between);
  CHECK(between > 100);
  const std::vector<int> objects = labelChartObjects(in);
  const std::vector<bool> land = landFaceMask(s.tin, chart);
  const DirectObjectEdgeStats direct = countDirectObjectEdges(
      DirectEdgeCheckInput{&s.tin, &land, &objects, &in.constraints, static_cast<int>(in.nodes.size())});
  CHECK(direct.remainingSplittable == 0);
}

LL_TEST(shore_strip_isobaths_turn_no_sharper_than_the_shore)
{
  constexpr double kChordM = 40.0;
  constexpr double kMarginDeg = 5.0;
  const SparseChart chart = shoreChart();
  const Quantizer q = quantizerFromChart(chart);
  const SurfaceBuild s = buildSurface(chart, surface::kDefaultSurfaceMethod, SurfaceParams{});
  std::vector<P2> shore;
  for (const Point &p : chart.walls.front().line)
  {
    shore.push_back({q.toWorldX(p.x), q.toWorldY(p.y)});
  }
  const double most = sharpestTurn(shore, kChordM);
  double worst = 0.0;
  for (const IsoLevel &iso : contourLevelsMasked(s.tin, {1.0, 2.0, 3.0, 4.0, 5.0}, s.landMask))
  {
    for (const std::vector<P2> &line : joined(iso, q))
    {
      worst = std::max(worst, sharpestTurn(line, kChordM));
    }
  }
  std::printf("    sharpest turn: shore %.1f deg, isobaths %.1f deg\n", most, worst);
  CHECK(worst > 0.0);
  CHECK(worst <= most + kMarginDeg);
}

// The top of a quay is not a bottom: the water beside it is as deep as its soundings.
LL_TEST(shore_strip_beside_a_quay_keeps_the_depth_of_the_water)
{
  const SparseChart chart = shoreChart(WallType::Quay, 3.0);
  const SurfaceBuild s = buildSurface(chart, surface::kDefaultSurfaceMethod, SurfaceParams{});
  double least = 1e9;
  const Quantizer q = quantizerFromChart(chart);
  std::vector<bool> water(s.input.nodes.size(), false);
  for (std::size_t f = 0; f < s.landMask.size(); ++f)
  {
    if (!s.landMask[f])
    {
      const Triangle &t = s.tin.ct.mesh.triangles[f];
      water[t.a] = water[t.b] = water[t.c] = true;
    }
  }
  int beside = 0;
  for (std::size_t i = static_cast<std::size_t>(s.originalNodeCount); i < s.input.nodes.size(); ++i)
  {
    const double x = q.toWorldX(s.input.nodes[i].x);
    const double off = q.toWorldY(s.input.nodes[i].y) - shoreAt(x);
    if (x > 200.0 && x < kLengthM - 200.0 && off > 0.0 && off < kFirstRowM && water[i] &&
        s.tin.quayFeet[i] == QuayFoot::None)
    {
      ++beside;
      least = std::min(least, s.input.depth[i]);
    }
  }
  std::printf("    vertices beside the quay: %d, the shallowest %.2f m\n", beside, least);
  CHECK(beside > 20);
  CHECK(least > 11.0);
}
