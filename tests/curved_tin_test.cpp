// #288: a smooth seabed has smooth isobaths, also where the mesh is coarse, and the chart stays what it is.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <functional>
#include <map>
#include <numeric>
#include <set>
#include <stdexcept>
#include <utility>
#include <vector>

#include "cdt.h"
#include "contour_tin.h"
#include "dcel.h"
#include "interpolate/clough_tocher.h"
#include "interpolate/curved_tin.h"
#include "interpolate/sample.h"
#include "predicates.h"
#include "test_harness.h"
#include "tin_build.h"

using namespace leadline;

namespace
{

constexpr int kSide = 25;
constexpr double kStep = 1000.0; // grid steps between vertices
constexpr double kEnd = (kSide - 1) * kStep;
using Bottom = std::function<double(double, double)>;

// A ridge that bends and sinks along its length.
double ridge(double x, double y)
{
  const double across = (y - 0.5 * kEnd - 2.0 * kStep * std::sin(x / (3.5 * kStep))) / (3.0 * kStep);
  return 40.0 - 22.0 * std::exp(-across * across) + 8.0 * x / kEnd;
}

struct Scene
{
  TinField tin;
  std::vector<bool> land;
  std::vector<double> levels;
};

// Vertices off a regular grid, with depths of `bottom`; `line` is a charted line through some of them.
Scene sceneOf(const Bottom &bottom, const std::vector<std::array<double, 2>> &line = {}, double level = 0.0)
{
  std::vector<Point> nodes;
  std::vector<double> depth;
  std::vector<ConstraintSegment> segments;
  for (const auto &p : line)
  {
    nodes.push_back({std::llround(p[0]), std::llround(p[1])});
    depth.push_back(level);
  }
  for (std::size_t i = 0; i + 1 < line.size(); ++i)
  {
    segments.push_back({static_cast<int>(i), static_cast<int>(i) + 1, false});
  }
  for (int i = 0; i < kSide * kSide; ++i)
  {
    const double x = kStep * (i % kSide + 0.3 * std::sin(12.9 * i));
    const double y = kStep * (i / kSide + 0.3 * std::sin(78.2 * i + 1.0));
    const bool close = std::any_of(line.begin(), line.end(),
                                   [&](const auto &p) { return std::hypot(p[0] - x, p[1] - y) < 0.5 * kStep; });
    if (!close)
    {
      nodes.push_back({std::llround(x), std::llround(y)});
      depth.push_back(bottom(x, y));
    }
  }
  Scene out;
  out.tin = buildTinField(delaunayConstrained(nodes, segments), depth);
  out.land.assign(out.tin.ct.mesh.triangles.size(), false);
  out.levels = line.empty() ? std::vector<double>{10.0, 60.0} : std::vector<double>{10.0, level, 60.0};
  return out;
}

// The scene with patches.
TinField curvedOf(const Scene &s, CurvingStats *stats = nullptr)
{
  TinField out = s.tin;
  const CurvingStats got = curveTin(out, s.land, s.levels);
  if (stats != nullptr)
  {
    *stats = got;
  }
  return out;
}

using P2 = std::array<double, 2>;
using Node = std::pair<int, int>;

// The isobath of a level as lines of points, away from the rim.
std::vector<std::vector<P2>> isobath(const TinField &tin, double level)
{
  std::map<Node, std::vector<Node>> next;
  std::map<Node, P2> place;
  const std::vector<Point> &p = tin.ct.mesh.vertices;
  for (const Triangle &t : tin.ct.mesh.triangles)
  {
    std::vector<Node> ends;
    for (const auto &[a, b] : {std::minmax(t.a, t.b), std::minmax(t.b, t.c), std::minmax(t.c, t.a)})
    {
      const double za = tin.depth[static_cast<std::size_t>(a)] - level;
      const double zb = tin.depth[static_cast<std::size_t>(b)] - level;
      if ((za < 0.0) != (zb < 0.0))
      {
        const Point u = p[static_cast<std::size_t>(a)];
        const Point w = p[static_cast<std::size_t>(b)];
        const double s = za / (za - zb);
        place[{a, b}] = {static_cast<double>(u.x) + s * static_cast<double>(w.x - u.x),
                         static_cast<double>(u.y) + s * static_cast<double>(w.y - u.y)};
        ends.emplace_back(a, b);
      }
    }
    const auto inside = [&](const Node &n)
    { return std::min({place[n][0], place[n][1], kEnd - place[n][0], kEnd - place[n][1]}) > 3.0 * kStep; };
    if (ends.size() == 2 && inside(ends[0]) && inside(ends[1]))
    {
      next[ends[0]].push_back(ends[1]);
      next[ends[1]].push_back(ends[0]);
    }
  }
  std::vector<std::vector<P2>> out;
  std::set<Node> seen;
  for (const bool openOnes : {true, false})
  {
    for (const auto &[start, around] : next)
    {
      if ((around.size() == 1) != openOnes || seen.count(start) > 0)
      {
        continue;
      }
      std::vector<P2> pts;
      Node here = start;
      for (bool on = true; on;)
      {
        seen.insert(here);
        pts.push_back(place[here]);
        on = false;
        for (const Node &n : next[here])
        {
          if (!on && seen.count(n) == 0)
          {
            here = n;
            on = true;
          }
        }
      }
      out.push_back(pts);
    }
  }
  return out;
}

// The sharpest turn of the isobaths along the flanks, in degrees, over chords of equal length. Shallower than these
// levels an isobath goes round the nose of the ridge, where no chord is short enough.
double sharpestTurn(const TinField &tin, double chord)
{
  double worst = 0.0;
  for (double level = 27.5; level < 45.0; level += 1.0)
  {
    for (const std::vector<P2> &line : isobath(tin, level))
    {
      std::vector<P2> even = {line.front()};
      for (const P2 &q : line)
      {
        while (std::hypot(q[0] - even.back()[0], q[1] - even.back()[1]) >= chord)
        {
          const P2 a = even.back();
          const double s = chord / std::hypot(q[0] - a[0], q[1] - a[1]);
          even.push_back({a[0] + s * (q[0] - a[0]), a[1] + s * (q[1] - a[1])});
        }
      }
      for (std::size_t i = 2; i < even.size(); ++i)
      {
        const P2 u = {even[i - 1][0] - even[i - 2][0], even[i - 1][1] - even[i - 2][1]};
        const P2 w = {even[i][0] - even[i - 1][0], even[i][1] - even[i - 1][1]};
        worst = std::max(worst, std::abs(std::atan2(u[0] * w[1] - u[1] * w[0], u[0] * w[0] + u[1] * w[1])) * 57.29578);
      }
    }
  }
  return worst;
}

// The same bottom on a mesh ten times finer.
TinField fineTin(const Bottom &bottom)
{
  constexpr int kFine = 10 * (kSide - 1) + 1;
  TinField out;
  for (int i = 0; i < kFine * kFine; ++i)
  {
    const double x = 0.1 * kStep * (i % kFine);
    const double y = 0.1 * kStep * (i / kFine);
    out.ct.mesh.vertices.push_back({std::llround(x), std::llround(y)});
    out.depth.push_back(bottom(x, y));
    if (i % kFine + 1 < kFine && i / kFine + 1 < kFine)
    {
      out.ct.mesh.triangles.push_back({i, i + 1, i + kFine});
      out.ct.mesh.triangles.push_back({i + 1, i + kFine + 1, i + kFine});
    }
  }
  return out;
}

std::vector<P2> bentLine()
{
  std::vector<P2> out;
  for (int i = 0; i <= 18; ++i)
  {
    out.push_back({(3.0 + i) * kStep, (12.0 + (i % 4 < 2 ? 0.0 : 0.8)) * kStep});
  }
  return out;
}

double acrossBentLine(double x, double y) { return 30.0 + 6.0 * (y / kStep - 12.4) / 5.0 + 0.4 * std::sin(x / kStep); }

// #317: steep above a charted isobath and gentle below it. The bed bends there and does not break.
std::vector<P2> straightLine()
{
  std::vector<P2> out;
  for (int i = 0; i <= 18; ++i)
  {
    out.push_back({(3.0 + i) * kStep, 12.0 * kStep});
  }
  return out;
}

double shelfBreak(double, double y)
{
  const double off = y / kStep - 12.0;
  return 30.0 + (off < 0.0 ? 4.0 : 0.5) * off;
}

// The slope square to the line on either side of the middle of its sides, away from the ends: steeper, gentler.
std::vector<P2> slopesBeside(const TinField &curved)
{
  const Dcel d = buildDcel(curved.ct);
  std::vector<P2> out;
  for (const HalfEdge &e : d.halfEdges)
  {
    const Point a = curved.ct.mesh.vertices[static_cast<std::size_t>(e.origin)];
    const Point b =
        curved.ct.mesh.vertices[static_cast<std::size_t>(d.halfEdges[static_cast<std::size_t>(e.next)].origin)];
    if (e.constrained && a.x < b.x && a.x > 4 * kStep && b.x < 20 * kStep)
    {
      const Point q = {(a.x + b.x) / 2, a.y};
      const int other = d.halfEdges[static_cast<std::size_t>(e.twin)].face;
      const double u = cloughTocherPatchGradAt(curved, curved.slope, e.face, q)[1] * kStep;
      const double v = cloughTocherPatchGradAt(curved, curved.slope, other, q)[1] * kStep;
      out.push_back({std::max(u, v), std::min(u, v)});
    }
  }
  return out;
}

} // namespace

