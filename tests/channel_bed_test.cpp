#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <set>
#include <utility>
#include <vector>

#include "chart_reader.h"
#include "compartment_checks.h"
#include "densify.h"
#include "geomorph/channel_bed.h"
#include "geomorph/isobath_channels.h"
#include "geomorph/ring_topology.h"
#include "stage4.h"
#include "test_harness.h"

using namespace leadline;

namespace
{

constexpr std::int64_t kLength = 4000;
constexpr std::int64_t kHalf = 60; // from the middle to a wall
constexpr double kWall = 2.0;

std::int64_t middleAt(std::int64_t x) { return std::lround(250.0 * std::sin(static_cast<double>(x) / 500.0)); }

std::vector<Point> along(std::int64_t offset)
{
  std::vector<Point> out;
  for (std::int64_t x = 0; x <= kLength; x += 40)
  {
    out.push_back({x, middleAt(x) + offset});
  }
  return out;
}

void addSounding(SparseChart &chart, std::int64_t x, std::int64_t offset, double depth)
{
  chart.soundings.push_back({{x, middleAt(x) + offset}, depth});
}

// Two winding 2 m isobaths with shoals of 1 m outside; the water between them is still empty.
SparseChart emptyChannel()
{
  SparseChart chart;
  for (const std::int64_t side : {kHalf, -kHalf})
  {
    chart.contours.push_back({kWall, lineSegments(along(side))});
    for (std::int64_t x = 200; x < kLength; x += 400)
    {
      addSounding(chart, x, side * 6, 1.0);
    }
  }
  return chart;
}

SparseChart channelWithBed(double depth)
{
  SparseChart chart = emptyChannel();
  for (std::int64_t x = 200; x < kLength; x += 400)
  {
    addSounding(chart, x, 0, depth);
  }
  return chart;
}

// Depth of a parabolic section `below` metres deep under the walls.
double sectionDepth(double below, std::int64_t offset)
{
  const double u = static_cast<double>(offset) / static_cast<double>(kHalf);
  return kWall + below * (1.0 - u * u);
}

std::vector<ChannelBed> bedsOf(const SparseChart &chart)
{
  return findChannelBeds(chart, buildMeshFromChart(chart).tin, findIsobathPairs(chart));
}

SurfaceBuild surfaceOf(const SparseChart &chart, bool beds)
{
  SurfaceParams params;
  params.tension.channelBeds = beds;
  return buildSurface(chart, surface::SurfaceMethod::Tension, params);
}

// Triangle edges from one 2 m isobath to the other. The two that close the open ends of the channel do not count.
std::size_t wallToWall(const SurfaceBuild &surface)
{
  const auto sideOf = [](Point p)
  {
    const std::int64_t offset = p.y - middleAt(p.x);
    return p.x % 40 == 0 && std::abs(offset) == kHalf ? (offset > 0 ? 1 : -1) : 0;
  };
  const Triangulation &mesh = surface.tin.ct.mesh;
  std::set<std::pair<int, int>> out;
  for (const Triangle &t : mesh.triangles)
  {
    for (const auto &[a, b] : {std::pair{t.a, t.b}, std::pair{t.b, t.c}, std::pair{t.c, t.a}})
    {
      const Point p = mesh.vertices[a];
      const Point q = mesh.vertices[b];
      const bool end = p.x == q.x && (p.x == 0 || p.x == kLength);
      if (!end && sideOf(p) * sideOf(q) == -1)
      {
        out.insert(std::minmax(a, b));
      }
    }
  }
  return out.size();
}

// Smallest depth on the middle line away from the ends of the channel.
double shallowestOnBed(const ChannelBed &bed)
{
  double least = 1e9;
  for (std::size_t i = 0; i < bed.line.size(); ++i)
  {
    least = std::isfinite(bed.depth[i]) ? std::min(least, bed.depth[i]) : least;
  }
  return least;
}

double deepestOnBed(const ChannelBed &bed)
{
  double most = -1e9;
  for (const double z : bed.depth)
  {
    most = std::isfinite(z) ? std::max(most, z) : most;
  }
  return most;
}

} // namespace

