#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <set>
#include <utility>
#include <vector>

#include "cdt.h"
#include "chart.h"
#include "test_harness.h"
#include "tin_build.h"
#include "validate/sounding_spikes.h"

using namespace leadline;

namespace
{

constexpr double kPi = 3.14159265358979323846;

struct Scene
{
  TinField tin;
  SparseChart chart;
};

Scene gridScene(int n, std::int64_t step, const std::function<double(double, double)> &fn,
                const std::vector<Point> &soundingPositions)
{
  Scene scene;
  const int nv = n * n;
  std::vector<Point> vertices;
  std::vector<double> depth;
  vertices.reserve(static_cast<std::size_t>(nv));
  depth.reserve(static_cast<std::size_t>(nv));
  for (int j = 0; j < n; ++j)
  {
    for (int i = 0; i < n; ++i)
    {
      const Point p{static_cast<std::int64_t>(i) * step, static_cast<std::int64_t>(j) * step};
      vertices.push_back(p);
      depth.push_back(fn(static_cast<double>(p.x), static_cast<double>(p.y)));
    }
  }
  std::vector<Triangle> triangles;
  for (int j = 0; j + 1 < n; ++j)
  {
    for (int i = 0; i + 1 < n; ++i)
    {
      const int a = j * n + i;
      const int b = a + 1;
      const int d = (j + 1) * n + i;
      const int c = d + 1;
      triangles.push_back(Triangle{a, b, c});
      triangles.push_back(Triangle{a, c, d});
    }
  }
  ConstrainedTriangulation ct;
  ct.mesh.vertices = std::move(vertices);
  ct.mesh.triangles = std::move(triangles);
  scene.tin = buildTinField(std::move(ct), std::move(depth));
  for (const Point &p : soundingPositions)
  {
    scene.chart.soundings.push_back(Sounding{p, fn(static_cast<double>(p.x), static_cast<double>(p.y))});
  }
  return scene;
}

void addSquareContour(Scene &scene, Point centre, std::int64_t halfSide)
{
  Contour contour;
  contour.level = 10.0;
  const Point a{centre.x - halfSide, centre.y - halfSide};
  const Point b{centre.x + halfSide, centre.y - halfSide};
  const Point c{centre.x + halfSide, centre.y + halfSide};
  const Point d{centre.x - halfSide, centre.y + halfSide};
  contour.segments = {Segment{a, b}, Segment{b, c}, Segment{c, d}, Segment{d, a}};
  scene.chart.contours.push_back(contour);
}

void addContourPoint(Scene &scene, Point point)
{
  Contour contour;
  contour.level = 10.0;
  contour.segments.push_back(Segment{point, point});
  scene.chart.contours.push_back(contour);
}

// Radial cone of total height `height`: apex at the centre, base at ring 1, flat base beyond it.
// Rings 1..rings give interior flat control nodes far from the apex.
Scene radialConeScene(double baseDepth, double height, bool pit, std::int64_t centerX, std::int64_t centerY,
                      std::int64_t radius, int spokes, int rings)
{
  Scene scene;
  const double apex = pit ? baseDepth + height : baseDepth - height;
  std::vector<Point> vertices;
  std::vector<double> depth;
  vertices.push_back(Point{centerX, centerY});
  depth.push_back(apex);
  for (int k = 1; k <= rings; ++k)
  {
    for (int s = 0; s < spokes; ++s)
    {
      const double angle = 2.0 * kPi * static_cast<double>(s) / static_cast<double>(spokes);
      const double r = static_cast<double>(radius * k);
      vertices.push_back(Point{centerX + static_cast<std::int64_t>(std::llround(r * std::cos(angle))),
                               centerY + static_cast<std::int64_t>(std::llround(r * std::sin(angle)))});
      depth.push_back(baseDepth);
    }
  }
  std::vector<Triangle> triangles;
  for (int s = 0; s < spokes; ++s)
  {
    const int a = 1 + s;
    const int b = 1 + (s + 1) % spokes;
    triangles.push_back(Triangle{0, a, b});
  }
  for (int k = 1; k < rings; ++k)
  {
    for (int s = 0; s < spokes; ++s)
    {
      const int inner = 1 + (k - 1) * spokes + s;
      const int innerNext = 1 + (k - 1) * spokes + (s + 1) % spokes;
      const int outer = 1 + k * spokes + s;
      const int outerNext = 1 + k * spokes + (s + 1) % spokes;
      triangles.push_back(Triangle{inner, outer, outerNext});
      triangles.push_back(Triangle{inner, outerNext, innerNext});
    }
  }
  ConstrainedTriangulation ct;
  ct.mesh.vertices = std::move(vertices);
  ct.mesh.triangles = std::move(triangles);
  scene.tin = buildTinField(std::move(ct), std::move(depth));
  scene.chart.soundings.push_back(Sounding{Point{centerX, centerY}, apex});
  addContourPoint(scene, Point{centerX + 3 * radius, centerY + 1});
  return scene;
}

// Plane crease along the row j = 0 of an integer lattice rotated by angleDeg: u = (q, p),
// v = (-p, q), with p = round(q * tan(angleDeg)). The lattice edges are exact mesh edges, so the
// P1 surface is two planes meeting along the mesh edge u through the sounding at the centre.
Scene rotatedCreaseScene(double angleDeg, int half, std::int64_t q, double risePerRow, double baseDepth)
{
  const double angle = angleDeg * kPi / 180.0;
  const std::int64_t p = std::llround(static_cast<double>(q) * std::tan(angle));
  const std::int64_t side = 2 * half + 1;
  const std::int64_t offset = static_cast<std::int64_t>(half) * (q + std::llabs(p)) + q;
  std::vector<Point> vertices;
  std::vector<double> depth;
  vertices.reserve(static_cast<std::size_t>(side * side));
  depth.reserve(static_cast<std::size_t>(side * side));
  for (int j = -half; j <= half; ++j)
  {
    for (int i = -half; i <= half; ++i)
    {
      vertices.push_back(Point{offset + i * q - j * p, offset + i * p + j * q});
      depth.push_back(baseDepth + (j > 0 ? risePerRow * static_cast<double>(j) : 0.0));
    }
  }
  const auto id = [half, side](int i, int j) { return static_cast<int>((j + half) * side + (i + half)); };
  std::vector<Triangle> triangles;
  for (int j = -half; j < half; ++j)
  {
    for (int i = -half; i < half; ++i)
    {
      const int a = id(i, j);
      const int b = id(i + 1, j);
      const int c = id(i + 1, j + 1);
      const int d = id(i, j + 1);
      triangles.push_back(Triangle{a, b, c});
      triangles.push_back(Triangle{a, c, d});
    }
  }
  Scene scene;
  ConstrainedTriangulation ct;
  ct.mesh.vertices = std::move(vertices);
  ct.mesh.triangles = std::move(triangles);
  scene.tin = buildTinField(std::move(ct), std::move(depth));
  scene.chart.soundings.push_back(Sounding{Point{offset, offset}, baseDepth});
  for (int i = -half; i <= half; ++i)
  {
    if (i == 0)
      continue;
    scene.chart.soundings.push_back(Sounding{Point{offset + i * q, offset + i * p}, baseDepth});
  }
  return scene;
}

Scene creaseGridScene(double angleDeg, double slope, bool jitter)
{
  const double angle = angleDeg * kPi / 180.0;
  const double nx = -std::sin(angle);
  const double ny = std::cos(angle);
  const auto fn = [nx, ny, slope](double x, double y)
  {
    const double u = (x - 100.0) * nx + (y - 100.0) * ny;
    return 100.0 + slope * std::max(0.0, u);
  };
  const int n = 21;
  std::vector<Point> vertices;
  std::vector<double> depth;
  vertices.reserve(static_cast<std::size_t>(n * n));
  depth.reserve(static_cast<std::size_t>(n * n));
  for (int j = 0; j < n; ++j)
  {
    for (int i = 0; i < n; ++i)
    {
      std::int64_t x = static_cast<std::int64_t>(i) * 10;
      std::int64_t y = static_cast<std::int64_t>(j) * 10;
      if (jitter && !(i == 10 && j == 10))
      {
        x += ((i * 37 + j * 17) % 3) - 1;
        y += ((i * 13 + j * 29) % 3) - 1;
      }
      vertices.push_back(Point{x, y});
      depth.push_back(fn(static_cast<double>(x), static_cast<double>(y)));
    }
  }
  std::vector<Triangle> triangles;
  for (int j = 0; j + 1 < n; ++j)
  {
    for (int i = 0; i + 1 < n; ++i)
    {
      const int a = j * n + i;
      const int b = a + 1;
      const int d = (j + 1) * n + i;
      const int c = d + 1;
      triangles.push_back(Triangle{a, b, c});
      triangles.push_back(Triangle{a, c, d});
    }
  }
  Scene scene;
  ConstrainedTriangulation ct;
  ct.mesh.vertices = std::move(vertices);
  ct.mesh.triangles = std::move(triangles);
  scene.tin = buildTinField(std::move(ct), std::move(depth));
  scene.chart.soundings.push_back(Sounding{Point{100, 100}, fn(100.0, 100.0)});
  addSquareContour(scene, Point{100, 100}, 30);
  return scene;
}

Scene jitteredCreaseAlongEdgesScene(double angleDeg, int half, std::int64_t q, double risePerRow)
{
  const double angle = angleDeg * kPi / 180.0;
  const std::int64_t p = std::llround(static_cast<double>(q) * std::tan(angle));
  const std::int64_t side = 2 * half + 1;
  const std::int64_t offset = static_cast<std::int64_t>(half) * (q + std::llabs(p)) + q;
  const double length = std::hypot(static_cast<double>(q), static_cast<double>(p));
  const double nx = -static_cast<double>(p) / length;
  const double ny = static_cast<double>(q) / length;
  const std::int64_t jitter = std::max<std::int64_t>(1, static_cast<std::int64_t>(length) / 20);
  std::vector<Point> vertices;
  std::vector<double> depth;
  for (int j = -half; j <= half; ++j)
  {
    for (int i = -half; i <= half; ++i)
    {
      Point point{offset + static_cast<std::int64_t>(i) * q - static_cast<std::int64_t>(j) * p,
                  offset + static_cast<std::int64_t>(i) * p + static_cast<std::int64_t>(j) * q};
      if (j != 0)
      {
        point.x += (((i * 37 + j * 17) % 3) - 1) * jitter;
        point.y += (((i * 13 + j * 29) % 3) - 1) * jitter;
      }
      const double u = (static_cast<double>(point.x - offset)) * nx + (static_cast<double>(point.y - offset)) * ny;
      vertices.push_back(point);
      depth.push_back(100.0 + risePerRow * std::max(0.0, u / length));
    }
  }
  const auto id = [half, side](int i, int j) { return static_cast<int>((j + half) * side + (i + half)); };
  std::vector<Triangle> triangles;
  for (int j = -half; j < half; ++j)
  {
    for (int i = -half; i < half; ++i)
    {
      const int a = id(i, j);
      const int b = id(i + 1, j);
      const int c = id(i + 1, j + 1);
      const int d = id(i, j + 1);
      triangles.push_back(Triangle{a, b, c});
      triangles.push_back(Triangle{a, c, d});
    }
  }
  Scene scene;
  ConstrainedTriangulation ct;
  ct.mesh.vertices = std::move(vertices);
  ct.mesh.triangles = std::move(triangles);
  scene.tin = buildTinField(std::move(ct), std::move(depth));
  scene.chart.soundings.push_back(Sounding{Point{offset, offset}, 100.0});
  for (int i = -half; i <= half; ++i)
  {
    if (i == 0)
      continue;
    scene.chart.soundings.push_back(
        Sounding{Point{offset + static_cast<std::int64_t>(i) * q, offset + static_cast<std::int64_t>(i) * p}, 100.0});
  }
  return scene;
}

double creaseSawToothWithinRadius(const Scene &scene, double angleDeg, double slope, double radius)
{
  const double angle = angleDeg * kPi / 180.0;
  const double nx = -std::sin(angle);
  const double ny = std::cos(angle);
  const Point centre = scene.chart.soundings.front().pos;
  const std::vector<Point> &vertices = scene.tin.ct.mesh.vertices;
  std::set<std::pair<int, int>> seen;
  double sawTooth = 0.0;
  for (const Triangle &t : scene.tin.ct.mesh.triangles)
  {
    const int ids[3] = {t.a, t.b, t.c};
    for (int k = 0; k < 3; ++k)
    {
      int i = ids[k];
      int j = ids[(k + 1) % 3];
      if (i > j)
        std::swap(i, j);
      if (!seen.emplace(i, j).second)
        continue;
      const Point &a = vertices[static_cast<std::size_t>(i)];
      const Point &b = vertices[static_cast<std::size_t>(j)];
      const double ua = (static_cast<double>(a.x - centre.x)) * nx + (static_cast<double>(a.y - centre.y)) * ny;
      const double ub = (static_cast<double>(b.x - centre.x)) * nx + (static_cast<double>(b.y - centre.y)) * ny;
      if (!((ua < 0.0 && ub > 0.0) || (ua > 0.0 && ub < 0.0)))
        continue;
      const double na = std::fabs(ua);
      const double nb = std::fabs(ub);
      const double t = na / (na + nb);
      const double cx = static_cast<double>(a.x) + t * static_cast<double>(b.x - a.x);
      const double cy = static_cast<double>(a.y) + t * static_cast<double>(b.y - a.y);
      if (std::hypot(cx - static_cast<double>(centre.x), cy - static_cast<double>(centre.y)) > radius)
        continue;
      // Vertical gap of the P1 triangle chord over the true piecewise-linear crease.
      sawTooth = std::max(sawTooth, slope * na * nb / (na + nb));
    }
  }
  return sawTooth;
}

Scene sliverFanTentScene(double stretch)
{
  const double cx = 500.0;
  const double cy = 500.0;
  const int rings = 6;
  const int spokes = 16;
  const auto depthAt = [](double dx, double dy) { return 20.0 - std::max(0.0, 1.0 - std::hypot(dx, dy) / 20.0); };
  std::vector<Point> vertices;
  std::vector<double> depth;
  vertices.push_back(Point{static_cast<std::int64_t>(cx), static_cast<std::int64_t>(cy)});
  depth.push_back(depthAt(0.0, 0.0));
  for (int ring = 1; ring <= rings; ++ring)
  {
    for (int k = 0; k < spokes; ++k)
    {
      const double theta = 2.0 * kPi * static_cast<double>(k) / static_cast<double>(spokes);
      const double radialScale = (k == 0 || k == spokes / 2) ? stretch : 1.0;
      const double r = static_cast<double>(ring) * 10.0 * radialScale;
      const double dx = r * std::cos(theta);
      const double dy = r * std::sin(theta);
      vertices.push_back(
          Point{static_cast<std::int64_t>(std::llround(cx + dx)), static_cast<std::int64_t>(std::llround(cy + dy))});
      depth.push_back(depthAt(dx, dy));
    }
  }
  std::vector<Triangle> triangles;
  for (int k = 0; k < spokes; ++k)
    triangles.push_back(Triangle{0, 1 + k, 1 + (k + 1) % spokes});
  for (int ring = 1; ring < rings; ++ring)
  {
    const int inner = 1 + (ring - 1) * spokes;
    const int outer = 1 + ring * spokes;
    for (int k = 0; k < spokes; ++k)
    {
      const int next = (k + 1) % spokes;
      triangles.push_back(Triangle{inner + k, outer + k, outer + next});
      triangles.push_back(Triangle{inner + k, outer + next, inner + next});
    }
  }
  Scene scene;
  ConstrainedTriangulation ct;
  ct.mesh.vertices = std::move(vertices);
  ct.mesh.triangles = std::move(triangles);
  scene.tin = buildTinField(std::move(ct), std::move(depth));
  scene.chart.soundings.push_back(
      Sounding{Point{static_cast<std::int64_t>(cx), static_cast<std::int64_t>(cy)}, depthAt(0.0, 0.0)});
  addContourPoint(scene, Point{static_cast<std::int64_t>(cx) + 30, static_cast<std::int64_t>(cy) + 1});
  return scene;
}

void addPlaneSlope(Scene &scene, double slope)
{
  const Point center = scene.chart.soundings[0].pos;
  for (std::size_t i = 0; i < scene.tin.ct.mesh.vertices.size(); ++i)
  {
    const Point &p = scene.tin.ct.mesh.vertices[i];
    scene.tin.depth[i] += slope * static_cast<double>(p.x - center.x);
  }
  for (Sounding &s : scene.chart.soundings)
    s.depth += slope * static_cast<double>(s.pos.x - center.x);
}

void scalePoint(Point &p, std::int64_t factor)
{
  p.x *= factor;
  p.y *= factor;
}

void scaleSegments(std::vector<Segment> &segments, std::int64_t factor)
{
  for (Segment &s : segments)
  {
    scalePoint(s.a, factor);
    scalePoint(s.b, factor);
  }
}

void scaleScene(Scene &scene, std::int64_t factor)
{
  for (Point &p : scene.tin.ct.mesh.vertices)
    scalePoint(p, factor);
  for (Sounding &s : scene.chart.soundings)
    scalePoint(s.pos, factor);
  for (Contour &c : scene.chart.contours)
    scaleSegments(c.segments, factor);
  for (Wall &w : scene.chart.walls)
    for (Point &p : w.line)
      scalePoint(p, factor);
  for (LandArea &l : scene.chart.land)
    scaleSegments(l.boundary, factor);
  for (DeparePolygon &d : scene.chart.depare)
    scaleSegments(d.boundary, factor);
}

const SoundingSpikeRecord &recordAt(const SoundingSpikeResult &result, int index)
{
  return result.records[static_cast<std::size_t>(index)];
}

} // namespace