LL_TEST(curved_tin_isobaths_of_a_smooth_ridge_turn_no_sharper_than_the_ridge)
{
  constexpr double kChord = 0.25 * kStep;
  constexpr double kMarginDeg = 12.0;
  const Scene s = sceneOf(ridge);
  const DrawnTin curved = drawTin(curvedOf(s));
  const double truth = sharpestTurn(fineTin(ridge), kChord);
  const double flat = sharpestTurn(s.tin, kChord);
  const double now = sharpestTurn(curved.tin, kChord);
  std::printf("    sharpest turn: seabed %.1f, flat triangles %.1f, curved %.1f degrees; faces %zu -> %zu\n", truth,
              flat, now, s.tin.ct.mesh.triangles.size(), curved.tin.ct.mesh.triangles.size());
  CHECK(now <= truth + kMarginDeg);
  CHECK(flat > truth + kMarginDeg);
}

LL_TEST(curved_tin_keeps_every_vertex_and_every_charted_line)
{
  const Scene s = sceneOf(acrossBentLine, bentLine(), 30.0);
  const DrawnTin curved = drawTin(curvedOf(s));
  const std::size_t n = s.tin.depth.size();
  CHECK(curved.tin.depth.size() > n);
  CHECK(std::equal(s.tin.depth.begin(), s.tin.depth.end(), curved.tin.depth.begin()));
  CHECK(std::equal(s.tin.ct.mesh.vertices.begin(), s.tin.ct.mesh.vertices.end(), curved.tin.ct.mesh.vertices.begin(),
                   [](Point a, Point b) { return a.x == b.x && a.y == b.y; }));
  std::set<Node> edges;
  double area = -1e30;
  for (const Triangle &t : curved.tin.ct.mesh.triangles)
  {
    edges.insert(std::minmax(t.a, t.b));
    edges.insert(std::minmax(t.b, t.c));
    edges.insert(std::minmax(t.c, t.a));
    const auto &p = curved.tin.ct.mesh.vertices;
    const Point a = p[static_cast<std::size_t>(t.a)];
    const Point b = p[static_cast<std::size_t>(t.b)];
    const Point c = p[static_cast<std::size_t>(t.c)];
    area = std::max(area, static_cast<double>((b.y - a.y) * (c.x - a.x) - (b.x - a.x) * (c.y - a.y)));
  }
  CHECK(area < 0.0); // every piece is counterclockwise
  for (std::size_t i = 0; i + 1 < bentLine().size(); ++i)
  {
    CHECK(edges.count({static_cast<int>(i), static_cast<int>(i) + 1}) == 1);
  }
}