LL_TEST(channel_bed_runs_along_the_middle)
{
  const std::vector<ChannelBed> beds = bedsOf(channelWithBed(6.0));
  REQUIRE(beds.size() == 1);
  CHECK(beds[0].line.size() == beds[0].depth.size());
  CHECK(beds[0].line.size() > 40);
  for (std::size_t i = 0; i < beds[0].line.size(); ++i)
  {
    const Point p = beds[0].line[i];
    CHECK(std::abs(p.y - middleAt(p.x)) < kHalf / 2);
    const bool measured = p.x >= 200 && p.x <= kLength - 200; // the outermost soundings
    CHECK(std::isnan(beds[0].depth[i]) ? !measured : std::fabs(beds[0].depth[i] - 6.0) < 0.05);
  }
}

LL_TEST(channel_bed_reads_a_sounding_off_the_middle_through_the_section)
{
  SparseChart chart = emptyChannel();
  int k = 0;
  for (std::int64_t x = 200; x < kLength; x += 400, ++k)
  {
    const std::int64_t offset = k % 3 == 0 ? 0 : (k % 3 == 1 ? 40 : -40); // two of three are 5.3 m, the bed is 8 m
    addSounding(chart, x, offset, sectionDepth(6.0, offset));
  }
  const std::vector<ChannelBed> beds = bedsOf(chart);
  REQUIRE(beds.size() == 1);
  CHECK(shallowestOnBed(beds[0]) > 7.0);
}

LL_TEST(channel_bed_is_not_pulled_down_by_a_sounding_at_a_wall)
{
  SparseChart chart = channelWithBed(6.0);
  addSounding(chart, 2000, kHalf - 4, 5.0); // read through the section alone this would be a hole of 26 m
  const std::vector<ChannelBed> beds = bedsOf(chart);
  REQUIRE(beds.size() == 1);
  CHECK(deepestOnBed(beds[0]) < 6.05);
}

LL_TEST(channel_bed_is_never_below_the_deepest_sounding)
{
  SparseChart chart = emptyChannel();
  addSounding(chart, 1000, 48, 5.0); // the section alone would put the middle at 10.3 m
  addSounding(chart, 3000, -48, 4.0);
  const std::vector<ChannelBed> beds = bedsOf(chart);
  REQUIRE(beds.size() == 1);
  CHECK(deepestOnBed(beds[0]) <= 5.0);
  CHECK(deepestOnBed(beds[0]) > 4.0);
}

LL_TEST(channel_bed_does_not_carry_a_sounding_to_the_end_of_the_channel)
{
  SparseChart chart = emptyChannel();
  addSounding(chart, 2000, 0, 60.0);
  const std::vector<ChannelBed> beds = bedsOf(chart);
  REQUIRE(beds.size() == 1);
  bool told = false;
  for (std::size_t i = 0; i < beds[0].line.size(); ++i)
  {
    const bool near = std::abs(beds[0].line[i].x - 2000) <= 2 * kHalf;
    CHECK(near || std::isnan(beds[0].depth[i]));
    told = told || std::isfinite(beds[0].depth[i]);
  }
  CHECK(told);
}

LL_TEST(channel_bed_leaves_the_depth_to_an_isobath_inside_the_channel)
{
  SparseChart chart = channelWithBed(6.0);
  const std::vector<Point> pool{{1900, middleAt(1900) - 20},
                                {2100, middleAt(2100) - 20},
                                {2100, middleAt(2100) + 20},
                                {1900, middleAt(1900) + 20},
                                {1900, middleAt(1900) - 20}};
  chart.contours.push_back({5.0, lineSegments(pool)});
  const std::vector<ChannelBed> beds = bedsOf(chart);
  REQUIRE(beds.size() == 1);
  bool open = false;
  for (std::size_t i = 0; i < beds[0].line.size(); ++i)
  {
    const std::int64_t x = beds[0].line[i].x;
    CHECK(x < 1920 || x > 2080 || std::isnan(beds[0].depth[i]));
    open = open || std::isnan(beds[0].depth[i]);
  }
  CHECK(open);
}

