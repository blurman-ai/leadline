// #288 rule M4: soundings which are not local extrema must not concentrate anything around themselves.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <vector>

#include "cdt.h"
#include "chart_ops.h"
#include "chart_quantizer.h"
#include "dcel.h"
#include "geomorph/chart_forms.h"
#include "interpolate/graded_mesh.h"
#include "interpolate/tension_surface.h"
#include "test_harness.h"
#include "tin_build.h"

using namespace leadline;

namespace
{

constexpr int kSide = 11;           // soundings in a row
constexpr double kSpacingM = 200.0; // between them, about
constexpr double kMiddleM = 0.5 * (kSide - 1) * kSpacingM;

// Soundings on an inclined plane, off a regular grid by up to a third of the spacing.
SparseChart planeChart()
{
  SparseChart chart;
  chart.scaleX = chart.scaleY = 100.0;
  for (int i = 0; i < kSide * kSide; ++i)
  {
    const double x = kSpacingM * (i % kSide + 0.33 * std::sin(12.9 * i));
    const double y = kSpacingM * (i / kSide + 0.33 * std::sin(78.2 * i + 1.0));
    chart.soundings.push_back({quantizerFromChart(chart).toGrid(x, y), 30.0 + 0.01 * x + 0.004 * y});
  }
  return chart;
}

// The same with a bank in the middle: a closed isobath, and the shallowest sounding inside it.
SparseChart bankChart()
{
  SparseChart chart = planeChart();
  const Quantizer q = quantizerFromChart(chart);
  std::vector<Sounding> kept;
  for (const Sounding &s : chart.soundings)
  {
    if (std::hypot(q.toWorldX(s.pos.x) - kMiddleM, q.toWorldY(s.pos.y) - kMiddleM) > 1.2 * kSpacingM)
    {
      kept.push_back(s);
    }
  }
  kept.push_back({q.toGrid(kMiddleM, kMiddleM), 12.0});
  chart.soundings = kept;
  const auto onRing = [&q](int k)
  {
    const double a = 2.0 * M_PI * (k % 24) / 24.0;
    return q.toGrid(kMiddleM + 0.7 * kSpacingM * std::cos(a), kMiddleM + 0.7 * kSpacingM * std::sin(a));
  };
  std::vector<Segment> ring;
  for (int k = 0; k < 24; ++k)
  {
    ring.push_back({onRing(k), onRing(k + 1)});
  }
  chart.contours.push_back(Contour{20.0, ring});
  return chart;
}

// Two isobaths 15 m apart: one of a single side 1 km long, the other with a vertex every 5 m.
SparseChart longSideBesideFineIsobath()
{
  SparseChart chart = planeChart();
  const Quantizer q = quantizerFromChart(chart);
  chart.soundings.erase(std::remove_if(chart.soundings.begin(), chart.soundings.end(), [&q](const Sounding &s)
                                       { return std::abs(q.toWorldY(s.pos.y) - kMiddleM) < 0.5 * kSpacingM; }),
                        chart.soundings.end());
  const double from = kMiddleM - 500.0;
  chart.contours.push_back(Contour{40.0, {{q.toGrid(from, kMiddleM), q.toGrid(from + 1000.0, kMiddleM)}}});
  std::vector<Segment> fine;
  for (int k = 0; k < 200; ++k)
  {
    fine.push_back({q.toGrid(from + 5.0 * k, kMiddleM + 15.0), q.toGrid(from + 5.0 * (k + 1), kMiddleM + 15.0)});
  }
  chart.contours.push_back(Contour{41.0, fine});
  return chart;
}

struct MeshOnChart
{
  std::vector<std::array<double, 2>> nodes;
  std::vector<std::array<double, 2>> soundings;
};

MeshOnChart meshOf(const SparseChart &chart)
{
  const CdtInput in = cdtInputFromChart(chart);
  const TinField base = buildTinField(delaunayConstrained(in.nodes, in.constraints), in.depth);
  const TensionOdtCache mesh = prepareTensionMesh(base, in, chart, classifyChart(base, chart));
  const Quantizer q = quantizerFromChart(chart);
  MeshOnChart out;
  for (const Point &p : mesh.input.nodes)
  {
    out.nodes.push_back({q.toWorldX(p.x), q.toWorldY(p.y)});
  }
  for (const Sounding &s : chart.soundings)
  {
    out.soundings.push_back({q.toWorldX(s.pos.x), q.toWorldY(s.pos.y)});
  }
  return out;
}

double fromMiddle(const std::array<double, 2> &p) { return std::hypot(p[0] - kMiddleM, p[1] - kMiddleM); }

double toNearest(const std::vector<std::array<double, 2>> &places, const std::array<double, 2> &p)
{
  double best = 1e30;
  for (const auto &s : places)
  {
    best = std::min(best, std::hypot(p[0] - s[0], p[1] - s[1]));
  }
  return best;
}

// Vertices beside a sounding beyond what the density farther from any of them would put there, the mean over the
// soundings. Only the ring between `inner` and `outer` from the middle counts: the rim of a triangulation is thin, and
// a bank is the business of the bank.
double extraVerticesAtSounding(const MeshOnChart &m, double inner, double outer)
{
  constexpr double kNearM = 0.25 * kSpacingM;
  double nodes[2] = {0.0, 0.0};
  double area[2] = {0.0, 0.0};
  const auto counts = [&](const std::array<double, 2> &p) { return fromMiddle(p) > inner && fromMiddle(p) < outer; };
  for (const auto &p : m.nodes)
  {
    nodes[toNearest(m.soundings, p) < kNearM ? 0 : 1] += counts(p) ? 1.0 : 0.0;
  }
  for (double x = 0.0; x < 2.0 * kMiddleM; x += 5.0)
  {
    for (double y = 0.0; y < 2.0 * kMiddleM; y += 5.0)
    {
      area[toNearest(m.soundings, {x, y}) < kNearM ? 0 : 1] += counts({x, y}) ? 25.0 : 0.0;
    }
  }
  const double soundings = area[0] / (M_PI * kNearM * kNearM);
  return (nodes[0] - nodes[1] / area[1] * area[0]) / soundings;
}

double densityWithin(const MeshOnChart &m, double radius)
{
  double count = 0.0;
  for (const auto &p : m.nodes)
  {
    count += fromMiddle(p) < radius ? 1.0 : 0.0;
  }
  return count / (M_PI * radius * radius);
}

} // namespace