LL_TEST(sounding_spikes_plane_reports_nothing_and_classes_apart)
{
  const std::vector<Point> positions = {Point{100, 100}, Point{120, 140}, Point{80, 160}, Point{140, 80}};
  const Scene scene = gridScene(21, 10, [](double x, double y) { return 10.0 + 0.05 * x + 0.02 * y; }, positions);
  const std::vector<SoundingSpikeClass> classes = {SoundingSpikeClass::Ordinary, SoundingSpikeClass::Bank,
                                                   SoundingSpikeClass::Pit, SoundingSpikeClass::Unknown};
  const SoundingSpikeResult result = measureSoundingSpikes(scene.tin, scene.chart, classes);
  REQUIRE(result.records.size() == 4);
  for (int i = 0; i < 4; ++i)
  {
    CHECK(recordAt(result, i).soundingIndex == i);
    CHECK(recordAt(result, i).soundingClass == classes[static_cast<std::size_t>(i)]);
    CHECK(recordAt(result, i).judged);
    CHECK(!recordAt(result, i).standingOut);
    CHECK(std::fabs(recordAt(result, i).value) < 1e-9);
  }
  for (int c = 0; c < kSoundingSpikeClassCount; ++c)
  {
    const SoundingSpikeClassTotal &t = result.totals[static_cast<std::size_t>(c)];
    CHECK(t.soundings == 1);
    CHECK(t.judged == 1);
    CHECK(t.standingOut == 0);
    CHECK(t.notJudged == 0);
  }
  CHECK(result.judged == 4);
  CHECK(result.standingOut == 0);
}

