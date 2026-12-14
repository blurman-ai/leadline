#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <vector>

#include "chart.h"
#include "contour_extract.h"
#include "geomorph/contour_graph.h"
#include "seabed.h"
#include "seabed_sampling.h"
#include "stage4.h"
#include "test_harness.h"

using namespace leadline;

namespace
{

// One contour level made of loose segments (marching-squares style, unordered).
Contour level(double lv, std::vector<Segment> segs) { return Contour{lv, std::move(segs)}; }

} // namespace

// The ladder is the sorted set of levels; neighbours are the adjacent rungs — this is the
// chart-given adjacency, no geometry. Ends of the ladder have a single neighbour.
LL_TEST(contour_graph_level_ladder_and_neighbors)
{
  SparseChart chart;
  const Point a{0, 0};
  const Point b{100, 0};
  // Levels arrive unsorted; each a trivial one-segment open arc so a line exists at that level.
  chart.contours = {level(20.0, {Segment{a, b}}), level(5.0, {Segment{a, b}}), level(15.0, {Segment{a, b}}),
                    level(10.0, {Segment{a, b}})};
  const ContourGraph g = buildContourGraph(chart);

  REQUIRE(g.levels.size() == 4);
  CHECK(g.levels[0] == 5.0 && g.levels[1] == 10.0 && g.levels[2] == 15.0 && g.levels[3] == 20.0);

  const std::vector<double> mid = neighborLevels(g, 10.0);
  REQUIRE(mid.size() == 2);
  CHECK(mid[0] == 5.0 && mid[1] == 15.0);                      // 10 borders 5 and 15
  CHECK(neighborLevels(g, 5.0) == std::vector<double>{10.0});  // shallowest: only deeper neighbour
  CHECK(neighborLevels(g, 20.0) == std::vector<double>{15.0}); // deepest: only shallower neighbour
  CHECK(neighborLevels(g, 12.0).empty());                      // not a rung
}

// An open arc (endpoints do not meet) is a first-class node, ordered and marked open.
LL_TEST(contour_graph_open_line_node)
{
  SparseChart chart;
  chart.contours = {level(10.0, {Segment{Point{0, 0}, Point{100, 0}}, Segment{Point{100, 0}, Point{200, 50}}})};
  const ContourGraph g = buildContourGraph(chart);
  REQUIRE(g.lines.size() == 1);
  CHECK(!g.lines[0].closed);
  CHECK(g.lines[0].level == 10.0);
  REQUIRE(g.lines[0].pts.size() == 3);
  CHECK((g.lines[0].pts.front() == Point{0, 0}));
  CHECK((g.lines[0].pts.back() == Point{200, 50}));
}

// A closed square is one ring node; the duplicated stitch endpoint is dropped (front != back).
LL_TEST(contour_graph_closed_ring_node)
{
  SparseChart chart;
  const Point a{0, 0}, b{1000, 0}, c{1000, 1000}, d{0, 1000};
  chart.contours = {level(12.0, {Segment{a, b}, Segment{b, c}, Segment{c, d}, Segment{d, a}})};
  const ContourGraph g = buildContourGraph(chart);
  REQUIRE(g.lines.size() == 1);
  CHECK(g.lines[0].closed);
  CHECK(g.lines[0].pts.size() == 4);
  CHECK(g.lines[0].pts.front() != g.lines[0].pts.back());
}

// Same chart → byte-identical graph (levels, node count, each node's level/closed/points).
LL_TEST(contour_graph_determinism)
{
  const GridSpec spec{101, 101, 0.0, 0.0, 10.0, 10.0};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  const Stage4Mesh mesh = buildStage4Mesh(truth);
  const ContourGraph g1 = buildContourGraph(mesh.chart);
  const ContourGraph g2 = buildContourGraph(mesh.chart);
  REQUIRE(g1.levels == g2.levels);
  REQUIRE(g1.lines.size() == g2.lines.size());
  for (std::size_t i = 0; i < g1.lines.size(); ++i)
  {
    CHECK(g1.lines[i].level == g2.lines[i].level);
    CHECK(g1.lines[i].closed == g2.lines[i].closed);
    CHECK(g1.lines[i].pts == g2.lines[i].pts);
  }
}

// Real synthetic seabed: the ladder is non-trivial and contours are MOSTLY OPEN (they cross the
// sheet) — the measured finding that closed-ring nesting was the wrong foundation for this layer.
LL_TEST(contour_graph_on_seabed_mostly_open)
{
  const GridSpec spec{101, 101, 0.0, 0.0, 10.0, 10.0};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  const Stage4Mesh mesh = buildStage4Mesh(truth);
  const ContourGraph g = buildContourGraph(mesh.chart);
  REQUIRE(g.levels.size() >= 2);
  int open = 0, closed = 0;
  for (const ContourLine &l : g.lines)
  {
    (l.closed ? closed : open)++;
  }
  std::fprintf(stderr, "  contour-graph on seabed: levels=%zu lines=%zu open=%d closed=%d\n", g.levels.size(),
               g.lines.size(), open, closed);
  CHECK(open > 0);
  CHECK(open > closed); // open contours dominate — the ladder, not nesting, is the adjacency
}