// The sounding is a vertex itself: that one it may add, and no other.
LL_TEST(mesh_is_no_denser_at_an_ordinary_sounding)
{
  const double extra = extraVerticesAtSounding(meshOf(planeChart()), 0.0, 0.8 * kMiddleM);
  std::printf("    vertices that a sounding draws: %.2f\n", extra);
  CHECK(std::abs(extra) <= 1.1);
}

LL_TEST(mesh_is_denser_at_a_bank_and_at_no_other_sounding)
{
  const MeshOnChart flat = meshOf(planeChart());
  const MeshOnChart bank = meshOf(bankChart());
  const double top = densityWithin(bank, 0.3 * kSpacingM) / densityWithin(flat, 0.8 * kMiddleM);
  const double others = extraVerticesAtSounding(bank, 1.5 * kSpacingM, 0.8 * kMiddleM);
  std::printf("    density at the top of the bank by that of the plane: %.2f, vertices other soundings draw: %.2f\n",
              top, others);
  CHECK(top > 2.0);
  CHECK(std::abs(others) <= 1.1);
}

// The rim between two soundings is no line of the chart: it gets cells like the water inside.
LL_TEST(mesh_has_no_long_edges_on_the_rim)
{
  const SparseChart chart = planeChart();
  const Quantizer q = quantizerFromChart(chart);
  const CdtInput in = cdtInputFromChart(chart);
  const TinField base = buildTinField(delaunayConstrained(in.nodes, in.constraints), in.depth);
  const TensionOdtCache mesh = prepareTensionMesh(base, in, chart, classifyChart(base, chart), {});
  CHECK(mesh.input.wallNode.size() == mesh.input.nodes.size());
  CHECK(mesh.input.depth.size() == mesh.input.nodes.size());
  std::vector<double> rim;
  std::vector<double> inside;
  const Dcel dcel = buildDcel(mesh.ct);
  for (const HalfEdge &e : dcel.halfEdges)
  {
    const Point a = mesh.input.nodes[static_cast<std::size_t>(e.origin)];
    const Point b = mesh.input.nodes[static_cast<std::size_t>(dcel.halfEdges[static_cast<std::size_t>(e.next)].origin)];
    const double length = std::hypot(q.toWorldX(b.x) - q.toWorldX(a.x), q.toWorldY(b.y) - q.toWorldY(a.y));
    (e.twin < 0 ? rim : inside).push_back(length);
  }
  std::sort(inside.begin(), inside.end());
  const double longest = *std::max_element(rim.begin(), rim.end());
  const double usual = inside[inside.size() / 2];
  std::printf("    longest edge on the rim %.0f m, the usual one inside %.0f m\n", longest, usual);
  CHECK(longest <= 1.5 * kSpacingM); // it was 1.1 km: the rim of a triangulation is not quite convex
}