LL_TEST(sounding_spikes_parabolic_bowl_is_not_a_spike)
{
  const Scene scene = gridScene(21, 10,
                                [](double x, double y)
                                {
                                  const double dx = x - 100.0;
                                  const double dy = y - 100.0;
                                  return 20.0 + 0.002 * (dx * dx + dy * dy);
                                },
                                {Point{100, 100}, Point{130, 100}});
  const SoundingSpikeResult result = measureSoundingSpikes(scene.tin, scene.chart);
  REQUIRE(result.records.size() == 2);
  for (const SoundingSpikeRecord &r : result.records)
  {
    CHECK(r.judged);
    CHECK(!r.standingOut);
  }
}

LL_TEST(sounding_spikes_channel_is_not_a_spike)
{
  const Scene scene = gridScene(21, 10,
                                [](double x, double y)
                                {
                                  (void)x;
                                  return 10.0 + 0.08 * std::fabs(y - 100.0);
                                },
                                {Point{100, 100}, Point{140, 130}, Point{60, 70}});
  const SoundingSpikeResult result = measureSoundingSpikes(scene.tin, scene.chart);
  REQUIRE(result.records.size() == 3);
  for (const SoundingSpikeRecord &r : result.records)
  {
    CHECK(r.judged);
    CHECK(!r.standingOut);
  }
}

