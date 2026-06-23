#include "interpolate/ddt.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

#include "dcel.h"
#include "geomorph/anisotropy.h"
#include "geomorph/slope.h"
#include "predicates.h"

namespace leadline
{

namespace
{

double depthOf(const TinField &tin, int v) { return tin.depth[static_cast<std::size_t>(v)]; }

// Третья (противоположная ребру he) вершина грани полуребра he.
int apexOf(const Dcel &dcel, int he)
{
  const int n1 = dcel.halfEdges[static_cast<std::size_t>(he)].next;
  const int n2 = dcel.halfEdges[static_cast<std::size_t>(n1)].next;
  return dcel.halfEdges[static_cast<std::size_t>(n2)].origin;
}

// CCW-ориентированная тройка (orient2d > 0 — уже CCW).
Triangle ccwTriangle(const std::vector<Point> &v, int a, int b, int c)
{
  if (orient2d(v[static_cast<std::size_t>(a)], v[static_cast<std::size_t>(b)], v[static_cast<std::size_t>(c)]) > 0)
  {
    return Triangle{a, b, c};
  }
  return Triangle{a, c, b};
}

struct Vec3
{
  double x, y, z;
};

// Нормаль P1-плоскости грани (a,b,c): XY целые (грид-юниты), z=depth·zs приведён к ТЕМ ЖЕ юнитам
// (zs=units/meter), иначе нормали почти вертикальны и ABN искусственно мизерный/scale-зависимый.
// Тройку берём CCW → знак нормали согласован между гранями (nz>0). Не нормирована.
Vec3 faceNormal(const TinField &tin, int a, int b, int c, double zs)
{
  const std::vector<Point> &vs = tin.ct.mesh.vertices;
  const Triangle t = ccwTriangle(vs, a, b, c);
  const Point &A = vs[static_cast<std::size_t>(t.a)];
  const Point &B = vs[static_cast<std::size_t>(t.b)];
  const Point &C = vs[static_cast<std::size_t>(t.c)];
  const double e1x = static_cast<double>(B.x - A.x), e1y = static_cast<double>(B.y - A.y);
  const double e1z = (depthOf(tin, t.b) - depthOf(tin, t.a)) * zs;
  const double e2x = static_cast<double>(C.x - A.x), e2y = static_cast<double>(C.y - A.y);
  const double e2z = (depthOf(tin, t.c) - depthOf(tin, t.a)) * zs;
  return Vec3{e1y * e2z - e1z * e2y, e1z * e2x - e1x * e2z, e1x * e2y - e1y * e2x};
}

// ABN двух граней: 1 − cos(угол между нормалями) ∈ [0,2]; 0 — копланарны.
double abnPair(const Vec3 &m, const Vec3 &n)
{
  const double dot = m.x * n.x + m.y * n.y + m.z * n.z;
  const double mm = std::sqrt(m.x * m.x + m.y * m.y + m.z * m.z);
  const double nn = std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z);
  return (mm == 0.0 || nn == 0.0) ? 0.0 : 1.0 - dot / (mm * nn);
}

// Квад вокруг внутреннего ребра: p,q — диагональ; r,s — apex'ы граней f,g. ho[4] — четыре внешних
// полуребра (ВНЕ квада, для оценки их ABN до/после flip); inFace[4] — грани квада за этими рёбрами.
struct Quad
{
  int p, q, r, s;
  int f, g;
  int ho[4];                  // внешние полурёбра граней f,g (q→r, r→p, p→s, s→q)
  int oldApex[4], newApex[4]; // третья вершина внутр. грани этого ребра до/после flip
};

// Выпуклость квада (точный orient2d): p,q по разные стороны новой диагонали (r,s).
bool convex(const TinField &tin, const Quad &c)
{
  const std::vector<Point> &v = tin.ct.mesh.vertices;
  const int o1 =
      orient2d(v[static_cast<std::size_t>(c.r)], v[static_cast<std::size_t>(c.s)], v[static_cast<std::size_t>(c.p)]);
  const int o2 =
      orient2d(v[static_cast<std::size_t>(c.r)], v[static_cast<std::size_t>(c.s)], v[static_cast<std::size_t>(c.q)]);
  return o1 != 0 && o2 != 0 && (o1 > 0) != (o2 > 0);
}

// Свободно ли полуребро (есть внешняя грань, не constrained/wall).
bool freeEdge(const Dcel &dcel, int he)
{
  const HalfEdge &e = dcel.halfEdges[static_cast<std::size_t>(he)];
  return e.twin >= 0 && !e.constrained && !e.wall;
}

// Собрать квад для диагонального полуребра he (его грань f, твин-грань g).
Quad makeQuad(const Dcel &dcel, int he)
{
  const HalfEdge &e = dcel.halfEdges[static_cast<std::size_t>(he)];
  const int tw = e.twin;
  const int p = e.origin, q = halfEdgeDest(dcel, he), r = apexOf(dcel, he), s = apexOf(dcel, tw);
  const int ha = e.next, hb = dcel.halfEdges[static_cast<std::size_t>(ha)].next; // q→r, r→p
  const int ta = dcel.halfEdges[static_cast<std::size_t>(tw)].next;              // p→s
  const int tb = dcel.halfEdges[static_cast<std::size_t>(ta)].next;              // s→q
  Quad c{
      p,           q, r, s, e.face, dcel.halfEdges[static_cast<std::size_t>(tw)].face, {ha, hb, ta, tb}, {p, q, q, p},
      {s, s, r, r}};
  return c;
}

// Изменение ABN-вклада внешнего ребра ho при смене третьей вершины его внутр. грани oldApex→newApex.
// Внешняя грань (за ho) не меняется; 0, если ho не свободно (constrained/wall/граница — не в функционале).
double outerDelta(const TinField &tin, const Dcel &dcel, const Quad &c, int k, double zs)
{
  const int ho = c.ho[k];
  const int oldApex = c.oldApex[k];
  const int newApex = c.newApex[k];
  if (!freeEdge(dcel, ho))
  {
    return 0.0;
  }
  const int u = dcel.halfEdges[static_cast<std::size_t>(ho)].origin;
  const int w = halfEdgeDest(dcel, ho);
  const Vec3 out = faceNormal(tin, u, w, apexOf(dcel, dcel.halfEdges[static_cast<std::size_t>(ho)].twin), zs);
  return abnPair(faceNormal(tin, u, w, newApex, zs), out) - abnPair(faceNormal(tin, u, w, oldApex, zs), out);
}

// Косинус НАИМЕНЬШЕГО угла грани (a,b,c) = МАКСИМУМ косинусов трёх углов. Чем тоньше грань (меньше
// мин-угол), тем БОЛЬШЕ это значение → сравнения мин-углов идут как сравнения косинусов наоборот.
double triMaxCos(const std::vector<Point> &v, int a, int b, int c)
{
  const Point &A = v[static_cast<std::size_t>(a)], &B = v[static_cast<std::size_t>(b)],
              &C = v[static_cast<std::size_t>(c)];
  const double abx = static_cast<double>(B.x - A.x), aby = static_cast<double>(B.y - A.y);
  const double bcx = static_cast<double>(C.x - B.x), bcy = static_cast<double>(C.y - B.y);
  const double cax = static_cast<double>(A.x - C.x), cay = static_cast<double>(A.y - C.y);
  const double la = std::sqrt(abx * abx + aby * aby), lb = std::sqrt(bcx * bcx + bcy * bcy);
  const double lc = std::sqrt(cax * cax + cay * cay);
  if (la == 0.0 || lb == 0.0 || lc == 0.0)
  {
    return 1.0; // вырожденная — максимально «щепка»
  }
  const double cosA = -(abx * cax + aby * cay) / (la * lc); // угол при A: рёбра AB и AC = −CA
  const double cosB = -(bcx * abx + bcy * aby) / (lb * la); // при B: BA=−AB и BC
  const double cosC = -(cax * bcx + cay * bcy) / (lc * lb); // при C
  return std::max({cosA, cosB, cosC});
}

// GUARD: не создаёт ли flip щепку ХУЖЕ порога. Мин-угол новой пары граней должен быть ≥ floor, либо
// не ниже старой пары (тонкая грань ВДОЛЬ фичи — ОК, пока не ухудшает). cosFloor=cos(minAngleDeg).
bool guardOk(const TinField &tin, const Quad &c, double cosFloor)
{
  const std::vector<Point> &v = tin.ct.mesh.vertices;
  const double newMaxCos = std::max(triMaxCos(v, c.r, c.s, c.q), triMaxCos(v, c.r, c.s, c.p));
  if (newMaxCos <= cosFloor)
  {
    return true; // новые грани не тоньше floor'а
  }
  const double oldMaxCos = std::max(triMaxCos(v, c.p, c.q, c.r), triMaxCos(v, c.p, c.q, c.s));
  return newMaxCos <= oldMaxCos; // не ухудшает мин-угол (вдоль-фичи тонкость допустима)
}

// Полное локальное изменение функционала при flip (диагональ p,q → r,s) + 4 внешних ребра.
double flipDelta(const TinField &tin, const Dcel &dcel, const Quad &c, double zs)
{
  const double oldDiag = abnPair(faceNormal(tin, c.p, c.q, c.r, zs), faceNormal(tin, c.p, c.q, c.s, zs));
  const double newDiag = abnPair(faceNormal(tin, c.r, c.s, c.q, zs), faceNormal(tin, c.r, c.s, c.p, zs));
  double d = newDiag - oldDiag;
  for (int k = 0; k < 4; ++k)
  {
    d += outerDelta(tin, dcel, c, k, zs);
  }
  return d;
}

constexpr double kHalfPi = 1.5707963267948966;

// Ось «вдоль фичи» квада (double-angle, unit) + coherence-доверие, по структур-тензору 4 вершин.
// dirs[v].theta — доминирующий собств. вектор = ГРАДИЕНТ; вдоль-фичи = perp = theta+90°.
struct Axis
{
  double c2, s2, coh;
};
Axis quadAxis(const std::vector<DirectionField> &dirs, const Quad &c)
{
  const int vs[4] = {c.p, c.q, c.r, c.s};
  double sx = 0.0, sy = 0.0, sumc = 0.0;
  for (int v : vs)
  {
    const DirectionField &d = dirs[static_cast<std::size_t>(v)];
    const double phi = d.theta + kHalfPi;
    sx += d.coherence * std::cos(2.0 * phi);
    sy += d.coherence * std::sin(2.0 * phi);
    sumc += d.coherence;
  }
  const double mag = std::sqrt(sx * sx + sy * sy);
  return (mag == 0.0 || sumc == 0.0) ? Axis{1.0, 0.0, 0.0} : Axis{sx / mag, sy / mag, mag / sumc};
}

// Осевое выравнивание диагонали a→b с осью ax: cos²(δ) ∈ [0,1], 1 — вдоль оси, 0 — поперёк.
double alignAxis(const std::vector<Point> &v, int a, int b, const Axis &ax)
{
  const double dx = static_cast<double>(v[static_cast<std::size_t>(b)].x - v[static_cast<std::size_t>(a)].x);
  const double dy = static_cast<double>(v[static_cast<std::size_t>(b)].y - v[static_cast<std::size_t>(a)].y);
  const double l2 = dx * dx + dy * dy;
  if (l2 == 0.0)
  {
    return 0.0;
  }
  const double c2 = (dx * dx - dy * dy) / l2, s2 = 2.0 * dx * dy / l2;
  return 0.5 * (1.0 + c2 * ax.c2 + s2 * ax.s2);
}

// Δ направленного члена при flip (p,q)→(r,s): w·coh·(align_old − align_new). <0 — новая диагональ
// лучше ложится вдоль фичи (поощряет flip). 0, если w=0 (член выключен; dirs может быть пуст).
double alignDelta(const TinField &tin, const std::vector<DirectionField> &dirs, const Quad &c, double w)
{
  if (w == 0.0)
  {
    return 0.0;
  }
  const Axis ax = quadAxis(dirs, c);
  const std::vector<Point> &v = tin.ct.mesh.vertices;
  return w * ax.coh * (alignAxis(v, c.p, c.q, ax) - alignAxis(v, c.r, c.s, ax));
}

// Внешняя грань за свободным ребром ho (−1, если ho не свободно).
int outFace(const Dcel &dcel, int ho)
{
  return freeEdge(dcel, ho)
             ? dcel.halfEdges[static_cast<std::size_t>(dcel.halfEdges[static_cast<std::size_t>(ho)].twin)].face
             : -1;
}

// Грани, чья форма/соседство входят в Δ flip: f, g и внешние грани четырёх рёбер. Если любая уже
// тронута в этом проходе — Δ был бы по устаревшей геометрии, flip откладываем (touched-guard).
bool quadFree(const Dcel &dcel, const Quad &c, const std::vector<bool> &touched)
{
  if (touched[static_cast<std::size_t>(c.f)] || touched[static_cast<std::size_t>(c.g)])
  {
    return false;
  }
  for (int k = 0; k < 4; ++k)
  {
    const int of = outFace(dcel, c.ho[k]);
    if (of >= 0 && touched[static_cast<std::size_t>(of)])
    {
      return false;
    }
  }
  return true;
}

void markTouched(const Dcel &dcel, const Quad &c, std::vector<bool> &touched)
{
  touched[static_cast<std::size_t>(c.f)] = true;
  touched[static_cast<std::size_t>(c.g)] = true;
  for (int k = 0; k < 4; ++k)
  {
    const int of = outFace(dcel, c.ho[k]);
    if (of >= 0)
    {
      touched[static_cast<std::size_t>(of)] = true;
    }
  }
}

struct PassCfg
{
  double minGain;
  double alignWeight;
  double cosFloor;
};

// Применить flip квада c: переписать обе грани новой диагональю (r,s) и пометить тронутые грани.
void applyFlip(std::vector<Triangle> &tris, const std::vector<Point> &v, const Dcel &dcel, const Quad &c,
               std::vector<bool> &touched)
{
  tris[static_cast<std::size_t>(c.f)] = ccwTriangle(v, c.r, c.s, c.q);
  tris[static_cast<std::size_t>(c.g)] = ccwTriangle(v, c.s, c.r, c.p);
  markTouched(dcel, c, touched);
}

// Один проход edge-swap по всем свободным рёбрам; флипает по критерию (выпуклость+значимость+guard),
// touched-guard за проход → монотонное падение функционала. Возвращает число флипов за проход.
int ddtOnePass(TinField &tin, const std::vector<DirectionField> &dirs, double zs, const PassCfg &cfg)
{
  const Dcel dcel = buildDcel(tin.ct);
  std::vector<Triangle> &tris = tin.ct.mesh.triangles;
  const std::vector<Point> &v = tin.ct.mesh.vertices;
  std::vector<bool> touched(tris.size(), false);
  int flips = 0;
  for (int he = 0; he < static_cast<int>(dcel.halfEdges.size()); ++he)
  {
    const HalfEdge &e = dcel.halfEdges[static_cast<std::size_t>(he)];
    if (e.twin < he || !freeEdge(dcel, he))
    {
      continue; // каждое ребро один раз, только свободные
    }
    const Quad c = makeQuad(dcel, he);
    if (!quadFree(dcel, c, touched) || !convex(tin, c) || !guardOk(tin, c, cfg.cosFloor))
    {
      continue;
    }
    const double score = flipDelta(tin, dcel, c, zs) + alignDelta(tin, dirs, c, cfg.alignWeight);
    if (score > -cfg.minGain)
    {
      continue; // выпуклый квад без новой косой щепки, но выигрыш score недостаточен
    }
    applyFlip(tris, v, dcel, c, touched);
    ++flips;
  }
  return flips;
}

} // namespace