// #301: a side that is long beside fine cells holds thin triangles, so it gets vertices of its own.
LL_TEST(mesh_puts_vertices_on_a_long_side_of_an_isobath_and_leaves_it_in_place)
{
  const SparseChart chart = longSideBesideFineIsobath();
  const Quantizer q = quantizerFromChart(chart);
  const CdtInput in = cdtInputFromChart(chart);
  const TinField base = buildTinField(delaunayConstrained(in.nodes, in.constraints), in.depth);
  const TensionOdtCache mesh = prepareTensionMesh(base, in, chart, classifyChart(base, chart));
  CHECK(mesh.originalNodes == static_cast<int>(in.nodes.size())); // a vertex of ours is no point of the chart
  const int added = mesh.fixedNodes - mesh.originalNodes;
  std::printf("    vertices on the long side: %d\n", added);
  REQUIRE(added >= 8);
  CHECK(mesh.input.constraints.size() == in.constraints.size() + static_cast<std::size_t>(added));
  for (std::size_t i = in.nodes.size(); i < static_cast<std::size_t>(mesh.fixedNodes); ++i)
  {
    const Point p = mesh.input.nodes[i];
    CHECK(p.y == q.toGrid(kMiddleM, kMiddleM).y);
    CHECK(std::abs(q.toWorldX(p.x) - kMiddleM) < 500.0);
    CHECK(mesh.input.depth[i] == 40.0);
  }
}

namespace
{

// Three isobaths side by side. The middle one ends in the water, 40 m off a deeper one; `sloped` adds a last side that
// leads from there to the shallower one.
SparseChart lineEndChart(bool sloped)
{
  SparseChart chart = planeChart();
  const Quantizer q = quantizerFromChart(chart);
  const auto line = [&](double level, double y, double from)
  {
    std::vector<Segment> out;
    for (double x = from; x < 1799.0; x += 50.0)
    {
      out.push_back({q.toGrid(x, y), q.toGrid(x + 50.0, y)});
    }
    chart.contours.push_back(Contour{level, out});
  };
  const auto near = [&q](const Sounding &s) { return std::abs(q.toWorldY(s.pos.y) - kMiddleM) < 0.9 * kSpacingM; };
  chart.soundings.erase(std::remove_if(chart.soundings.begin(), chart.soundings.end(), near), chart.soundings.end());
  line(42.0, kMiddleM + 40.0, 200.0);
  line(38.0, kMiddleM - 150.0, 200.0);
  line(40.0, kMiddleM, kMiddleM);
  if (sloped)
  {
    chart.contours.back().segments.push_back(
        {q.toGrid(kMiddleM, kMiddleM), q.toGrid(kMiddleM - 100.0, kMiddleM - 150.0)});
  }
  return chart;
}

} // namespace