LL_TEST(sounding_spikes_foot_of_slope_is_not_a_spike)
{
  const Scene scene = gridScene(21, 10,
                                [](double x, double y)
                                {
                                  (void)y;
                                  return x <= 100.0 ? 15.0 : 15.0 + 0.1 * (x - 100.0);
                                },
                                {Point{100, 100}, Point{100, 160}, Point{80, 160}, Point{130, 160}});
  const SoundingSpikeResult result = measureSoundingSpikes(scene.tin, scene.chart);
  REQUIRE(result.records.size() == 4);
  for (const SoundingSpikeRecord &r : result.records)
  {
    CHECK(r.judged);
    CHECK(!r.standingOut);
  }
}

LL_TEST(sounding_spikes_bank_cone_found_with_sign_and_height)
{
  const double height = 8.0;
  const Scene scene = radialConeScene(20.0, height, false, 5000, 5000, 1000, 24, 8);
  const SoundingSpikeResult result = measureSoundingSpikes(scene.tin, scene.chart, {SoundingSpikeClass::Bank});
  REQUIRE(result.records.size() == 1);
  const SoundingSpikeRecord &r = recordAt(result, 0);
  CHECK(r.judged);
  CHECK(r.standingOut);
  CHECK(r.value > 0.0);
  CHECK(r.value > 0.5 * height);
  CHECK(std::fabs(r.value - 0.75 * height) < 0.05 * height);
  CHECK(result.totals[static_cast<std::size_t>(SoundingSpikeClass::Bank)].standingOut == 1);
  const SoundingSpikeClassTotal &bank = result.totals[static_cast<std::size_t>(SoundingSpikeClass::Bank)];
  CHECK(bank.excessMax > 0.5 * height);
  CHECK(std::fabs(bank.excessMedian - bank.excessMax) < 1e-9);
  CHECK(std::fabs(bank.excessSum - bank.excessMax) < 1e-9);
}