double abnCost(const TinField &tin, double unitsPerMeter)
{
  const Dcel dcel = buildDcel(tin.ct);
  double total = 0.0;
  for (int he = 0; he < static_cast<int>(dcel.halfEdges.size()); ++he)
  {
    const HalfEdge &e = dcel.halfEdges[static_cast<std::size_t>(he)];
    if (e.twin < he || !freeEdge(dcel, he))
    {
      continue;
    }
    const int p = e.origin, q = halfEdgeDest(dcel, he);
    total += abnPair(faceNormal(tin, p, q, apexOf(dcel, he), unitsPerMeter),
                     faceNormal(tin, p, q, apexOf(dcel, e.twin), unitsPerMeter));
  }
  return total;
}

DdtResult ddtSwap(const TinField &tin, double unitsPerMeter, double minGain, double alignWeight, DdtLimits limits)
{
  DdtResult res;
  res.tin = tin;
  res.abnBefore = abnCost(tin, unitsPerMeter);
  const PassCfg cfg{minGain, alignWeight, std::cos(limits.minAngleDeg * 3.14159265358979323846 / 180.0)};
  // Направление-фичи (perp градиента) считаем ОДИН раз по входному TIN: вершины immutable → индексы
  // валидны весь пасс; поле — свойство данных, дрейфа от флипов избегаем. Пусто при alignWeight=0.
  std::vector<DirectionField> dirs;
  if (alignWeight != 0.0)
  {
    dirs = vertexDirections(tin, buildDcel(tin.ct), faceSlopes(tin));
  }
  for (int pass = 0; pass < limits.maxPasses; ++pass)
  {
    const int flipsThisPass = ddtOnePass(res.tin, dirs, unitsPerMeter, cfg);
    res.flips += flipsThisPass;
    if (flipsThisPass == 0)
    {
      break;
    }
  }
  res.abnAfter = abnCost(res.tin, unitsPerMeter);
  return res;
}

} // namespace leadline
