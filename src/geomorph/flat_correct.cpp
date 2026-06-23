#include "geomorph/flat_correct.h"

#include <cstddef>

#include "predicates.h"

namespace leadline
{

namespace
{

// Глубина вершины v в TIN (по индексу, выровнен с vertices).
double depthOf(const TinField &tin, int v) { return tin.depth[static_cast<std::size_t>(v)]; }

// Третья (противоположная ребру he) вершина грани полуребра he: грань — треугольник, его три
// полуребра связаны next по кругу; вершина напротив he — начало полуребра next(next(he)).
int apexOf(const Dcel &dcel, int he)
{
  const int n1 = dcel.halfEdges[static_cast<std::size_t>(he)].next;
  const int n2 = dcel.halfEdges[static_cast<std::size_t>(n1)].next;
  return dcel.halfEdges[static_cast<std::size_t>(n2)].origin;
}

// Плоскость грани f по её треугольнику (индексы вершин) и depth.
bool flatTri(const Triangle &t, const std::vector<double> &depth)
{
  const double a = depth[static_cast<std::size_t>(t.a)];
  return a == depth[static_cast<std::size_t>(t.b)] && a == depth[static_cast<std::size_t>(t.c)];
}

// Грань с CCW-ориентацией из трёх вершин (orient2d > 0 => уже CCW, иначе меняем b,c местами).
Triangle ccwTriangle(const std::vector<Point> &v, int a, int b, int c)
{
  if (orient2d(v[static_cast<std::size_t>(a)], v[static_cast<std::size_t>(b)], v[static_cast<std::size_t>(c)]) > 0)
  {
    return Triangle{a, b, c};
  }
  return Triangle{a, c, b};
}

// Кандидат flip для плоской грани f через полуребро he: p,q — ребро, r — apex f, s — apex соседа.
struct FlipCand
{
  int g = -1; // соседняя грань
  int p = -1, q = -1, r = -1, s = -1;
};

// Валиден ли flip четырёхугольника (диагональ (p,q) → (r,s))? (1) строго выпуклый — p и q по
// разные стороны новой диагонали (r,s), точный orient2d; (2) обе новые грани (r,s,q),(s,r,p) НЕ
// плоские по depth (flip реально убирает плоскую грань). Критерий swap — НЕ Делоне (inCircle): CDT
// уже Делоне-валиден, Делоне-flip не сработал бы ни разу (incircle<=0 на каждом ребре → 0 коррекций).
// Ware 1998 флипает плоскую диагональ на не-плоскую по data-dependent-критерию (выпуклость + смена
// уровня), осознанно отступая от Делоне ради устранения ложной террасы.
bool flipValid(const TinField &tin, int p, int q, int r, int s)
{
  const std::vector<Point> &v = tin.ct.mesh.vertices;
  const int o1 =
      orient2d(v[static_cast<std::size_t>(r)], v[static_cast<std::size_t>(s)], v[static_cast<std::size_t>(p)]);
  const int o2 =
      orient2d(v[static_cast<std::size_t>(r)], v[static_cast<std::size_t>(s)], v[static_cast<std::size_t>(q)]);
  if (o1 == 0 || o2 == 0 || (o1 > 0) == (o2 > 0))
  {
    return false; // не выпуклый (или коллинеарно) — flip создал бы вырожденную/перекрытую грань
  }
  const double dr = depthOf(tin, r), ds = depthOf(tin, s);
  const bool newFlat1 = (dr == ds && ds == depthOf(tin, q));
  const bool newFlat2 = (ds == dr && dr == depthOf(tin, p));
  return !newFlat1 && !newFlat2;
}

// Найти первый легальный flip для плоской грани f. Обход 3 полурёбер по индексу (детерминизм,
// tie-break = меньший локальный индекс ребра): свободное ребро + не-плоский сосед + flipValid.
FlipCand findFlip(const TinField &tin, const Dcel &dcel, int f)
{
  const std::vector<Triangle> &tris = tin.ct.mesh.triangles;
  for (int k = 0; k < 3; ++k)
  {
    const int he = 3 * f + k;
    const HalfEdge &e = dcel.halfEdges[static_cast<std::size_t>(he)];
    if (e.constrained || e.wall)
    {
      continue;
    }
    const int g = neighborFace(dcel, he);
    if (g < 0 || flatTri(tris[static_cast<std::size_t>(g)], tin.depth))
    {
      continue;
    }
    const FlipCand c{g, e.origin, halfEdgeDest(dcel, he), apexOf(dcel, he), apexOf(dcel, e.twin)};
    if (flipValid(tin, c.p, c.q, c.r, c.s))
    {
      return c;
    }
  }
  return FlipCand{};
}

} // namespace

bool isFlatFace(const TinField &tin, int face)
{
  return flatTri(tin.ct.mesh.triangles[static_cast<std::size_t>(face)], tin.depth);
}

int flatFaceCount(const TinField &tin)
{
  int n = 0;
  for (const Triangle &t : tin.ct.mesh.triangles)
  {
    if (flatTri(t, tin.depth))
    {
      ++n;
    }
  }
  return n;
}

FlatCorrectResult correctFlatFaces(const TinField &tin)
{
  FlatCorrectResult res;
  res.tin = tin;
  res.flatBefore = flatFaceCount(tin);

  const Dcel dcel = buildDcel(tin.ct);
  std::vector<Triangle> &tris = res.tin.ct.mesh.triangles;
  const std::vector<Point> &v = tin.ct.mesh.vertices;
  std::vector<bool> touched(tris.size(), false); // грань уже участвовала во flip в этом проходе

  for (std::size_t f = 0; f < tris.size(); ++f)
  {
    if (touched[f] || !flatTri(tris[f], tin.depth))
    {
      continue;
    }
    const FlipCand c = findFlip(tin, dcel, static_cast<int>(f));
    if (c.g < 0 || touched[static_cast<std::size_t>(c.g)])
    {
      continue;
    }
    tris[f] = ccwTriangle(v, c.r, c.s, c.q);
    tris[static_cast<std::size_t>(c.g)] = ccwTriangle(v, c.s, c.r, c.p);
    touched[f] = true;
    touched[static_cast<std::size_t>(c.g)] = true;
    ++res.flips;
  }

  res.flatAfter = flatFaceCount(res.tin);
  return res;
}

} // namespace leadline