LL_TEST(sounding_spikes_pit_cone_found_with_negative_sign_and_height)
{
  const double height = 8.0;
  const Scene scene = radialConeScene(20.0, height, true, 5000, 5000, 1000, 24, 8);
  const SoundingSpikeResult result = measureSoundingSpikes(scene.tin, scene.chart, {SoundingSpikeClass::Pit});
  REQUIRE(result.records.size() == 1);
  const SoundingSpikeRecord &r = recordAt(result, 0);
  CHECK(r.judged);
  CHECK(r.standingOut);
  CHECK(r.value < 0.0);
  CHECK(std::fabs(r.value) > 0.5 * height);
  CHECK(std::fabs(r.value + 0.75 * height) < 0.05 * height);
  CHECK(result.totals[static_cast<std::size_t>(SoundingSpikeClass::Pit)].standingOut == 1);
  CHECK(result.totals[static_cast<std::size_t>(SoundingSpikeClass::Pit)].excessMax > 0.5 * height);
}

LL_TEST(sounding_spikes_result_is_unchanged_when_scene_scales_by_ten)
{
  Scene scene = radialConeScene(20.0, 8.0, false, 5000, 5000, 1000, 24, 8);
  const SoundingSpikeResult before = measureSoundingSpikes(scene.tin, scene.chart);
  scaleScene(scene, 10);
  const SoundingSpikeResult after = measureSoundingSpikes(scene.tin, scene.chart);
  REQUIRE(before.records.size() == 1);
  REQUIRE(after.records.size() == 1);
  CHECK(before.records[0].judged == after.records[0].judged);
  CHECK(before.records[0].standingOut == after.records[0].standingOut);
  CHECK(std::fabs(before.records[0].value - after.records[0].value) <=
        1e-3 * std::max(1.0, std::fabs(before.records[0].value)));
  CHECK(std::fabs(before.records[0].limit - after.records[0].limit) <=
        1e-9 * std::max(1.0, std::fabs(before.records[0].value)));
  CHECK(std::fabs(before.records[0].localSpacingM * 10.0 - after.records[0].localSpacingM) <=
        1e-2 * after.records[0].localSpacingM);
}

LL_TEST(sounding_spikes_shore_wall_and_chart_edge_soundings_are_not_judged)
{
  const std::vector<Point> positions = {Point{0, 100}, Point{100, 100}, Point{60, 100}, Point{140, 100},
                                        Point{150, 150}};
  Scene scene = gridScene(
      21, 10,
      [](double x, double y)
      {
        (void)y;
        return 10.0 + 0.01 * x;
      },
      positions);
  LandArea land;
  const Point a{150, 0};
  const Point b{200, 0};
  const Point c{200, 200};
  const Point d{150, 200};
  land.boundary = {Segment{a, b}, Segment{b, c}, Segment{c, d}, Segment{d, a}};
  scene.chart.land.push_back(land);
  Wall wall;
  wall.type = WallType::Quay;
  wall.drySideHeightM = 0.0;
  wall.line = {Point{50, 50}, Point{50, 150}};
  scene.chart.walls.push_back(wall);
  const SoundingSpikeResult result = measureSoundingSpikes(scene.tin, scene.chart);
  REQUIRE(result.records.size() == 5);
  for (const int i : {0, 3, 4})
  {
    CHECK(!recordAt(result, i).judged);
    CHECK(!recordAt(result, i).standingOut);
    CHECK(recordAt(result, i).reason == SoundingSpikeReason::LeavesWater);
  }
  for (const int i : {1, 2})
  {
    CHECK(recordAt(result, i).judged);
    CHECK(!recordAt(result, i).standingOut);
  }
}

