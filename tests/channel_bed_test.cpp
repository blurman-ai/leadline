#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <limits>
#include <map>
#include <numeric>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "cdt.h"
#include "chart_quantizer.h"
#include "chart_reader.h"
#include "compartment_checks.h"
#include "dcel.h"
#include "densify.h"
#include "geomorph/channel_bed.h"
#include "geomorph/chart_forms.h"
#include "geomorph/charted_faces.h"
#include "geomorph/isobath_channels.h"
#include "geomorph/ring_topology.h"
#include "interpolate/channel_bed_mesh.h"
#include "interpolate/sample.h"
#include "interpolate/tension_surface.h"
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

SparseChart scaledChannel(SparseChart chart, std::int64_t factor)
{
  for (Contour &contour : chart.contours)
  {
    for (Segment &segment : contour.segments)
    {
      segment.a.x *= factor;
      segment.a.y *= factor;
      segment.b.x *= factor;
      segment.b.y *= factor;
    }
  }
  for (Sounding &sounding : chart.soundings)
  {
    sounding.pos.x *= factor;
    sounding.pos.y *= factor;
  }
  return chart;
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

// All vertices of the pieces in one line, along the channel.
ChannelBed joined(const std::vector<ChannelBed> &beds)
{
  std::vector<std::pair<Point, double>> at;
  for (const ChannelBed &bed : beds)
  {
    for (std::size_t i = 0; i < bed.line.size(); ++i)
    {
      at.emplace_back(bed.line[i], bed.depth[i]);
    }
  }
  std::stable_sort(at.begin(), at.end(), [](const auto &p, const auto &q) { return p.first.x < q.first.x; });
  ChannelBed out;
  for (const auto &[p, z] : at)
  {
    out.line.push_back(p);
    out.depth.push_back(z);
  }
  return out;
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

double altitudeAcrossBedEdge(const CdtInput &input, const Triangulation &mesh, int bedA, int bedB)
{
  double best = std::numeric_limits<double>::infinity();
  for (const Triangle &t : mesh.triangles)
  {
    const std::array<int, 3> ids = {t.a, t.b, t.c};
    if (std::find(ids.begin(), ids.end(), bedA) == ids.end() || std::find(ids.begin(), ids.end(), bedB) == ids.end())
    {
      continue;
    }
    const Point a = input.nodes[static_cast<std::size_t>(t.a)];
    const Point b = input.nodes[static_cast<std::size_t>(t.b)];
    const Point c = input.nodes[static_cast<std::size_t>(t.c)];
    const double ab = std::hypot(static_cast<double>(a.x - b.x), static_cast<double>(a.y - b.y));
    const double bc = std::hypot(static_cast<double>(b.x - c.x), static_cast<double>(b.y - c.y));
    const double ca = std::hypot(static_cast<double>(c.x - a.x), static_cast<double>(c.y - a.y));
    const double twiceArea = std::abs(static_cast<double>((b.x - a.x) * (c.y - a.y) - (c.x - a.x) * (b.y - a.y)));
    best = std::min(best, twiceArea / std::max({ab, bc, ca}));
  }
  return best / 1000.0;
}

Point scaledPoint(double x, double y) { return {std::llround(1000.0 * x), std::llround(1000.0 * y)}; }

std::vector<Point> box(std::int64_t x0, std::int64_t x1, std::int64_t y0, std::int64_t y1)
{
  return {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}, {x0, y0}};
}

// Two straight 2 m isobaths 120 m apart, all their vertices opposite each other.
SparseChart straightChannel(std::int64_t step = 40)
{
  SparseChart chart;
  for (const std::int64_t y : {kHalf, -kHalf})
  {
    std::vector<Point> wall;
    for (std::int64_t x = 0; x <= kLength; x += step)
    {
      wall.push_back({x, y});
    }
    chart.contours.push_back({kWall, lineSegments(wall)});
    for (std::int64_t x = 200; x < kLength; x += 400)
    {
      chart.soundings.push_back({{x, 6 * y}, 1.0});
    }
  }
  return chart;
}

} // namespace

LL_TEST(channel_bed_runs_along_the_middle)
{
  const ChannelBed bed = joined(bedsOf(channelWithBed(6.0)));
  REQUIRE(!bed.line.empty());
  CHECK(bed.line.size() == bed.depth.size());
  CHECK(bed.line.size() > 40);
  for (std::size_t i = 0; i < bed.line.size(); ++i)
  {
    const Point p = bed.line[i];
    CHECK(std::abs(p.y - middleAt(p.x)) < kHalf / 2);
    const bool measured = p.x >= 200 && p.x <= kLength - 200; // the outermost soundings
    CHECK(std::isnan(bed.depth[i]) ? !measured : std::fabs(bed.depth[i] - 6.0) < 0.05);
  }
}

LL_TEST(channel_bed_reads_a_sounding_off_the_middle_through_the_section)
{
  SparseChart chart = emptyChannel();
  int k = 0;
  for (std::int64_t x = 200; x < kLength; x += 400, ++k)
  {
    const std::int64_t offset = k % 2 == 0 ? 0 : (k % 4 == 1 ? 40 : -40); // every other one is 5.3 m, the bed is 8 m
    addSounding(chart, x, offset, sectionDepth(6.0, offset));
  }
  const ChannelBed bed = joined(bedsOf(chart));
  REQUIRE(!bed.line.empty());
  for (std::size_t i = 0; i < bed.line.size(); ++i)
  {
    // Past the outermost ones only one sounding tells, and the bed is not below that.
    CHECK(bed.line[i].x < 200 || bed.line[i].x > 3400 || bed.depth[i] > 7.0);
  }
}