LL_TEST(mesh_is_finer_where_a_held_isobath_ends)
{
  for (const bool sloped : {true, false})
  {
    const MeshOnChart mesh = meshOf(lineEndChart(sloped));
    const auto near =
        std::count_if(mesh.nodes.begin(), mesh.nodes.end(), [](const auto &p) { return fromMiddle(p) < 45.0; });
    std::printf("    vertices within 45 m of the end: %ld\n", static_cast<long>(near));
    CHECK(near >= 12);
  }
}

LL_TEST(end_of_a_wall_is_no_end_of_an_isobath)
{
  CdtInput in;
  in.nodes = {{0, 0}, {10000, 0}, {10000, 10000}, {0, 10000}, {4000, 5000}, {6000, 5000}, {4000, 8000}, {6000, 8000}};
  in.depth = {9.0, 9.0, 9.0, 9.0, 5.0, 5.0, 7.0, 7.0};
  in.constraints = {{4, 5, false}, {6, 7, false}};
  in.wallNode.assign(in.nodes.size(), false);
  const Quantizer q(100.0, 100.0, 0.0, 0.0);
  const Triangulation mesh = delaunayConstrained(in.nodes, in.constraints).mesh;
  const std::vector<double> cells(in.nodes.size(), 6.0);
  CHECK(placesOfLineEnds(in, mesh, q, cells).size() == 4);
  in.constraints[0].wall = true;
  in.wallNode[4] = in.wallNode[5] = true;
  CHECK(placesOfLineEnds(in, mesh, q, cells).size() == 2);
}

// #314: a sounding 8 m off an isobath of another depth, where the cells are some 30 m. The step between the two used
// to lie in needles from the pair to the next vertices, and stood in the seabed as a wall with a notch.
LL_TEST(mesh_has_no_needles_between_a_sounding_and_an_isobath_close_to_it)
{
  SparseChart chart = lineEndChart(false);
  const Quantizer q = quantizerFromChart(chart);
  const Point close = q.toGrid(kMiddleM - 300.0, kMiddleM - 158.0); // 8 m from the 38 m isobath
  chart.soundings.push_back({close, 34.0});
  const CdtInput in = cdtInputFromChart(chart);
  const TinField base = buildTinField(delaunayConstrained(in.nodes, in.constraints), in.depth);
  const TensionOdtCache mesh = prepareTensionMesh(base, in, chart, classifyChart(base, chart));
  double longest = 0.0;
  for (const Triangle &t : mesh.ct.mesh.triangles)
  {
    const std::array<Point, 3> p{mesh.input.nodes[static_cast<std::size_t>(t.a)],
                                 mesh.input.nodes[static_cast<std::size_t>(t.b)],
                                 mesh.input.nodes[static_cast<std::size_t>(t.c)]};
    if (std::find(p.begin(), p.end(), close) == p.end())
    {
      continue;
    }
    for (const Point &v : p)
    {
      longest =
          std::max(longest, std::hypot(q.toWorldX(v.x) - q.toWorldX(close.x), q.toWorldY(v.y) - q.toWorldY(close.y)));
    }
  }
  std::printf("    longest edge at the sounding: %.1f m\n", longest);
  CHECK(longest > 0.0);
  CHECK(longest <= 16.0); // twice the gap
}

LL_TEST(only_a_sounding_close_to_a_line_asks_for_finer_cells)
{
  CdtInput in;
  in.nodes = {{0, 0}, {100000, 0}, {50000, 900}, {50000, 2000}, {20000, 900}};
  in.depth = {5.0, 5.0, 7.0, 7.0, 5.0};
  in.constraints = {{0, 1, false}};
  in.wallNode.assign(in.nodes.size(), false);
  const Quantizer q(100.0, 100.0, 0.0, 0.0);
  const std::vector<double> form(in.nodes.size(), 6.0);
  const std::vector<double> open(in.nodes.size(), 30.0);
  const std::vector<FinePlace> out = placesOfTightGaps(in, q, form, open); // not the one 20 m off, not the one of 5 m
  REQUIRE(out.size() == 1);
  CHECK(out[0].at == in.nodes[2]);
  CHECK(std::abs(out[0].cellM - 9.0) < 1e-9);
}