LL_TEST(sounding_spikes_few_control_nodes_are_not_judged)
{
  std::vector<Point> all;
  for (int j = 0; j < 7; ++j)
  {
    for (int i = 0; i < 7; ++i)
    {
      all.push_back(Point{static_cast<std::int64_t>(i) * 10, static_cast<std::int64_t>(j) * 10});
    }
  }
  const Scene scene = gridScene(7, 10, [](double x, double y) { return 10.0 + 0.01 * x + 0.005 * y; }, all);
  const SoundingSpikeResult result = measureSoundingSpikes(scene.tin, scene.chart);
  REQUIRE(result.records.size() == 49);
  CHECK(result.controlNodes == 0);
  const SoundingSpikeRecord &middle = recordAt(result, 24);
  CHECK(!middle.judged);
  CHECK(!middle.standingOut);
  CHECK(middle.reason == SoundingSpikeReason::InsufficientControls);
}

LL_TEST(sounding_spikes_controls_stay_more_than_two_spacings_from_chart_features)
{
  const auto fn = [](double x, double y) { return 10.0 + 0.01 * x + 0.02 * y; };
  const auto seeded = [&]()
  {
    Scene scene = gridScene(21, 10, fn, {Point{-100, 100}});
    addContourPoint(scene, Point{-70, 100});
    return scene;
  };
  const Scene plain = seeded();
  const SoundingSpikeResult base = measureSoundingSpikes(plain.tin, plain.chart);
  REQUIRE(base.controlNodes == 289);
  Scene lineScene = seeded();
  Contour contour;
  contour.level = 10.0;
  contour.segments.push_back(Segment{Point{-10, 100}, Point{210, 100}});
  lineScene.chart.contours.push_back(contour);
  const SoundingSpikeResult withLine = measureSoundingSpikes(lineScene.tin, lineScene.chart);
  CHECK(base.controlNodes - withLine.controlNodes == 5 * 17);
  Scene soundingScene = seeded();
  addContourPoint(soundingScene, Point{130, 101});
  soundingScene.chart.soundings.push_back(Sounding{Point{100, 100}, fn(100.0, 100.0)});
  const SoundingSpikeResult withSounding = measureSoundingSpikes(soundingScene.tin, soundingScene.chart);
  CHECK(base.controlNodes - withSounding.controlNodes == 13);
}

LL_TEST(sounding_spikes_limit_floor_is_fixed_and_bounds_small_bumps)
{
  const Scene flat = radialConeScene(20.0, 0.0, false, 5000, 5000, 1000, 24, 8);
  const SoundingSpikeResult flatResult = measureSoundingSpikes(flat.tin, flat.chart);
  REQUIRE(flatResult.records.size() == 1);
  CHECK(flatResult.records[0].judged);
  CHECK(!flatResult.records[0].standingOut);
  CHECK(std::fabs(flatResult.records[0].limit - 0.05) < 1e-12);
  const Scene small = radialConeScene(20.0, 0.04, false, 5000, 5000, 1000, 24, 8);
  const SoundingSpikeResult smallResult = measureSoundingSpikes(small.tin, small.chart);
  REQUIRE(smallResult.records.size() == 1);
  CHECK(smallResult.records[0].judged);
  CHECK(!smallResult.records[0].standingOut);
  const Scene big = radialConeScene(20.0, 0.08, false, 5000, 5000, 1000, 24, 8);
  const SoundingSpikeResult bigResult = measureSoundingSpikes(big.tin, big.chart);
  REQUIRE(bigResult.records.size() == 1);
  CHECK(bigResult.records[0].judged);
  CHECK(bigResult.records[0].standingOut);
}

LL_TEST(sounding_spikes_plane_crease_at_any_direction_is_not_a_spike)
{
  for (const double angleDeg : {0.0, 7.0, 15.0, 22.0, 30.0, 45.0})
  {
    const Scene scene = rotatedCreaseScene(angleDeg, 8, 10000, 10.0, 50.0);
    const SoundingSpikeResult result = measureSoundingSpikes(scene.tin, scene.chart);
    REQUIRE(result.records.size() == scene.chart.soundings.size());
    const SoundingSpikeRecord &centre = recordAt(result, 0);
    CHECK(centre.judged);
    CHECK(!centre.standingOut);
    for (const SoundingSpikeRecord &r : result.records)
      CHECK(!r.standingOut);
  }
  const Scene cone = radialConeScene(20.0, 8.0, false, 5000, 5000, 1000, 24, 8);
  const SoundingSpikeResult coneResult = measureSoundingSpikes(cone.tin, cone.chart);
  REQUIRE(coneResult.records.size() == 1);
  CHECK(coneResult.records[0].judged);
  CHECK(coneResult.records[0].standingOut);
}

