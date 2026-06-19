#include <vector>

#include "cdt.h"
#include "dcel.h"
#include "point.h"
#include "test_harness.h"

using leadline::buildDcel;
using leadline::ConstrainedTriangulation;
using leadline::Dcel;
using leadline::delaunayConstrained;
using leadline::HalfEdge;
using leadline::halfEdgeDest;
using leadline::neighborFace;
using leadline::Point;

namespace
{

// Квадрат с центром (4): спицы центр-угол — внутренние рёбра. Спица (0,4) помечена стеной;
// остальные спицы — обычные внутренние рёбра (для проверки, что стена блокирует, а они нет).
ConstrainedTriangulation wallCdt()
{
  const std::vector<Point> pts = {{0, 0}, {100, 0}, {100, 100}, {0, 100}, {50, 50}};
  return delaunayConstrained(pts, {{0, 4, true}});
}

int firstHalfEdge(const Dcel &d, bool wantWall, bool wantTwin)
{
  for (int he = 0; he < static_cast<int>(d.halfEdges.size()); ++he)
  {
    const HalfEdge &h = d.halfEdges[static_cast<std::size_t>(he)];
    if (h.wall == wantWall && (h.twin >= 0) == wantTwin)
    {
      return he;
    }
  }
  return -1;
}

} // namespace

// twin(twin)==he; next-цикл грани длиной 3; конец he совпадает с началом twin.
LL_TEST(dcel_topology_consistent)
{
  const Dcel d = buildDcel(wallCdt());
  REQUIRE(!d.halfEdges.empty());
  for (int he = 0; he < static_cast<int>(d.halfEdges.size()); ++he)
  {
    const HalfEdge &h = d.halfEdges[static_cast<std::size_t>(he)];
    const int n3 = d.halfEdges[static_cast<std::size_t>(d.halfEdges[static_cast<std::size_t>(h.next)].next)].next;
    CHECK(n3 == he); // три next возвращают к началу
    if (h.twin >= 0)
    {
      CHECK(d.halfEdges[static_cast<std::size_t>(h.twin)].twin == he);
      CHECK(halfEdgeDest(d, he) == d.halfEdges[static_cast<std::size_t>(h.twin)].origin);
    }
  }
}

// V - E + F == 2 (F = треугольники + внешняя грань).
LL_TEST(dcel_euler_characteristic)
{
  const Dcel d = buildDcel(wallCdt());
  const int v = static_cast<int>(d.vertices.size());
  const int f = static_cast<int>(d.halfEdges.size()) / 3 + 1;
  int boundary = 0;
  int twinned = 0;
  for (const HalfEdge &h : d.halfEdges)
  {
    (h.twin < 0 ? boundary : twinned)++;
  }
  const int e = boundary + twinned / 2;
  CHECK(v - e + f == 2);
}

// Через стену смежность разорвана, через обычное внутреннее ребро — нет.
LL_TEST(dcel_wall_blocks_adjacency)
{
  const Dcel d = buildDcel(wallCdt());
  const int wallHe = firstHalfEdge(d, true, true);
  REQUIRE(wallHe >= 0);
  CHECK(d.halfEdges[static_cast<std::size_t>(wallHe)].twin >= 0); // геометрический сосед есть
  CHECK(neighborFace(d, wallHe) == -1); // но обход через стену запрещён

  const int openHe = firstHalfEdge(d, false, true);
  REQUIRE(openHe >= 0);
  CHECK(neighborFace(d, openHe) >= 0); // обычное ребро проходимо
}