// A steep bottom beside a flat one, the line between them charted: a slope carried on would pass the level.
LL_TEST(curved_tin_stays_between_the_charted_levels_and_adds_no_top_or_bottom)
{
  const auto wall = [](double x, double y)
  { return y > 12.4 * kStep ? 30.3 + 0.1 * std::sin(x / kStep) : 30.0 - 0.01 * (12.4 * kStep - y); };
  Scene s = sceneOf(wall, bentLine(), 30.0);
  CurvingStats stats;
  const DrawnTin curved = drawTin(curvedOf(s, &stats));
  std::printf("    slopes made gentler: %d, passes for extrema: %d\n", stats.limitedSlopes, stats.extremaRounds);
  CHECK(stats.unlimited == 0);
  CHECK(stats.extremaLeft == 0);
  double worst = 0.0;
  for (std::size_t i = 0; i < 3 * curved.fromFace.size(); ++i)
  {
    const Triangle &t = s.tin.ct.mesh.triangles[static_cast<std::size_t>(curved.fromFace[i / 3])];
    const Triangle &piece = curved.tin.ct.mesh.triangles[i / 3];
    const double z =
        curved.tin.depth[static_cast<std::size_t>(i % 3 == 0 ? piece.a : (i % 3 == 1 ? piece.b : piece.c))];
    const auto [lo, hi] =
        std::minmax({s.tin.depth[static_cast<std::size_t>(t.a)], s.tin.depth[static_cast<std::size_t>(t.b)],
                     s.tin.depth[static_cast<std::size_t>(t.c)]});
    worst = std::max(worst, lo >= 30.0 ? 30.0 - z : (hi <= 30.0 ? z - 30.0 : 0.0));
  }
  CHECK(worst <= 1e-6);
}