LL_TEST(sounding_spikes_wall_distance_sets_the_chart_radius)
{
  const auto fn = [](double x, double y) { return 12.0 + 0.01 * x + 0.01 * y; };
  Scene scene = gridScene(21, 10, fn, {Point{100, 100}});
  Wall wall;
  wall.type = WallType::Quay;
  wall.drySideHeightM = 0.0;
  wall.line = {Point{105, 100}, Point{105, 101}};
  scene.chart.walls.push_back(wall);
  const SoundingSpikeResult result = measureSoundingSpikes(scene.tin, scene.chart);
  REQUIRE(result.records.size() == 1);
  CHECK(result.records[0].judged);
  CHECK(std::fabs(result.records[0].localSpacingM - 5.0 / 3.0) < 1e-9);
  CHECK(!result.records[0].standingOut);
}

LL_TEST(sounding_spikes_ray_through_concave_water_corner_leaves_water)
{
  const auto fn = [](double x, double y) { return 12.0 + 0.01 * x + 0.01 * y; };
  Scene scene = gridScene(21, 10, fn, {Point{100, 100}});
  LandArea land;
  const Point a{103, 100};
  const Point b{104, 99};
  const Point c{105, 100};
  const Point d{104, 101};
  land.boundary = {Segment{a, b}, Segment{b, c}, Segment{c, d}, Segment{d, a}};
  scene.chart.land.push_back(land);
  addSquareContour(scene, Point{100, 100}, 30);
  const SoundingSpikeResult result = measureSoundingSpikes(scene.tin, scene.chart);
  REQUIRE(result.records.size() == 1);
  CHECK(!result.records[0].judged);
  CHECK(result.records[0].reason == SoundingSpikeReason::LeavesWater);
}

LL_TEST(sounding_spikes_jittered_mesh_crease_along_mesh_edges_is_not_a_spike)
{
  for (const double risePerRow : {10.0, 100.0})
  {
    for (const double angleDeg : {7.0, 15.0, 22.0, 30.0})
    {
      const Scene scene = jitteredCreaseAlongEdgesScene(angleDeg, 8, 10000, risePerRow);
      const SoundingSpikeResult result = measureSoundingSpikes(scene.tin, scene.chart);
      REQUIRE(result.records.size() == scene.chart.soundings.size());
      CHECK(result.records[0].judged);
      for (const SoundingSpikeRecord &r : result.records)
        CHECK(!r.standingOut);
    }
  }
}

LL_TEST(sounding_spikes_plane_crease_not_followed_by_mesh_is_bounded_by_its_saw_tooth)
{
  for (const bool jitter : {false, true})
  {
    for (const double slope : {0.1, 0.5})
    {
      for (const double angleDeg : {5.0, 10.0, 20.0, 40.0})
      {
        const Scene scene = creaseGridScene(angleDeg, slope, jitter);
        const SoundingSpikeResult result = measureSoundingSpikes(scene.tin, scene.chart);
        REQUIRE(result.records.size() == 1);
        const SoundingSpikeRecord &r = result.records[0];
        CHECK(r.judged);
        if (r.standingOut)
        {
          const double sawTooth = creaseSawToothWithinRadius(scene, angleDeg, slope, 2.0 * r.localSpacingM);
          CHECK(sawTooth > 0.0);
          CHECK(std::fabs(r.value) <= sawTooth);
        }
      }
    }
  }
}

LL_TEST(sounding_spikes_elongated_cones_stand_out)
{
  for (const double aspect : {2.0, 3.0, 4.0})
  {
    for (const double height : {1.0, 3.0})
    {
      const auto fn = [aspect, height](double x, double y)
      {
        const double d = std::hypot((x - 120.0) / (20.0 * aspect), (y - 120.0) / 20.0);
        return 20.0 - std::max(0.0, 1.0 - d) * height;
      };
      Scene scene = gridScene(25, 10, fn, {Point{120, 120}});
      addSquareContour(scene, Point{120, 120}, 30);
      scaleScene(scene, 1000);
      const SoundingSpikeResult result = measureSoundingSpikes(scene.tin, scene.chart);
      REQUIRE(result.records.size() == 1);
      CHECK(result.records[0].judged);
      CHECK(result.records[0].standingOut);
      CHECK(result.records[0].value > 0.0);
    }
  }
}

LL_TEST(sounding_spikes_tent_on_crest_and_at_slope_foot_stands_out)
{
  for (const bool crest : {false, true})
  {
    for (const double baseSlope : {0.05, 0.1, 0.3})
    {
      for (const double height : {0.5, 1.0, 2.0})
      {
        const auto fn = [crest, baseSlope, height](double x, double y)
        {
          const double d = std::hypot(x - 120.0, y - 120.0);
          const double background =
              crest ? baseSlope * std::fabs(x - 120.0) : (x < 120.0 ? -baseSlope * (x - 120.0) : 0.0);
          return 20.0 + background - std::max(0.0, 1.0 - d / 20.0) * height;
        };
        Scene scene = gridScene(25, 10, fn, {Point{120, 120}});
        addSquareContour(scene, Point{120, 120}, 30);
        scaleScene(scene, 1000);
        const SoundingSpikeResult result = measureSoundingSpikes(scene.tin, scene.chart);
        REQUIRE(result.records.size() == 1);
        CHECK(result.records[0].judged);
        CHECK(result.records[0].standingOut);
        CHECK(result.records[0].value > 0.0);
      }
    }
  }
}

