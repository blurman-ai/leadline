#include <algorithm>
#include <array>
#include <fstream>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart_reader.h"
#include "point.h"
#include "predicates.h"
#include "test_harness.h"

#ifndef LEADLINE_FIXTURES_DIR
#define LEADLINE_FIXTURES_DIR "tests/fixtures"
#endif

using leadline::CdtInput;
using leadline::cdtInputFromChart;
using leadline::ConstrainedTriangulation;
using leadline::ConstraintSegment;
using leadline::delaunay;
using leadline::delaunayConstrained;
using leadline::inCircle;
using leadline::IncrementalDelaunay;
using leadline::orient2d;
using leadline::Point;
using leadline::readChart;
using leadline::SparseChart;
using leadline::Triangle;
using leadline::Triangulation;

namespace
{

bool ccw(const Triangulation &t, const Triangle &tr)
{
  return orient2d(t.vertices[tr.a], t.vertices[tr.b], t.vertices[tr.c]) > 0;
}

// Strong Delaunay invariant: no vertex strictly inside circumcircle of any triangle.
bool isDelaunay(const Triangulation &t)
{
  for (const Triangle &tr : t.triangles)
  {
    for (int p = 0; p < static_cast<int>(t.vertices.size()); ++p)
    {
      if (p == tr.a || p == tr.b || p == tr.c)
      {
        continue;
      }
      if (inCircle(t.vertices[tr.a], t.vertices[tr.b], t.vertices[tr.c], t.vertices[p]) > 0)
      {
        return false; // strictly inside → not Delaunay
      }
    }
  }
  return true;
}

std::vector<Point> grid4x4()
{
  std::vector<Point> pts;
  for (int j = 0; j < 4; ++j)
  {
    for (int i = 0; i < 4; ++i)
    {
      pts.push_back(Point{i * 100, j * 100});
    }
  }
  return pts;
}

// Canonical triangle set: each as sorted triple of vertex COORDINATES
// (not indices) so comparison independent of insertion/numbering order.
std::set<std::tuple<long, long, long, long, long, long>> triCoordSet(const Triangulation &t)
{
  std::set<std::tuple<long, long, long, long, long, long>> out;
  for (const Triangle &tr : t.triangles)
  {
    std::array<std::pair<long, long>, 3> p = {{{t.vertices[tr.a].x, t.vertices[tr.a].y},
                                               {t.vertices[tr.b].x, t.vertices[tr.b].y},
                                               {t.vertices[tr.c].x, t.vertices[tr.c].y}}};
    std::sort(p.begin(), p.end());
    out.insert(std::make_tuple(p[0].first, p[0].second, p[1].first, p[1].second, p[2].first, p[2].second));
  }
  return out;
}

std::set<std::pair<long, long>> vertCoordSet(const Triangulation &t)
{
  std::set<std::pair<long, long>> out;
  for (const Point &v : t.vertices)
  {
    out.insert({v.x, v.y});
  }
  return out;
}

struct ScaffoldFixture
{
  std::vector<Point> nodes;
  std::vector<ConstraintSegment> constraints;
};

ScaffoldFixture readScaffoldFixture(const char *path)
{
  std::ifstream in(path);
  ScaffoldFixture out;
  std::string line;
  std::string section;
  int remaining = 0;
  while (std::getline(in, line))
  {
    if (line.empty() || line[0] == '#')
    {
      continue;
    }
    std::istringstream ls(line);
    if (remaining == 0)
    {
      ls >> section >> remaining;
      continue;
    }
    if (section == "POINTS")
    {
      std::int64_t x = 0;
      std::int64_t y = 0;
      ls >> x >> y;
      out.nodes.push_back(Point{x, y});
    }
    else
    {
      int u = 0;
      int v = 0;
      int wall = 0;
      ls >> u >> v >> wall;
      out.constraints.push_back(ConstraintSegment{u, v, wall != 0});
    }
    --remaining;
  }
  return out;
}

} // namespace

bool meshHasEdge(const Triangulation &t, int u, int v)
{
  for (const Triangle &tr : t.triangles)
  {
    const bool hu = (tr.a == u || tr.b == u || tr.c == u);
    const bool hv = (tr.a == v || tr.b == v || tr.c == v);
    if (hu && hv)
    {
      return true;
    }
  }
  return false;
}

// Each specified constraint present as edge of output TIN (constraint-preservation invariant).
bool allConstraintsArePresent(const ConstrainedTriangulation &ct)
{
  for (const ConstraintSegment &c : ct.constrained)
  {
    if (!meshHasEdge(ct.mesh, c.u, c.v))
    {
      return false;
    }
  }
  return true;
}

LL_TEST(delaunay_too_few_points) { CHECK(delaunay({{0, 0}, {1, 1}}).triangles.empty()); }

