#include <cstddef>
#include <set>
#include <utility>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "dcel.h"
#include "point.h"
#include "predicates.h"
#include "test_harness.h"

#ifndef LEADLINE_FIXTURES_DIR
#define LEADLINE_FIXTURES_DIR "tests/fixtures"
#endif

using leadline::buildDcel;
using leadline::CdtInput;
using leadline::cdtInputFromChart;
using leadline::ConstrainedTriangulation;
using leadline::Contour;
using leadline::Dcel;
using leadline::delaunayConstrained;
using leadline::neighborFace;
using leadline::orient2d;
using leadline::Point;
using leadline::readChart;
using leadline::Segment;
using leadline::Sounding;
using leadline::SparseChart;
using leadline::Triangle;
using leadline::Wall;

namespace
{

bool meshHasEdge(const ConstrainedTriangulation &ct, int u, int v)
{
  for (const Triangle &t : ct.mesh.triangles)
  {
    const bool hu = (t.a == u || t.b == u || t.c == u);
    const bool hv = (t.a == v || t.b == v || t.c == v);
    if (hu && hv)
    {
      return true;
    }
  }
  return false;
}

bool properCross(const Point &a, const Point &b, const Point &c, const Point &d)
{
  return orient2d(a, b, c) * orient2d(a, b, d) < 0 && orient2d(c, d, a) * orient2d(c, d, b) < 0;
}

std::set<std::pair<int, int>> meshEdges(const ConstrainedTriangulation &ct)
{
  std::set<std::pair<int, int>> edges;
  for (const Triangle &t : ct.mesh.triangles)
  {
    for (const auto &e : {std::make_pair(t.a, t.b), std::make_pair(t.b, t.c), std::make_pair(t.c, t.a)})
    {
      edges.insert({std::min(e.first, e.second), std::max(e.first, e.second)});
    }
  }
  return edges;
}

// Сколько рёбер сетки строго пересекают какой-либо wall-сегмент (инвариант «не течёт» -> 0).
int meshEdgesCrossingWalls(const ConstrainedTriangulation &ct)
{
  const std::set<std::pair<int, int>> edges = meshEdges(ct);
  int cross = 0;
  for (const auto &w : ct.constrained)
  {
    if (!w.wall)
    {
      continue;
    }
    const Point &a = ct.mesh.vertices[static_cast<std::size_t>(w.u)];
    const Point &b = ct.mesh.vertices[static_cast<std::size_t>(w.v)];
    for (const auto &e : edges)
    {
      if (e.first == w.u || e.first == w.v || e.second == w.u || e.second == w.v)
      {
        continue; // ребро, инцидентное концу стены, — не «пересечение»
      }
      if (properCross(a, b, ct.mesh.vertices[static_cast<std::size_t>(e.first)],
                      ct.mesh.vertices[static_cast<std::size_t>(e.second)]))
      {
        ++cross;
      }
    }
  }
  return cross;
}

// Сетка соундингов 5x5 + горизонтальный контур + вертикальная стена x=250, пересекающая столбцы.
SparseChart wallGridChart()
{
  SparseChart chart;
  for (int j = 0; j < 5; ++j)
  {
    for (int i = 0; i < 5; ++i)
    {
      chart.soundings.push_back(Sounding{Point{i * 100, j * 100}, 10.0 + i});
    }
  }
  Contour c;
  c.level = 10.0;
  c.segments = {Segment{Point{0, 200}, Point{100, 200}}, Segment{Point{100, 200}, Point{200, 200}}};
  chart.contours = {c};
  chart.walls = {Wall{{Point{250, 50}, Point{250, 350}}}};
  return chart;
}

} // namespace

// Реальный ENC-чарт: оригиналы immutable (вершины == узлы, по порядку), каждое ограничение —
// ребро TIN (constraint-preservation на настоящих публичных данных).
LL_TEST(stage2_enc_constraints_preserved_and_originals_exact)
{
  const SparseChart chart = readChart(LEADLINE_FIXTURES_DIR "/real/enc_us5ny1cm_sub.chart");
  const CdtInput in = cdtInputFromChart(chart);
  const ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);

  REQUIRE(ct.mesh.vertices.size() == in.nodes.size());
  for (std::size_t i = 0; i < in.nodes.size(); ++i)
  {
    CHECK(ct.mesh.vertices[i] == in.nodes[i]); // оригинал воспроизведён точно
  }
  REQUIRE(!ct.constrained.empty());
  int missing = 0;
  for (const auto &c : ct.constrained)
  {
    if (!meshHasEdge(ct, c.u, c.v))
    {
      ++missing;
    }
  }
  CHECK(missing == 0);
}

// Стена как break-edge: ни одно ребро сетки не пересекает её (геометрически, точные предикаты),
// и DCEL рвёт смежность на каждом wall-полуребре. Плюс constraint-preservation.
LL_TEST(stage2_wall_no_leak_and_constraints_preserved)
{
  const CdtInput in = cdtInputFromChart(wallGridChart());
  const ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);

  for (const auto &c : ct.constrained)
  {
    CHECK(meshHasEdge(ct, c.u, c.v)); // контуры и стена — рёбра TIN
  }
  CHECK(meshEdgesCrossingWalls(ct) == 0); // ничего не течёт через стену

  const Dcel d = buildDcel(ct);
  int wallHe = 0;
  int blocked = 0;
  for (int he = 0; he < static_cast<int>(d.halfEdges.size()); ++he)
  {
    if (d.halfEdges[static_cast<std::size_t>(he)].wall)
    {
      ++wallHe;
      if (neighborFace(d, he) == -1)
      {
        ++blocked;
      }
    }
  }
  REQUIRE(wallHe > 0);
  CHECK(blocked == wallHe);
}