LL_TEST(channel_bed_yields_to_dense_soundings_the_profile_cannot_tell)
{
  SparseChart chart = emptyChannel();
  // A floor that leans to one side: no section with its low in the middle.
  for (std::int64_t x = 1000; x < 3000; x += 20)
  {
    for (const std::int64_t offset : {-45, -15, 15, 45})
    {
      addSounding(chart, x, offset, 10.0 + static_cast<double>(offset) / 7.5);
    }
  }
  const std::vector<ChannelBed> beds = bedsOf(chart);
  CHECK(!beds.empty());
  for (const ChannelBed &bed : beds)
  {
    CHECK(std::all_of(bed.depth.begin(), bed.depth.end(), [](double z) { return std::isnan(z); }));
    CHECK(std::none_of(bed.line.begin(), bed.line.end(), [](Point p) { return p.x > 1200 && p.x < 2800; }));
  }
  CHECK(wallToWall(surfaceOf(chart, true)) == 0);
}

LL_TEST(channel_bed_without_soundings_is_a_line_without_depth)
{
  const SparseChart measured = channelWithBed(6.0);
  const SparseChart empty = emptyChannel();
  const std::vector<ChannelBed> beds =
      findChannelBeds(empty, buildMeshFromChart(empty).tin, findIsobathPairs(measured));
  REQUIRE(beds.size() == 1);
  CHECK(beds[0].line.size() > 40);
  CHECK(std::all_of(beds[0].depth.begin(), beds[0].depth.end(), [](double z) { return std::isnan(z); }));
}

LL_TEST(channel_bed_keeps_edges_from_joining_the_walls_of_the_product_surface)
{
  SparseChart chart = emptyChannel();
  for (std::int64_t x = 200; x < kLength; x += 400)
  {
    addSounding(chart, x, 7, 6.0); // beside the line: a sounding on it would split a link in two
  }
  const SurfaceBuild without = surfaceOf(chart, false);
  const SurfaceBuild with = surfaceOf(chart, true);
  CHECK(wallToWall(without) > 20);
  CHECK(wallToWall(with) == 0);
  // The bed is one unbroken chain of edges of the mesh, and none of them passes for a line of the chart.
  const Triangulation &mesh = with.tin.ct.mesh;
  std::set<std::pair<std::pair<std::int64_t, std::int64_t>, std::pair<std::int64_t, std::int64_t>>> edges;
  for (const Triangle &t : mesh.triangles)
  {
    for (const auto &[a, b] : {std::pair{t.a, t.b}, std::pair{t.b, t.c}, std::pair{t.c, t.a}})
    {
      const Point p = mesh.vertices[a];
      const Point q = mesh.vertices[b];
      edges.insert({{p.x, p.y}, {q.x, q.y}});
      edges.insert({{q.x, q.y}, {p.x, p.y}});
    }
  }
  const std::vector<Point> line = bedsOf(chart)[0].line;
  for (std::size_t i = 0; i + 1 < line.size(); ++i)
  {
    CHECK(edges.count({{line[i].x, line[i].y}, {line[i + 1].x, line[i + 1].y}}) == 1);
  }
  CHECK(with.input.constraints.size() == without.input.constraints.size());
  CHECK(with.tin.ct.constrained.size() == without.tin.ct.constrained.size());
  const OriginalsDrift drift = originalNodeDrift(with, chart);
  CHECK(drift.maxX == 0.0);
  CHECK(drift.maxY == 0.0);
  CHECK(drift.maxZ == 0.0);
}

LL_TEST(channel_bed_leaves_a_chart_without_channels_alone)
{
  SparseChart chart;
  std::vector<Point> shore;
  for (std::int64_t x = 0; x <= kLength; x += 40)
  {
    shore.push_back({x, 0});
  }
  chart.contours.push_back({kWall, lineSegments(shore)});
  for (std::int64_t x = 200; x < kLength; x += 400)
  {
    chart.soundings.push_back({{x, 900}, 9.0});
    chart.soundings.push_back({{x, -900}, 1.0});
  }
  CHECK(bedsOf(chart).empty());
  const SurfaceBuild without = surfaceOf(chart, false);
  const SurfaceBuild with = surfaceOf(chart, true);
  CHECK(without.tin.depth == with.tin.depth);
  CHECK(without.input.nodes == with.input.nodes);
}