LL_TEST(curved_tin_does_not_break_at_a_charted_isobath)
{
  const std::vector<P2> beside = slopesBeside(curvedOf(sceneOf(shelfBreak, straightLine(), 30.0)));
  REQUIRE(beside.size() > 10);
  double worst = 0.0;
  for (const P2 &s : beside)
  {
    worst = std::max(worst, s[0] - s[1]);
    CHECK(s[1] >= 0.0);
    CHECK(s[0] <= 1.5 + 1e-6); // three times the gentle side: a monotone cubic goes no steeper
  }
  std::printf("    largest break of slope at the isobath: %.4f m over a cell\n", worst);
  CHECK(worst < 0.01); // 3.5 with a slope of its own on each side
}

// Behind a shore there is no bottom that could share a slope.
LL_TEST(curved_tin_leaves_the_slope_at_a_shore_to_the_water)
{
  Scene s = sceneOf(shelfBreak, straightLine(), 30.0);
  for (std::size_t f = 0; f < s.land.size(); ++f)
  {
    const Triangle &t = s.tin.ct.mesh.triangles[f];
    const auto y = [&s](int v) { return s.tin.ct.mesh.vertices[static_cast<std::size_t>(v)].y; };
    s.land[f] = std::min({y(t.a), y(t.b), y(t.c)}) < 12 * kStep;
  }
  const std::vector<P2> beside = slopesBeside(curvedOf(s));
  REQUIRE(beside.size() > 10);
  for (const P2 &b : beside)
  {
    CHECK(std::abs(b[1] - 0.5) < 0.01);
  }
}

// #065: folds on edges that nothing charted parts.
LL_TEST(curved_tin_patches_have_one_slope_on_both_sides_of_a_free_edge)
{
  const Scene s = sceneOf(ridge);
  const TinField curved = curvedOf(s);
  const std::vector<std::array<double, 2>> &g = curved.slope;
  const Dcel d = buildDcel(s.tin.ct);
  double worst = 0.0;
  for (const HalfEdge &e : d.halfEdges)
  {
    const Point a = s.tin.ct.mesh.vertices[static_cast<std::size_t>(e.origin)];
    const Point b =
        s.tin.ct.mesh.vertices[static_cast<std::size_t>(d.halfEdges[static_cast<std::size_t>(e.next)].origin)];
    const auto atRim = [](Point p)
    {
      const auto x = static_cast<double>(p.x);
      const auto y = static_cast<double>(p.y);
      return std::min({x, y, kEnd - x, kEnd - y}) < kStep;
    };
    if (e.twin < 0 || atRim(a) || atRim(b))
    {
      continue;
    }
    const Point q = {(3 * a.x + b.x) / 4, (3 * a.y + b.y) / 4};
    const auto here = cloughTocherPatchGradAt(s.tin, g, e.face, q);
    const auto there = cloughTocherPatchGradAt(s.tin, g, d.halfEdges[static_cast<std::size_t>(e.twin)].face, q);
    worst = std::max(worst, std::hypot(here[0] - there[0], here[1] - there[1]) * kStep);
  }
  std::printf("    largest break of slope on a free edge: %.4f m over a cell\n", worst);
  CHECK(worst < 0.1); // the point beside the edge is rounded to the grid, a thousandth of a cell
}