LL_TEST(sounding_spikes_tent_on_fan_of_long_triangles_stands_out)
{
  for (const double stretch : {2.0, 4.0, 8.0})
  {
    Scene scene = sliverFanTentScene(stretch);
    scaleScene(scene, 1000);
    const SoundingSpikeResult result = measureSoundingSpikes(scene.tin, scene.chart);
    REQUIRE(result.records.size() == 1);
    CHECK(result.records[0].judged);
    CHECK(result.records[0].standingOut);
    CHECK(result.records[0].value > 0.0);
  }
}

LL_TEST(sounding_spikes_small_cones_and_pits_on_slopes_stay_spikes)
{
  for (const double slope : {0.0, 0.02, 0.1})
  {
    for (const double height : {0.1, 0.3, 1.0, 3.0})
    {
      for (const bool pit : {false, true})
      {
        Scene scene = radialConeScene(200.0, height, pit, 5000, 5000, 1000, 24, 8);
        addPlaneSlope(scene, slope);
        const SoundingSpikeResult result = measureSoundingSpikes(scene.tin, scene.chart);
        REQUIRE(result.records.size() == 1);
        CHECK(result.records[0].judged);
        CHECK(result.records[0].standingOut);
      }
    }
  }
}

LL_TEST(sounding_spikes_tent_value_is_same_on_coarse_and_fourfold_finer_mesh)
{
  const auto fn = [](double x, double y)
  {
    const double d = std::hypot(x - 200.0, y - 200.0);
    return 20.0 - std::max(0.0, 1.0 - d / 100.0) * 4.0;
  };
  const auto makeScene = [&](std::int64_t step)
  {
    Scene scene = gridScene(static_cast<int>(400 / step) + 1, step, fn, {Point{200, 200}});
    addSquareContour(scene, Point{200, 200}, 60);
    return scene;
  };
  Scene coarse = makeScene(20);
  Scene fine = makeScene(5);
  const SoundingSpikeResult coarseResult = measureSoundingSpikes(coarse.tin, coarse.chart);
  const SoundingSpikeResult fineResult = measureSoundingSpikes(fine.tin, fine.chart);
  REQUIRE(coarseResult.records.size() == 1);
  REQUIRE(fineResult.records.size() == 1);
  const SoundingSpikeRecord &a = coarseResult.records[0];
  const SoundingSpikeRecord &b = fineResult.records[0];
  CHECK(a.judged);
  CHECK(b.judged);
  CHECK(std::fabs(a.localSpacingM - 20.0) < 1e-9);
  CHECK(std::fabs(b.localSpacingM - 20.0) < 1e-9);
  CHECK(a.standingOut);
  CHECK(b.standingOut);
  const double analytic = 0.4;
  // The gap is the P1 linearization error of the cone; both values stay near the analytic one.
  CHECK(std::fabs(a.value - b.value) <= 0.05 * analytic);
  CHECK(std::fabs(a.value - analytic) <= 0.1 * analytic);
  CHECK(std::fabs(b.value - analytic) <= 0.1 * analytic);
}

LL_TEST(sounding_spikes_smooth_hump_is_not_flagged_when_mesh_resolves_it)
{
  const auto fn = [](double x, double y)
  {
    const double dx = x - 200.0;
    const double dy = y - 200.0;
    return 20.0 - 2.0 * std::exp(-(dx * dx + dy * dy) / (2.0 * 40.0 * 40.0));
  };
  const auto makeScene = [&](std::int64_t step)
  {
    Scene scene = gridScene(static_cast<int>(400 / step) + 1, step, fn, {Point{200, 200}});
    addSquareContour(scene, Point{200, 200}, 30);
    return scene;
  };
  Scene resolved = makeScene(10);
  Scene coarse = makeScene(100);
  const SoundingSpikeResult resolvedResult = measureSoundingSpikes(resolved.tin, resolved.chart);
  const SoundingSpikeResult coarseResult = measureSoundingSpikes(coarse.tin, coarse.chart);
  REQUIRE(resolvedResult.records.size() == 1);
  REQUIRE(coarseResult.records.size() == 1);
  CHECK(std::fabs(resolvedResult.records[0].localSpacingM - 10.0) < 1e-9);
  CHECK(std::fabs(coarseResult.records[0].localSpacingM - 10.0) < 1e-9);
  CHECK(resolvedResult.records[0].judged);
  CHECK(!resolvedResult.records[0].standingOut);
  CHECK(coarseResult.records[0].judged);
  CHECK(coarseResult.records[0].standingOut);
}

LL_TEST(sounding_spikes_output_is_deterministic)
{
  const Scene scene =
      gridScene(15, 10, [](double x, double y) { return 10.0 + 0.03 * x - 0.02 * y; }, {Point{70, 70}, Point{90, 110}});
  const SoundingSpikeResult a = measureSoundingSpikes(scene.tin, scene.chart);
  const SoundingSpikeResult b = measureSoundingSpikes(scene.tin, scene.chart);
  REQUIRE(a.records.size() == b.records.size());
  for (std::size_t i = 0; i < a.records.size(); ++i)
  {
    CHECK(a.records[i].soundingIndex == b.records[i].soundingIndex);
    CHECK(a.records[i].judged == b.records[i].judged);
    CHECK(a.records[i].standingOut == b.records[i].standingOut);
    CHECK(a.records[i].value == b.records[i].value);
    CHECK(a.records[i].limit == b.records[i].limit);
  }
  CHECK(a.controlNodes == b.controlNodes);
}