// Constraint already a Delaunay edge marked without mesh change.
LL_TEST(constrained_marks_existing_edge)
{
  const std::vector<Point> pts = {{0, 0}, {100, 0}, {50, 80}};
  const ConstrainedTriangulation ct = delaunayConstrained(pts, {{0, 1, false}});
  REQUIRE(ct.mesh.triangles.size() == 1); // one triangle — all three edges present
  REQUIRE(ct.constrained.size() == 1);
  CHECK(allConstraintsArePresent(ct));
}

// Constraint (0,1) crossing original diagonal (2,3): requires insertion (Anglada).
// For this configuration Delaunay picks short vertical (2,3) — long (0,1) must be inserted.
LL_TEST(constrained_inserts_crossing_edge)
{
  const std::vector<Point> pts = {{0, 0}, {100, 0}, {50, 5}, {50, -5}};
  const Triangulation plain = delaunay(pts);
  REQUIRE(meshHasEdge(plain, 2, 3));  // original diagonal — short vertical (2,3)
  REQUIRE(!meshHasEdge(plain, 0, 1)); // (0,1) absent → really needs insertion
  const ConstrainedTriangulation ct = delaunayConstrained(pts, {{0, 1, false}});
  REQUIRE(ct.mesh.vertices.size() == 4); // originals untouched
  REQUIRE(ct.constrained.size() == 1);
  CHECK(allConstraintsArePresent(ct)); // (0,1) now edge
  CHECK(ct.mesh.triangles.size() == 2);
  for (const Triangle &tr : ct.mesh.triangles)
  {
    CHECK(ccw(ct.mesh, tr));
  }
}

// Constraint (0,1) passes through existing vertex 2 → splits into (0,2)+(2,1).
LL_TEST(constrained_splits_at_collinear_vertex)
{
  const std::vector<Point> pts = {{0, 0}, {100, 100}, {50, 50}, {100, 0}, {0, 100}};
  const ConstrainedTriangulation ct = delaunayConstrained(pts, {{0, 1, false}});
  REQUIRE(ct.constrained.size() == 2); // split at collinear vertex
  CHECK(allConstraintsArePresent(ct));
  for (const ConstraintSegment &c : ct.constrained)
  {
    CHECK((c.u == 2 || c.v == 2)); // both halves rest on vertex 2
  }
}

// Two crossing constraints → explicit rejection (not silent snapping; v1 single chart).
LL_TEST(constrained_rejects_crossing_constraints)
{
  const std::vector<Point> pts = {{0, 0}, {100, 0}, {50, 5}, {50, -5}};
  bool threw = false;
  try
  {
    delaunayConstrained(pts, {{0, 1, false}, {2, 3, false}}); // (0,1) and (2,3) geometrically cross
  }
  catch (const std::exception &)
  {
    threw = true;
  }
  CHECK(threw);
}

// The refusal names both segments, also behind a vertex that splits the constraint and in a larger mesh.
LL_TEST(constrained_crossing_behind_a_split_is_named)
{
  const std::vector<Point> pts = {{0, 0}, {300, 0}, {100, 0}, {200, 40}, {200, -40}, {50, 30}, {150, -35}, {260, 25}};
  std::string message;
  try
  {
    delaunayConstrained(pts, {{3, 4, true}, {0, 1, false}});
  }
  catch (const std::exception &e)
  {
    message = e.what();
  }
  CHECK(message.find("crossing constraints") != std::string::npos);
  CHECK(message.find("wall v3(200,40)-v4(200,-40)") != std::string::npos);
}

LL_TEST(delaunay_general_position_is_valid)
{
  const std::vector<Point> pts = {{0, 0}, {100, 5}, {50, 90}, {30, 40}, {80, 60}, {10, 70}, {60, 20}, {20, 15}};
  const Triangulation t = delaunay(pts);
  REQUIRE(!t.triangles.empty());
  REQUIRE(t.vertices.size() == pts.size()); // super-vertices removed
  for (const Triangle &tr : t.triangles)
  {
    CHECK(ccw(t, tr));
  }
  CHECK(isDelaunay(t));
}

// Regular grid — cocircular stress (many points on common circles).
LL_TEST(delaunay_regular_grid_is_robust)
{
  const Triangulation t = delaunay(grid4x4());
  REQUIRE(t.vertices.size() == 16); // no point lost
  REQUIRE(!t.triangles.empty());
  for (const Triangle &tr : t.triangles)
  {
    CHECK(ccw(t, tr));
  }
  CHECK(isDelaunay(t));
}

// Determinism (project goal): one input+constraints → identical TIN (no RNG/hash-order).
LL_TEST(constrained_is_deterministic)
{
  const std::vector<Point> pts = {{0, 0}, {100, 0}, {50, 5}, {50, -5}};
  const std::vector<ConstraintSegment> cons = {{0, 1, true}}; // requires insertion (crosses (2,3))
  const ConstrainedTriangulation a = delaunayConstrained(pts, cons);
  const ConstrainedTriangulation b = delaunayConstrained(pts, cons);
  REQUIRE(a.mesh.triangles.size() == b.mesh.triangles.size());
  for (std::size_t i = 0; i < a.mesh.triangles.size(); ++i)
  {
    CHECK(a.mesh.triangles[i].a == b.mesh.triangles[i].a);
    CHECK(a.mesh.triangles[i].b == b.mesh.triangles[i].b);
    CHECK(a.mesh.triangles[i].c == b.mesh.triangles[i].c);
  }
}