LL_TEST(channel_bed_is_not_pulled_down_by_a_sounding_at_a_wall)
{
  SparseChart chart = channelWithBed(6.0);
  addSounding(chart, 2000, kHalf - 4, 5.0); // read through the section alone this would be a hole of 26 m
  const ChannelBed bed = joined(bedsOf(chart));
  REQUIRE(!bed.line.empty());
  CHECK(deepestOnBed(bed) < 6.05);
}

LL_TEST(channel_bed_is_never_below_the_deepest_sounding)
{
  SparseChart chart = emptyChannel();
  addSounding(chart, 1000, 48, 5.0); // the section alone would put the middle at 10.3 m
  addSounding(chart, 3000, -48, 4.0);
  const ChannelBed bed = joined(bedsOf(chart));
  REQUIRE(!bed.line.empty());
  CHECK(deepestOnBed(bed) <= 5.0);
  CHECK(deepestOnBed(bed) > 4.0);
}

LL_TEST(channel_bed_does_not_carry_a_sounding_to_the_end_of_the_channel)
{
  SparseChart chart = emptyChannel();
  addSounding(chart, 2000, 0, 60.0);
  const ChannelBed bed = joined(bedsOf(chart));
  REQUIRE(!bed.line.empty());
  bool told = false;
  for (std::size_t i = 0; i < bed.line.size(); ++i)
  {
    const bool near = std::abs(bed.line[i].x - 2000) <= 2 * kHalf;
    CHECK(near || std::isnan(bed.depth[i]));
    told = told || std::isfinite(bed.depth[i]);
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
  const ChannelBed bed = joined(bedsOf(chart));
  REQUIRE(!bed.line.empty());
  bool open = false;
  for (std::size_t i = 0; i < bed.line.size(); ++i)
  {
    const std::int64_t x = bed.line[i].x;
    CHECK(x < 1920 || x > 2080 || std::isnan(bed.depth[i]));
    open = open || std::isnan(bed.depth[i]);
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
  REQUIRE(beds.size() == 1); // nothing on its way: one piece from end to end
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
  // The triangles of the chart dam the channel. Rule M3 parts the walls in the product even where no bed is laid.
  CHECK(wallToWall(buildSurface(chart, surface::SurfaceMethod::Naive, SurfaceParams{})) > 20);
  CHECK(wallToWall(without) == 0);
  CHECK(wallToWall(with) == 0);
  // Every piece of the bed is an unbroken chain of edges of the mesh, and none of them passes for a line of the chart.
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
  for (const ChannelBed &bed : bedsOf(chart))
  {
    const std::vector<Point> &line = bed.line;
    for (std::size_t i = 0; i + 1 < line.size(); ++i)
    {
      CHECK(edges.count({{line[i].x, line[i].y}, {line[i + 1].x, line[i + 1].y}}) == 1);
    }
  }
  CHECK(with.input.constraints.size() == without.input.constraints.size());
  CHECK(with.tin.ct.constrained.size() == without.tin.ct.constrained.size());
  const OriginalsDrift drift = originalNodeDrift(with, chart);
  CHECK(drift.maxX == 0.0);
  CHECK(drift.maxY == 0.0);
  CHECK(drift.maxZ == 0.0);
}

LL_TEST(channel_bed_local_relaxation_removes_the_long_thin_face_without_moving_the_bed)
{
  // Face 50205's A–B–C sliver; scale the same dimensionless fixture to catch metre-specific thresholds.
  SparseChart chart;
  chart.scaleX = chart.scaleY = 1000.0;
  for (const std::int64_t factor : {1, 2})
  {
    const Point support = scaledPoint(5873.986667 * factor, 5958.539799 * factor);
    const Point nearby = scaledPoint(5909.760093 * factor, 5893.860135 * factor);
    const Point bedA = scaledPoint(5893.360639 * factor, 5885.983775 * factor);
    const Point bedB = scaledPoint(5945.301995 * factor, 5908.871167 * factor);
    TensionOdtCache cache;
    cache.input.nodes = {support, nearby};
    cache.input.depth = {5.8, 5.8};
    cache.input.wallNode = {false, false};
    cache.fixedNodes = 0;
    cache.originalNodes = 0;
    cache.freeNodes = 2;
    const ChannelBed bed{{bedA, bedB}, {5.1, 5.1}, {5.8, 5.8}, {5.8, 5.8}};
    insertChannelBeds({bed}, cache);
    cache.ct = delaunayConstrained(cache.input.nodes, cache.input.constraints);
    const double before = altitudeAcrossBedEdge(cache.input, cache.ct.mesh, 2, 3);
    const double bedEdge =
        std::hypot(static_cast<double>(bedB.x - bedA.x), static_cast<double>(bedB.y - bedA.y)) / chart.scaleX;
    CHECK(before / bedEdge < 0.02);

    const std::vector<Point> bedPositions = {cache.input.nodes[2], cache.input.nodes[3]};
    const std::vector<double> depths = cache.input.depth;
    odtRelocateBedAdjacentVertices(cache, quantizerFromChart(chart));
    cache.ct = delaunayConstrained(cache.input.nodes, cache.input.constraints);
    const double after = altitudeAcrossBedEdge(cache.input, cache.ct.mesh, 2, 3);

    CHECK(after / bedEdge > 10.0 * (before / bedEdge));
    CHECK(cache.input.nodes[2] == bedPositions[0]);
    CHECK(cache.input.nodes[3] == bedPositions[1]);
    CHECK(cache.input.nodes[1] != nearby);
    CHECK(cache.input.depth == depths);
    CHECK(cache.bedMeshNode[2] == 1);
    CHECK(cache.bedMeshNode[3] == 1);
  }
}

LL_TEST(channel_bed_relocation_keeps_computed_vertices_on_non_bed_constraints)
{
  TensionOdtCache cache;
  cache.input.nodes = {{0, 0}, {5, 0}, {10, 0}, {7, 5}, {3, -8}};
  cache.input.depth = {2.0, 3.0, 4.0, 5.0, 6.0};
  cache.input.wallNode = {false, false, false, false, false};
  cache.input.constraints = {{0, 2, false}};
  cache.fixedNodes = 0;
  cache.originalNodes = 0;
  cache.freeNodes = 5;
  cache.chartedConstraints = 1;
  cache.bedMeshNode = {0, 0, 0, 1, 0};
  const ConstrainedTriangulation before = delaunayConstrained(cache.input.nodes, cache.input.constraints);
  CHECK(std::any_of(before.constrained.begin(), before.constrained.end(),
                    [](const ConstraintSegment &edge) { return edge.u == 1 || edge.v == 1; }));

  const Point constrainedNode = cache.input.nodes[1];
  CdtInput unconstrained = cache.input;
  const Quantizer q{1.0, 1.0, 0.0, 0.0};
  odtRelocateFreeVertices(unconstrained, 0, q, 1);
  CHECK(unconstrained.nodes[1] != constrainedNode);
  odtRelocateBedAdjacentVertices(cache, q);
  CHECK(cache.input.nodes[1] == constrainedNode);
}

LL_TEST(channel_bed_relocation_runs_through_the_production_surface_build)
{
  for (const std::int64_t factor : {1, 2})
  {
    const SparseChart chart = scaledChannel(channelWithBed(6.0), factor);
    const SurfaceBuild off = surfaceOf(chart, false);
    const SurfaceBuild on = surfaceOf(chart, true);
    CHECK(on.originalNodeCount == off.originalNodeCount);
    CHECK(on.bedNode.size() == on.tin.ct.mesh.vertices.size());

    bool movedFreeNode = false;
    const std::size_t shared = std::min(off.tin.ct.mesh.vertices.size(), on.tin.ct.mesh.vertices.size());
    for (std::size_t i = static_cast<std::size_t>(on.originalNodeCount); i < shared; ++i)
    {
      movedFreeNode = movedFreeNode || off.tin.ct.mesh.vertices[i] != on.tin.ct.mesh.vertices[i];
    }
    CHECK(movedFreeNode);

    const OriginalsDrift drift = originalNodeDrift(on, chart);
    CHECK(drift.maxX == 0.0);
    CHECK(drift.maxY == 0.0);
    CHECK(drift.maxZ == 0.0);
  }
}

// #262: the depth area says 2 to 5 m, the soundings inside it say 10.
LL_TEST(channel_bed_is_not_held_up_by_a_depth_area_that_the_soundings_break)
{
  SparseChart chart = channelWithBed(10.0);
  DeparePolygon area;
  area.zmin = kWall;
  area.zmax = 5.0;
  std::vector<Point> ring = along(kHalf);
  const std::vector<Point> back = along(-kHalf);
  ring.insert(ring.end(), back.rbegin(), back.rend());
  ring.push_back(ring.front());
  area.boundary = lineSegments(ring);
  chart.depare = {area};
  const SurfaceBuild built = surfaceOf(chart, true);
  const std::vector<Point> &nodes = built.tin.ct.mesh.vertices;
  int onBed = 0;
  for (std::size_t i = 0; i < nodes.size(); ++i)
  {
    if (nodes[i].x > 200 && nodes[i].x < 3800 && std::abs(nodes[i].y - middleAt(nodes[i].x)) < 5)
    {
      ++onBed;
      CHECK(built.tin.depth[i] > 8.0); // the bed is soft, it may sag a little
    }
  }
  CHECK(onBed > 40);
}

// #303: the channel of US5LMOEE, 5.0 to 5.2 m by its soundings, with lanes dredged to 5.8 and 6 m beside them. The bed
// went by the soundings and the vertices next to it by the lanes, up to 0.9 m deeper: a ridge with teeth.
LL_TEST(channel_bed_is_no_ridge_between_the_vertices_of_dredged_lanes)
{
  const SparseChart chart = readChart(std::string(LEADLINE_FIXTURES_DIR) + "/real/enc_us5lmoee_channel_sub.chart");
  const SurfaceBuild built = surfaceOf(chart, true);
  const auto computed = [&](int v)
  { return v >= built.tensionStats.fixedNodes && built.bedNode[static_cast<std::size_t>(v)] == 0; };
  const auto onBed = [&](int v) { return built.bedNode[static_cast<std::size_t>(v)] != 0; };
  double worst = 0.0;
  int count = 0;
  for (std::size_t f = 0; f < built.tin.ct.mesh.triangles.size(); ++f)
  {
    const Triangle &t = built.tin.ct.mesh.triangles[f];
    for (const auto &[a, b] : {std::pair{t.a, t.b}, std::pair{t.b, t.c}, std::pair{t.c, t.a}})
    {
      if (!built.landMask[f] && (onBed(a) ? computed(b) : onBed(b) && computed(a)))
      {
        const double off = built.tin.depth[static_cast<std::size_t>(b)] - built.tin.depth[static_cast<std::size_t>(a)];
        worst = std::max(worst, onBed(a) ? off : -off);
        ++count;
      }
    }
  }
  CHECK(count > 40);
  CHECK(worst < 0.1);
}

// #303: a computed line is no place for a crease: the vertices beside it lie at any distance, so the sides came out as
// a row of teeth. The channel is the same all along, so at one offset from the middle there is one depth.
LL_TEST(channel_bed_has_even_sides)
{
  SparseChart chart = straightChannel();
  for (std::int64_t x = 200; x < kLength; x += 400)
  {
    chart.soundings.push_back({{x, 0}, 6.0});
  }
  const SurfaceBuild built = surfaceOf(chart, true);
  const Dcel dcel = buildDcel(built.tin.ct);
  std::vector<double> z;
  for (std::int64_t x = 400; x <= 3600; x += 10)
  {
    for (const std::int64_t offset : {-kHalf / 3, kHalf / 3})
    {
      const Point p{x, offset};
      const int face = locateFace(dcel, p, 0);
      REQUIRE(face >= 0);
      z.push_back(baryDepth(built.tin, face, p));
    }
  }
  const double mean = std::accumulate(z.begin(), z.end(), 0.0) / static_cast<double>(z.size());
  const double squares =
      std::accumulate(z.begin(), z.end(), 0.0, [mean](double sum, double v) { return sum + (v - mean) * (v - mean); });
  const double spread = std::sqrt(squares / static_cast<double>(z.size()));
  std::printf("    a third of the way to the wall: %.3f m, spread %.3f m\n", mean, spread);
  CHECK(spread < 0.15);
}

// #303: one channel in two pairs that meet at a corner of one wall. The wedge between their ends is of neither.
LL_TEST(channel_bed_goes_on_from_one_pair_of_a_channel_to_the_next)
{
  SparseChart chart = straightChannel();
  chart.soundings.push_back({{600, 0}, 6.0});
  chart.soundings.push_back({{3400, 0}, 6.0});
  const auto pairOf = [](std::int64_t lowFrom, std::int64_t lowTo, std::int64_t highFrom, std::int64_t highTo)
  {
    IsobathPair pair;
    pair.level = kWall;
    pair.channel = 0;
    for (std::int64_t x = lowFrom; x <= lowTo; x += 40)
    {
      pair.ring.push_back({x, -kHalf});
    }
    pair.farEnd = pair.ring.size();
    for (std::int64_t x = highTo; x >= highFrom; x -= 40)
    {
      pair.ring.push_back({x, kHalf});
    }
    return pair;
  };
  std::vector<IsobathPair> pairs = {pairOf(0, 1960, 0, 2000), pairOf(2080, kLength, 2000, kLength)};
  pairs[0].onward = {1};
  pairs[1].onward = {0};
  const std::vector<ChannelBed> beds = findChannelBeds(chart, buildMeshFromChart(chart).tin, pairs);
  std::set<std::int64_t> told;
  for (const ChannelBed &bed : beds)
  {
    for (std::size_t i = 0; i < bed.line.size(); ++i)
    {
      const std::int64_t x = bed.line[i].x;
      if (x >= 600 && x <= 3400)
      {
        CHECK(std::isfinite(bed.depth[i]) && std::abs(bed.depth[i] - 6.0) < 0.1);
        told.insert(x);
      }
    }
  }
  REQUIRE(told.size() > 2);
  std::int64_t widest = 0;
  for (auto it = std::next(told.begin()); it != told.end(); ++it)
  {
    widest = std::max(widest, *it - *std::prev(it));
  }
  std::printf("    widest gap in the bed: %lld\n", static_cast<long long>(widest));
  CHECK(*told.begin() < 700);
  CHECK(*told.rbegin() > 3300);
  CHECK(widest <= kHalf);
}

// #262: a free node beside the bed was held between the charted levels of the dam that the bed had cut.
LL_TEST(channel_bed_frees_the_nodes_beside_it_from_the_levels_of_the_dam)
{
  constexpr std::int64_t kWide = 300;
  SparseChart chart;
  for (const std::int64_t y : {kWide, -kWide})
  {
    chart.contours.push_back({kWall, lineSegments({{0, y}, {1000, y}, {2000, y}, {3000, y}, {4000, y}})});
    chart.soundings.push_back({{2000, 5 * y}, 1.0});
  }
  chart.contours.push_back({5.0, lineSegments({{6000, -100}, {6200, -100}, {6200, 100}, {6000, 100}, {6000, -100}})});
  chart.soundings.push_back({{1000, 0}, 12.0});
  chart.soundings.push_back({{3000, 0}, 12.0});
  const SurfaceBuild built = surfaceOf(chart, true);
  const std::vector<ChannelBed> beds = bedsOf(chart);
  std::set<std::pair<std::int64_t, std::int64_t>> onBed;
  for (const ChannelBed &bed : beds)
  {
    std::transform(bed.line.begin(), bed.line.end(), std::inserter(onBed, onBed.end()),
                   [](Point p) { return std::pair{p.x, p.y}; });
  }
  const std::vector<Point> &nodes = built.tin.ct.mesh.vertices;
  int beside = 0;
  for (std::size_t i = static_cast<std::size_t>(built.originalNodeCount); i < nodes.size(); ++i)
  {
    const bool near = nodes[i].x > 1200 && nodes[i].x < 2800 && std::abs(nodes[i].y) < kWide / 3;
    if (near && onBed.count({nodes[i].x, nodes[i].y}) == 0)
    {
      ++beside;
      CHECK(built.tin.depth[i] > 5.0);
    }
  }
  CHECK(beside > 0);
}

// #262: beside a deep sounding the spline overshot, and the bed was deeper than every sounding of the channel.
LL_TEST(channel_bed_is_no_deeper_than_the_soundings_next_to_it)
{
  SparseChart chart = channelWithBed(10.0);
  for (Sounding &s : chart.soundings)
  {
    s.depth += s.depth > kWall && s.pos.x > 1500 && s.pos.x < 2500 ? 4.0 : 0.0;
  }
  const TinField base = buildMeshFromChart(chart).tin;
  const TensionSurfaceParams params = SurfaceParams{}.tension;
  const TensionOdtCache cache =
      prepareTensionMesh(base, cdtInputFromChart(chart), chart, classifyChart(base, chart), params);
  const TensionSurfaceResult solved = solveTensionSurface(cache, base, chart, classifyChart(base, chart), params);
  CHECK(cache.input.wallNode.size() == cache.input.nodes.size());
  int onBed = 0;
  for (auto i = static_cast<std::size_t>(cache.fixedNodes); i < cache.bedMost.size(); ++i)
  {
    if (std::isfinite(cache.bedMost[i]))
    {
      ++onBed;
      CHECK(cache.bedMost[i] <= 14.0);
      CHECK(solved.tin.depth[i] <= cache.bedMost[i]);
    }
  }
  CHECK(onBed > 40);
}

// Two pools closed by 10 m isobaths, with 30 m in each; the 2 m channel goes on through the neck between them.
SparseChart poolsWithNeck()
{
  SparseChart chart = emptyChannel();
  for (const std::int64_t from : {400, 2400})
  {
    std::vector<Point> ring;
    for (std::int64_t x = from; x <= from + 1200; x += 40)
    {
      ring.push_back({x, middleAt(x) - kHalf / 2});
    }
    for (std::int64_t x = from + 1200; x >= from; x -= 40)
    {
      ring.push_back({x, middleAt(x) + kHalf / 2});
    }
    ring.push_back(ring.front());
    chart.contours.push_back({10.0, lineSegments(ring)});
    addSounding(chart, from + 600, 0, 30.0);
  }
  return chart;
}

double deepestInNeck(const SparseChart &chart)
{
  double out = 0.0;
  for (const ChannelBed &bed : bedsOf(chart))
  {
    for (std::size_t i = 0; i < bed.line.size(); ++i)
    {
      const bool neck = bed.line[i].x > 1640 && bed.line[i].x < 2360;
      out = neck && std::isfinite(bed.depth[i]) ? std::max(out, bed.depth[i]) : out;
    }
  }
  return out;
}

// #262: the bed carried 191 m from a pool behind an isobath through water that the lines hold between 100 and 150.
LL_TEST(channel_bed_between_two_isobaths_is_no_deeper_than_the_next_one)
{
  SparseChart chart = poolsWithNeck();
  const double neck = deepestInNeck(chart);
  CHECK(neck > 5.0);
  CHECK(neck <= 10.0);
  addSounding(chart, 2000, 0, 14.0); // only a sounding in that same water says more
  CHECK(deepestInNeck(chart) > 12.0);
  CHECK(deepestInNeck(chart) <= 14.0);
}

// The isobath of the first pool ends on both sides of a way 25 m wide, and the bed crosses the line beside that way.
SparseChart openPoolWithNeck()
{
  SparseChart chart = poolsWithNeck();
  std::vector<Point> line{{1600, -10}};
  for (std::int64_t x = 1600; x >= 400; x -= 40)
  {
    line.push_back({x, middleAt(x) - kHalf / 2});
  }
  for (std::int64_t x = 400; x <= 1600; x += 40)
  {
    line.push_back({x, middleAt(x) + kHalf / 2});
  }
  chart.contours[2].segments = lineSegments(line);
  return chart;
}

// Review of #267: the limit took any isobath that the bed crosses for a closed one.
LL_TEST(channel_bed_goes_round_the_end_of_an_isobath) { CHECK(deepestInNeck(openPoolWithNeck()) > 20.0); }

// The way out at the far end of the pool does not lie between its sounding and the neck.
LL_TEST(channel_bed_finds_no_way_through_a_gap_somewhere_else)
{
  SparseChart chart = poolsWithNeck();
  std::vector<Point> line{{400, -5 + middleAt(400)}};
  for (std::int64_t x = 400; x <= 1600; x += 40)
  {
    line.push_back({x, middleAt(x) - kHalf / 2});
  }
  for (std::int64_t x = 1600; x >= 400; x -= 40)
  {
    line.push_back({x, middleAt(x) + kHalf / 2});
  }
  chart.contours[2].segments = lineSegments(line);
  const double neck = deepestInNeck(chart);
  CHECK(neck > 5.0);
  CHECK(neck <= 10.0);
}

// The same line drawn up to the wall of the channel but not joined to it, as at a steep bank: no way round.
LL_TEST(channel_bed_finds_no_way_where_the_isobath_stops_at_the_wall)
{
  SparseChart chart = poolsWithNeck();
  std::vector<Point> line{{1600, middleAt(1600) - kHalf + 4}};
  for (std::int64_t x = 400; x <= 1600; x += 40)
  {
    line.push_back({x, middleAt(x) + kHalf / 2});
  }
  line.front() = {400, middleAt(400) - kHalf + 4};
  line.push_back({1600, middleAt(1600) - kHalf + 4});
  chart.contours[2].segments = lineSegments(line);
  const double neck = deepestInNeck(chart);
  CHECK(neck > 5.0);
  CHECK(neck <= 10.0);
}

// Second review: a vertex shared with a shallower line has the depth of that line, and the 10 m line was taken for one
// of 2 m. Here it runs from wall to wall, in one piece and in two.
LL_TEST(channel_bed_stops_at_an_isobath_that_ends_on_the_walls)
{
  const Point left{1600, middleAt(1600) - kHalf};
  const Point right{1600, middleAt(1600) + kHalf};
  for (const std::vector<Point> &line : {std::vector<Point>{left, right}, {left, {1600, middleAt(1600)}, right}})
  {
    SparseChart chart = poolsWithNeck();
    chart.contours[2].segments = lineSegments(line);
    CHECK(deepestInNeck(chart) > 5.0);
    CHECK(deepestInNeck(chart) <= 10.0);
  }
}

// An island of 2 m that shares its shore with both ends of the isobath shuts the way between them.
LL_TEST(channel_bed_finds_no_way_past_an_island_in_the_gap)
{
  SparseChart chart = openPoolWithNeck();
  CHECK(deepestInNeck(chart) > 20.0);
  const Point high{1600, middleAt(1600) + kHalf / 2};
  chart.contours.push_back({kWall, lineSegments({{1600, -10}, {1590, 2}, high, {1610, 2}, {1600, -10}})});
  CHECK(deepestInNeck(chart) > 5.0);
  CHECK(deepestInNeck(chart) <= 10.0);
}

// The same on the finished surface, for the bed and for the free nodes beside it.
LL_TEST(channel_bed_does_not_deepen_the_water_between_two_isobaths)
{
  const SurfaceBuild built = surfaceOf(poolsWithNeck(), true);
  const std::vector<Point> &nodes = built.tin.ct.mesh.vertices;
  int seen = 0;
  for (std::size_t i = static_cast<std::size_t>(built.originalNodeCount); i < nodes.size(); ++i)
  {
    if (nodes[i].x > 1640 && nodes[i].x < 2360 && std::abs(nodes[i].y - middleAt(nodes[i].x)) < kHalf)
    {
      ++seen;
      CHECK(built.tin.depth[i] <= 10.05); // 0.05 m is what the limiter of extrema leaves
    }
  }
  CHECK(seen > 20);
}

// Between 10 m at one end and 30 m at the other the bed goes down evenly and does not hold the deeper one.
LL_TEST(channel_bed_between_two_soundings_goes_down_evenly)
{
  SparseChart chart = emptyChannel();
  addSounding(chart, 200, 0, 10.0);
  addSounding(chart, 3800, 0, 30.0);
  int told = 0;
  for (const ChannelBed &bed : bedsOf(chart))
  {
    for (std::size_t i = 0; i < bed.line.size(); ++i)
    {
      const double share = (static_cast<double>(bed.line[i].x) - 200.0) / 3600.0;
      if (std::isfinite(bed.depth[i]) && share > 0.0 && share < 1.0)
      {
        ++told;
        CHECK(std::abs(bed.depth[i] - (10.0 + 20.0 * share)) < 1.5);
      }
    }
  }
  CHECK(told > 20);
}

// #262: a bed turns the edges of the water beside it too, and a node there took the depth of a new dam.
LL_TEST(channel_bed_opens_a_dam_and_builds_none)
{
  constexpr std::int64_t kWide = 300;
  SparseChart chart;
  for (const std::int64_t y : {kWide, -kWide})
  {
    chart.contours.push_back({kWall, lineSegments({{0, y}, {1000, y}, {2000, y}, {3000, y}, {4000, y}})});
    chart.soundings.push_back({{2000, 5 * y}, 1.0});
  }
  chart.contours.push_back({5.0, lineSegments({{6000, -100}, {6200, -100}, {6200, 100}, {6000, 100}, {6000, -100}})});
  chart.soundings.push_back({{200, 150}, 10.0});
  chart.soundings.push_back({{3200, 50}, 10.0});
  const TinField base = buildMeshFromChart(chart).tin;
  TensionSurfaceParams params = SurfaceParams{}.tension;
  const TensionOdtCache with =
      prepareTensionMesh(base, cdtInputFromChart(chart), chart, classifyChart(base, chart), params);
  params.channelBeds = false;
  const TensionOdtCache without =
      prepareTensionMesh(base, cdtInputFromChart(chart), chart, classifyChart(base, chart), params);
  REQUIRE(with.input.nodes.size() > without.input.nodes.size());
  // By place and not by number: a bed takes away a vertex that stands in its way, and the numbers after it shift.
  std::map<std::pair<std::int64_t, std::int64_t>, double> before;
  for (std::size_t i = 0; i < without.input.nodes.size(); ++i)
  {
    before[{without.input.nodes[i].x, without.input.nodes[i].y}] = without.input.depth[i];
  }
  const Dcel dcel = buildDcel(base.ct);
  int opened = 0; // deeper than the triangles of the chart by more than a metre
  std::size_t met = 0;
  for (std::size_t i = 0; i < with.input.nodes.size(); ++i)
  {
    const int face = locateFace(dcel, with.input.nodes[i], 0);
    opened += face >= 0 && with.input.depth[i] > baryDepth(base, face, with.input.nodes[i]) + 1.0 ? 1 : 0;
    const auto was = before.find({with.input.nodes[i].x, with.input.nodes[i].y});
    if (was == before.end())
    {
      continue;
    }
    ++met;
    CHECK(std::isfinite(with.bedTarget[i]) || with.input.depth[i] >= was->second);
  }
  CHECK(2 * met > without.input.nodes.size());
  CHECK(opened > 0);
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

// The middle of this channel passes exactly through the midpoints of the edges that dam it.
LL_TEST(channel_bed_cuts_an_edge_that_it_only_touches)
{
  const SparseChart empty = straightChannel();
  SparseChart measured = empty;
  for (std::int64_t x = 200; x < kLength; x += 400)
  {
    measured.soundings.push_back({{x, 7}, 6.0});
  }
  const TinField base = buildMeshFromChart(measured).tin;
  std::size_t dams = 0;
  std::set<std::int64_t> reached;
  for (const ChannelBed &bed : findChannelBeds(measured, base, findIsobathPairs(measured)))
  {
    std::transform(bed.line.begin(), bed.line.end(), std::inserter(reached, reached.end()),
                   [](Point p) { return p.x / 40; });
  }
  for (const Triangle &t : base.ct.mesh.triangles)
  {
    for (const auto &[a, b] : {std::pair{t.a, t.b}, std::pair{t.b, t.c}, std::pair{t.c, t.a}})
    {
      const Point p = base.ct.mesh.vertices[a];
      const Point q = base.ct.mesh.vertices[b];
      if (p.y == kHalf && q.y == -kHalf && p.x > 80 && p.x < kLength - 80)
      {
        ++dams;
        const std::int64_t at = (p.x + q.x) / 2 / 40;
        CHECK(reached.count(at) + reached.count(at - 1) + reached.count(at + 1) > 0);
      }
    }
  }
  CHECK(dams > 20);
}

LL_TEST(channel_bed_does_not_climb_an_island)
{
  const SparseChart plain = straightChannel();
  SparseChart measured = plain;
  measured.soundings.push_back({{1000, 7}, 6.0});
  SparseChart chart = plain;
  chart.contours.push_back({0.0, lineSegments(box(1800, 2200, -30, 30))});
  const std::vector<ChannelBed> beds =
      findChannelBeds(chart, buildMeshFromChart(chart).tin, findIsobathPairs(measured));
  const ChannelBed bed = joined(beds);
  CHECK(bed.line.size() > 40);
  CHECK(std::none_of(bed.line.begin(), bed.line.end(),
                     [](Point p) { return p.x > 1800 && p.x < 2200 && std::abs(p.y) < 30; }));
}

LL_TEST(channel_bed_stops_where_soundings_are_shallower_than_its_walls)
{
  const SparseChart plain = straightChannel();
  SparseChart measured = plain;
  measured.soundings.push_back({{1000, 7}, 6.0});
  SparseChart chart = measured;
  for (std::int64_t x = 1960; x <= 2440; x += 160)
  {
    chart.soundings.push_back({{x, 7}, 1.5}); // no 2 m isobath is drawn across: the chart is sparse
  }
  const ChannelBed bed = joined(findChannelBeds(chart, buildMeshFromChart(chart).tin, findIsobathPairs(measured)));
  CHECK(!bed.line.empty());
  CHECK(std::none_of(bed.line.begin(), bed.line.end(), [](Point p) { return p.x > 2000 && p.x < 2400; }));
}

LL_TEST(channel_bed_is_not_below_the_soundings_on_either_side)
{
  SparseChart chart = straightChannel();
  for (std::int64_t x = 200; x < kLength; x += 400)
  {
    chart.soundings.push_back({{x, x % 800 == 200 ? 40 : -40}, x < 1500 ? 30.0 : 4.0}); // off the middle
  }
  const ChannelBed bed = joined(bedsOf(chart));
  REQUIRE(!bed.line.empty());
  std::size_t told = 0;
  for (std::size_t i = 0; i < bed.line.size(); ++i)
  {
    const bool shallow = bed.line[i].x > 1900 && std::isfinite(bed.depth[i]);
    CHECK(!shallow || bed.depth[i] <= 4.0);
    told += shallow ? 1 : 0;
  }
  CHECK(told > 10);
}

// The 5 m channel hugs one wall, as in a bend. The bed follows it and is laid once.
LL_TEST(channel_bed_follows_the_deeper_channel_inside)
{
  SparseChart chart = straightChannel();
  std::vector<Point> inner;
  for (std::int64_t x = 1000; x <= 3000; x += 40)
  {
    inner.push_back({x, -11});
  }
  for (std::int64_t x = 3000; x >= 1000; x -= 40)
  {
    inner.push_back({x, 45});
  }
  inner.push_back(inner.front());
  chart.contours.push_back({5.0, lineSegments(inner)});
  for (std::int64_t x = 200; x < kLength; x += 400)
  {
    chart.soundings.push_back({{x, 24}, x > 1000 && x < 3000 ? 7.0 : 4.0});
  }
  const ChannelBed bed = joined(bedsOf(chart));
  REQUIRE(!bed.line.empty());
  std::size_t inside = 0;
  for (std::size_t i = 0; i < bed.line.size(); ++i)
  {
    if (bed.line[i].x > 1100 && bed.line[i].x < 2900)
    {
      CHECK(std::abs(bed.line[i].y - 17) < 9); // the middle of the walls is at 0
      ++inside;
    }
  }
  CHECK(inside > 20);
}

LL_TEST(channel_bed_has_no_edge_longer_than_a_quarter_of_the_width)
{
  const SparseChart chart = straightChannel(400);
  SparseChart measured = chart;
  measured.soundings.push_back({{1000, 7}, 6.0});
  const std::vector<ChannelBed> beds =
      findChannelBeds(chart, buildMeshFromChart(chart).tin, findIsobathPairs(measured));
  CHECK(!beds.empty());
  for (const ChannelBed &bed : beds)
  {
    for (std::size_t i = 0; i + 1 < bed.line.size(); ++i)
    {
      CHECK(dist(bed.line[i], bed.line[i + 1]) <= 0.25 * 2.0 * kHalf + 1.0);
    }
  }
}

// Past the tip of the inner 5 m line the triangles run down from a sounding of 3 m: the chart has the slope already.
LL_TEST(channel_bed_does_not_bend_a_slope_the_chart_has)
{
  SparseChart chart = straightChannel();
  chart.contours.push_back({5.0, lineSegments(box(1000, 2000, -30, 30))});
  chart.soundings.push_back({{2060, 0}, 3.0});
  chart.soundings.push_back({{1500, 3}, 9.0});
  const TinField base = buildMeshFromChart(chart).tin; // `faces` keeps a reference
  ChartedFaces faces(base, SparseChart{});
  CHECK(std::isinf(faces.limitAt({2030, 0}, kWall)) && faces.limitAt({2030, 0}, kWall) < 0.0);
  CHECK(std::isnan(faces.limitAt({1500, 0}, kWall)));
  CHECK(faces.limitAt({500, 0}, kWall) > 1e9);
  CHECK(faces.shotAcross({500, 0}, {600, 0}, kWall) == ChartedFaces::Shot::Walls);
}

namespace
{

// A square of four charted nodes with one charted line 0-1 across, and one free node at 4.
TensionOdtCache squareWithLine(Point free)
{
  TensionOdtCache cache;
  cache.input.nodes = {{0, 50}, {100, 50}, {50, 0}, {50, 100}, free};
  cache.input.depth = {5.0, 5.0, 1.0, 1.0, 2.0};
  cache.input.constraints = {{0, 1, false}};
  cache.originalNodes = 4;
  cache.fixedNodes = 4;
  cache.freeNodes = 1;
  return cache;
}

} // namespace

LL_TEST(channel_bed_edges_are_forgotten_and_split_lines_of_the_chart_are_not)
{
  TensionOdtCache cache = squareWithLine({50, 50}); // on the charted line: the triangulation splits it
  insertChannelBeds({{{{50, 50}, {50, 80}}, {8.0, 8.0}, {5.0, 5.0}}}, cache);
  cache.ct = delaunayConstrained(cache.input.nodes, cache.input.constraints);
  CHECK(cache.ct.constrained.size() == 3);
  forgetBedEdges(cache);
  CHECK(cache.input.constraints.size() == 1);
  REQUIRE(cache.ct.constrained.size() == 2);
  for (const ConstraintSegment &c : cache.ct.constrained)
  {
    CHECK(cache.input.nodes[c.u].y == 50 && cache.input.nodes[c.v].y == 50);
  }
}

LL_TEST(channel_bed_along_a_quay_leaves_it_a_quay)
{
  for (const std::vector<Point> &line :
       {std::vector<Point>{{0, 50}, {100, 50}}, std::vector<Point>{{20, 50}, {70, 50}}})
  {
    TensionOdtCache cache = squareWithLine({50, 60});
    cache.input.constraints[0].wall = true;
    insertChannelBeds({{line, {8.0, 8.0}, {5.0, 5.0}}}, cache);
    cache.ct = delaunayConstrained(cache.input.nodes, cache.input.constraints);
    forgetBedEdges(cache);
    std::set<std::pair<int, int>> edges;
    for (const ConstraintSegment &c : cache.ct.constrained)
    {
      CHECK(c.wall);
      CHECK(edges.insert(std::minmax(c.u, c.v)).second);
    }
    CHECK(edges.size() == (line[0].x == 0 ? 1U : 3U));
  }
}

LL_TEST(channel_bed_joins_two_soundings_and_keeps_the_target_of_a_free_node)
{
  TensionOdtCache cache = squareWithLine({50, 60});
  cache.input.constraints.clear();
  insertChannelBeds({{{{50, 0}, {50, 60}}, {7.0, 8.0}, {9.0, 9.0}, {1.0, 2.0}},
                     {{{50, 0}, {0, 50}}, {7.0, 7.0}, {9.0, 9.0}, {1.0, 5.0}}},
                    cache);
  CHECK(cache.input.constraints.size() == 2); // the second one between two charted nodes
  CHECK(cache.bedTarget[4] == 8.0);
  CHECK(std::isnan(cache.bedTarget[2]));
  CHECK(cache.input.depth[2] == 1.0);
}

LL_TEST(channel_bed_does_not_read_the_support_points_of_the_frame)
{
  const SparseChart plain = channelWithBed(6.0);
  SparseChart chart = plain;
  chart.soundings.push_back({{2000, middleAt(2000) + 9}, 40.0, SoundingRole::NeatlineSupport});
  CHECK(deepestOnBed(joined(bedsOf(chart))) < 6.05);
  chart.soundings.back().role = SoundingRole::Cartographic;
  CHECK(deepestOnBed(joined(bedsOf(chart))) > 7.0);
}

LL_TEST(channel_bed_limit_on_an_edge_does_not_depend_on_the_last_question)
{
  TinField base;
  base.ct =
      delaunayConstrained({{0, 0}, {100, 0}, {100, 100}, {0, 100}}, {{0, 2, false}, {0, 1, false}, {2, 3, false}});
  base.depth = {10.0, 10.0, 10.0, 20.0}; // the face at (100, 0) knows no line deeper than 10 m, the other one does
  ChartedFaces faces(base, SparseChart{});
  static_cast<void>(faces.limitAt({80, 10}, 10.0)); // leaves the search in the lower face
  const double fromBelow = faces.limitAt({50, 50}, 10.0);
  static_cast<void>(faces.limitAt({10, 80}, 10.0)); // and in the upper one
  CHECK(fromBelow == 20.0);
  CHECK(faces.limitAt({50, 50}, 10.0) == 20.0);
}

LL_TEST(channel_bed_ignores_a_sounding_on_a_wall)
{
  SparseChart chart = straightChannel();
  chart.soundings.push_back({{1000, 7}, 6.0});
  chart.soundings.push_back({{1010, kHalf}, 25.0});
  CHECK(deepestOnBed(joined(bedsOf(chart))) < 6.5);
}