// One surface: what is drawn lies on what is asked for, and nobody may slice the triangles as if they were flat.
LL_TEST(curved_tin_draws_the_depths_that_it_answers)
{
  const Scene s = sceneOf(ridge);
  const TinField curved = curvedOf(s);
  const DrawnTin drawn = drawTin(curved);
  const auto areaOf = [](const TinField &tin)
  {
    return std::accumulate(tin.ct.mesh.triangles.begin(), tin.ct.mesh.triangles.end(), std::int64_t{0},
                           [&](std::int64_t sum, const Triangle &t)
                           {
                             const Point a = tin.ct.mesh.vertices[static_cast<std::size_t>(t.a)];
                             const Point b = tin.ct.mesh.vertices[static_cast<std::size_t>(t.b)];
                             const Point c = tin.ct.mesh.vertices[static_cast<std::size_t>(t.c)];
                             return sum + (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
                           });
  };
  CHECK(areaOf(drawn.tin) == areaOf(curved)); // no piece is missing and none lies on another
  double worst = 0.0;
  double bend = 0.0;
  double inside = 0.0;
  for (std::size_t f = 0; f < drawn.fromFace.size(); ++f)
  {
    const Triangle &t = drawn.tin.ct.mesh.triangles[f];
    const std::array<Point, 3> p3 = {drawn.tin.ct.mesh.vertices[static_cast<std::size_t>(t.a)],
                                     drawn.tin.ct.mesh.vertices[static_cast<std::size_t>(t.b)],
                                     drawn.tin.ct.mesh.vertices[static_cast<std::size_t>(t.c)]};
    const Point mid{(p3[0].x + p3[1].x + p3[2].x) / 3, (p3[0].y + p3[1].y + p3[2].y) / 3};
    inside = std::max(
        inside, std::abs(baryDepth(curved, drawn.fromFace[f], mid) - baryDepth(drawn.tin, static_cast<int>(f), mid)));
    for (const int v : {t.a, t.b, t.c})
    {
      const Point p = drawn.tin.ct.mesh.vertices[static_cast<std::size_t>(v)];
      const double z = drawn.tin.depth[static_cast<std::size_t>(v)];
      worst = std::max(worst, std::abs(baryDepth(curved, drawn.fromFace[f], p) - z));
      bend = std::max(bend, std::abs(baryDepth(s.tin, drawn.fromFace[f], p) - z));
    }
  }
  std::printf("    drawn against answered: %.4f m, against the flat triangles: %.2f m\n", worst, bend);
  std::printf("    in the middle of the pieces: %.4f m\n", inside);
  CHECK(worst < 0.02);
  CHECK(bend > 0.2);
  CHECK(inside < 0.5 * bend);
  CHECK(baryDepth(curved, 0, s.tin.ct.mesh.vertices[static_cast<std::size_t>(s.tin.ct.mesh.triangles[0].b)]) ==
        s.tin.depth[static_cast<std::size_t>(s.tin.ct.mesh.triangles[0].b)]);
  bool refused = false;
  try
  {
    static_cast<void>(contourLevel(curved, 30.0));
  }
  catch (const std::logic_error &)
  {
    refused = true;
  }
  CHECK(refused);
}

// The middle of an edge is rounded to the grid: in a needle a few steps wide a piece could lose its area or turn over.
LL_TEST(curved_tin_draws_no_flat_or_turned_piece_in_needles)
{
  int cut = 0;
  int bad = 0;
  for (int seed = 0; seed < 200; ++seed)
  {
    Scene s;
    std::vector<Point> nodes;
    std::vector<double> depth;
    for (int i = 0; i < 60; ++i)
    {
      const Point at = {std::llround(300.0 * (1.0 + std::sin(12.9 * i + seed))),
                        std::llround(12.0 * (1.0 + std::sin(78.2 * i + 3.0 * seed)))};
      if (std::find(nodes.begin(), nodes.end(), at) == nodes.end())
      {
        nodes.push_back(at);
        depth.push_back(30.0 + 9.0 * std::sin(5.1 * i + seed));
      }
    }
    s.tin = buildTinField(delaunayConstrained(nodes, {}), depth);
    s.land.assign(s.tin.ct.mesh.triangles.size(), false);
    s.levels = {10.0, 60.0};
    const DrawnTin drawn = drawTin(curvedOf(s));
    const std::vector<Point> &p = drawn.tin.ct.mesh.vertices;
    cut += static_cast<int>(drawn.fromFace.size() - s.land.size());
    for (const Triangle &t : drawn.tin.ct.mesh.triangles)
    {
      bad += orient2d(p[static_cast<std::size_t>(t.a)], p[static_cast<std::size_t>(t.b)],
                      p[static_cast<std::size_t>(t.c)]) > 0
                 ? 0
                 : 1;
    }
  }
  std::printf("    pieces made: %d, without area or turned over: %d\n", cut, bad);
  CHECK(cut > 1000);
  CHECK(bad == 0);
}