// 078: incrementally insert K points == build from scratch with same seed+K points.
// Comparison by COORDINATE sets (vertices and triangles), order irrelevant.
LL_TEST(incremental_set_identical_to_scratch_general)
{
  const std::vector<Point> seed = {{0, 0}, {1000, 0}, {1000, 1000}, {0, 1000}, {500, 500}};
  const std::vector<Point> extra = {{250, 300}, {700, 200}, {300, 750}, {620, 640}, {480, 180}};

  IncrementalDelaunay inc(seed);
  for (const Point &p : extra)
  {
    inc.insertVertex(p);
  }
  const Triangulation got = inc.snapshot();

  std::vector<Point> all = seed;
  all.insert(all.end(), extra.begin(), extra.end());
  const Triangulation scratch = delaunay(all);

  CHECK(vertCoordSet(got) == vertCoordSet(scratch));
  CHECK(triCoordSet(got) == triCoordSet(scratch));
  CHECK(got.triangles.size() == scratch.triangles.size());
}

// Snapshot of incremental mesh satisfies strong Delaunay invariant (empty circumcircles).
LL_TEST(incremental_snapshot_is_delaunay)
{
  const std::vector<Point> seed = {{0, 0}, {900, 0}, {900, 900}, {0, 900}};
  IncrementalDelaunay inc(seed);
  for (const Point &p : {Point{100, 200}, Point{640, 110}, Point{500, 700}, Point{200, 640}, Point{450, 450}})
  {
    inc.insertVertex(p);
  }
  CHECK(isDelaunay(inc.snapshot()));
}

// Determinism: two independent incremental runs → identical sets (byte-for-byte logic).
LL_TEST(incremental_is_deterministic)
{
  const std::vector<Point> seed = {{0, 0}, {1000, 0}, {1000, 1000}, {0, 1000}};
  const std::vector<Point> extra = {{300, 200}, {700, 650}, {450, 480}, {220, 770}};
  auto run = [&]()
  {
    IncrementalDelaunay inc(seed);
    for (const Point &p : extra)
    {
      inc.insertVertex(p);
    }
    return triCoordSet(inc.snapshot());
  };
  CHECK(run() == run());
}

// 078, real data: set-identical on nodes of real ENC chart (subset US5NY1CM).
// Nodes split 70/30; 30% inserted incrementally into mesh built on 70%. Result must
// match coordinate sets of vertices and triangles with full rebuild on all nodes.
LL_TEST(incremental_set_identical_on_real_enc_subset)
{
  const SparseChart chart = readChart(LEADLINE_FIXTURES_DIR "/real/enc_us5ny1cm_sub.chart");
  const CdtInput in = cdtInputFromChart(chart);
  REQUIRE(in.nodes.size() > 50);
  const std::size_t cut = in.nodes.size() * 7 / 10;

  IncrementalDelaunay inc(std::vector<Point>(in.nodes.begin(), in.nodes.begin() + static_cast<long>(cut)));
  for (std::size_t i = cut; i < in.nodes.size(); ++i)
  {
    inc.insertVertex(in.nodes[i]);
  }
  const Triangulation got = inc.snapshot();
  const Triangulation scratch = delaunay(in.nodes);

  CHECK(vertCoordSet(got) == vertCoordSet(scratch));
  CHECK(triCoordSet(got) == triCoordSet(scratch));
  CHECK(got.triangles.size() == scratch.triangles.size());
}

// #141 regression: on the soundings-free v2 scaffold the first super-triangle left holes near the
// lower hull rim, so the strip walk for contour segment 9->10 had no valid entry and diverged. The
// first attempt still uses the historical mesh (valid-walk outputs stay byte-identical); the walk
// failure itself is the exact trigger for rebuilding on a larger exact super-triangle.
LL_TEST(cdt_v2_scaffold_strip_entry_regression)
{
  const ScaffoldFixture fixture = readScaffoldFixture(LEADLINE_FIXTURES_DIR "/synthetic/cdt_v2_scaffold_nodes.txt");
  REQUIRE(fixture.nodes.size() == 102);
  REQUIRE(fixture.constraints.size() == 1);
  const Triangulation plain = delaunay(fixture.nodes);
  REQUIRE(!meshHasEdge(plain, 9, 10)); // the constraint really uses the strip walk
  const ConstrainedTriangulation ct = delaunayConstrained(fixture.nodes, fixture.constraints);
  CHECK(ct.mesh.triangles.size() == 187); // rescued mesh covers the convex hull (102 nodes, 15 hull vertices)
  CHECK(meshHasEdge(ct.mesh, 9, 10));
  CHECK(allConstraintsArePresent(ct));
  for (const Triangle &tr : ct.mesh.triangles)
  {
    CHECK(ccw(ct.mesh, tr));
  }
}
