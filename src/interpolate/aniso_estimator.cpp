#include "interpolate/aniso_estimator.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <optional>
#include <set>
#include <utility>

#include "interpolate/clough_tocher.h"
#include "interpolate/local_quad.h"
#include "interpolate/sample.h"

namespace leadline
{

namespace
{

double dist(const Point &a, const Point &b)
{
  const double dx = static_cast<double>(a.x - b.x);
  const double dy = static_cast<double>(a.y - b.y);
  return std::sqrt(dx * dx + dy * dy);
}

// Контекст оценки: связка входов, чтобы не таскать (tin,dcel,af) по сигнатурам (≤5 args).
struct Est
{
  const TinField &tin;
  const Dcel &dcel;
  const AnisoField &af;
};

// Косинус/синус направления структуры + анизотропия a(coherence). Привязан к ОДНОЙ вершине, не к
// грани, — отсюда непрерывность поперёк рёбер.
struct Steer
{
  double cosT;
  double sinT;
  double invA2; // 1/a²; вдоль структуры (perp к градиенту) ядро тянется дальше
  double h; // полоса ядра ≈ средняя длина инцидентного ребра вершины
  double coh; // когерентность вершины: вес поправки MLS↔наив (c→0 ⇒ ровно наив)
};

double meanIncidentLen(const Est &e, int v)
{
  const std::vector<Point> &vp = e.tin.ct.mesh.vertices;
  const std::vector<int> &inc = e.af.incident[static_cast<std::size_t>(v)];
  double sum = 0.0;
  for (const int he : inc)
  {
    sum += dist(vp[static_cast<std::size_t>(v)], vp[static_cast<std::size_t>(halfEdgeDest(e.dcel, he))]);
  }
  return inc.empty() ? 1.0 : sum / static_cast<double>(inc.size());
}

// Steer из per-vertex structure tensor (af.dirs[v]). theta — доминирующий собственный вектор поля
// градиента (≈ направление падения); ядро вытягивается поперёк него — вдоль структуры.
Steer vertexSteer(const Est &e, int v)
{
  const DirectionField &d = e.af.dirs[static_cast<std::size_t>(v)];
  const double h = meanIncidentLen(e, v);
  if (d.coherence == 0.0) // нет направления -> изотропно, поправка нулевая
  {
    return Steer{1.0, 0.0, 1.0, h, 0.0};
  }
  const double a = 1.0 + (e.af.params.aMax - 1.0) * d.coherence;
  return Steer{std::cos(d.theta), std::sin(d.theta), 1.0 / (a * a), h, d.coherence};
}

double steeredWeight(const Steer &s, const Point &node, const Point &q)
{
  const double dx = static_cast<double>(node.x - q.x);
  const double dy = static_cast<double>(node.y - q.y);
  const double along = dx * s.cosT + dy * s.sinT;
  const double perp = -dx * s.sinT + dy * s.cosT;
  const double dm2 = along * along + perp * perp * s.invA2;
  return std::exp(-0.5 * dm2 / (s.h * s.h));
}

// Анизотропный квадратичный MLS: общий фит по k-ring со steered-весами; значение в q = коэф. a.
std::optional<double> mlsQuad(const TinField &tin, const std::vector<int> &nodes, const Steer &s, Point q)
{
  std::vector<double> w;
  w.reserve(nodes.size());
  for (const int v : nodes)
  {
    w.push_back(steeredWeight(s, tin.ct.mesh.vertices[static_cast<std::size_t>(v)], q));
  }
  const std::optional<std::array<double, 6>> c = fitLocalQuad(tin, nodes, w, q, s.h);
  return c ? std::optional<double>((*c)[0]) : std::nullopt;
}

std::pair<double, double> nodeRange(const TinField &tin, const std::vector<int> &nodes)
{
  double lo = tin.depth[static_cast<std::size_t>(nodes.front())];
  double hi = lo;
  for (const int v : nodes) // канал может углубляться, но не экстраполировать за k-ring
  {
    lo = std::min(lo, tin.depth[static_cast<std::size_t>(v)]);
    hi = std::max(hi, tin.depth[static_cast<std::size_t>(v)]);
  }
  return {lo, hi};
}

// Поправка к наиву от ОДНОЙ вершины v, посчитанная в q: coh·(clamp(mls) − naive). Зависит только от
// v и q (не от грани) → на общем ребре совпадает с обеих сторон.
double vertexCorrection(const Est &e, int v, double naive, Point q)
{
  const Steer s = vertexSteer(e, v);
  if (s.coh == 0.0)
  {
    return 0.0;
  }
  const std::array<int, 3> seeds = {v, v, v};
  const std::vector<int> nodes = kRingNodes(e.af, e.dcel, seeds, e.af.params.kRing, /*blockWalls=*/true);
  const std::optional<double> mls = mlsQuad(e.tin, nodes, s, q);
  if (!mls) // мало узлов / вырождение -> без поправки
  {
    return 0.0;
  }
  const std::pair<double, double> r = nodeRange(e.tin, nodes);
  return s.coh * (std::min(r.second, std::max(r.first, *mls)) - naive);
}

double det2d(const Point &a, const Point &b, const Point &c)
{
  return static_cast<double>(b.x - a.x) * static_cast<double>(c.y - a.y) -
         static_cast<double>(b.y - a.y) * static_cast<double>(c.x - a.x);
}

// Барицентрические веса q в грани (double — это веса смешивания, не предикат). На ребре вес «чужой»
// вершины = 0, два оставшихся совпадают с обеих граней → непрерывность поправки.
std::array<double, 3> baryW(const TinField &tin, int face, Point q)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const Point &a = tin.ct.mesh.vertices[static_cast<std::size_t>(t.a)];
  const Point &b = tin.ct.mesh.vertices[static_cast<std::size_t>(t.b)];
  const Point &c = tin.ct.mesh.vertices[static_cast<std::size_t>(t.c)];
  const double inv = 1.0 / det2d(a, b, c);
  return {det2d(q, b, c) * inv, det2d(a, q, c) * inv, det2d(a, b, q) * inv};
}

// Нормальные уравнения 2×2 для МНК-плана по 1-кольцу: Σ Δp Δpᵀ и Σ Δz Δp по НЕ-стенным соседям.
struct NormalEqs
{
  double a11 = 0, a12 = 0, a22 = 0, b1 = 0, b2 = 0;
  int n = 0;
};

NormalEqs ringNormalEqs(const TinField &tin, const Dcel &dcel, const std::vector<int> &incidentV, int v)
{
  NormalEqs e;
  const std::vector<Point> &vp = tin.ct.mesh.vertices;
  const Point &pv = vp[static_cast<std::size_t>(v)];
  const double zv = tin.depth[static_cast<std::size_t>(v)];
  for (const int he : incidentV)
  {
    if (dcel.halfEdges[static_cast<std::size_t>(he)].wall)
    {
      continue; // через стену не смешиваем
    }
    const std::size_t w = static_cast<std::size_t>(halfEdgeDest(dcel, he));
    const double dx = static_cast<double>(vp[w].x - pv.x);
    const double dy = static_cast<double>(vp[w].y - pv.y);
    const double dz = tin.depth[w] - zv;
    e.a11 += dx * dx;
    e.a12 += dx * dy;
    e.a22 += dy * dy;
    e.b1 += dx * dz;
    e.b2 += dy * dz;
    ++e.n;
  }
  return e;
}

// МНК-градиент (фит z_i−z_v ≈ g·(p_i−p_v)); nullopt при <2 соседях / вырождении. grid-единицы.
std::optional<std::array<double, 2>> mnkGrad(const TinField &tin, const Dcel &dcel, const std::vector<int> &incidentV,
                                             int v)
{
  const NormalEqs e = ringNormalEqs(tin, dcel, incidentV, v);
  const double det = e.a11 * e.a22 - e.a12 * e.a12;
  if (e.n < 2 || det == 0.0)
  {
    return std::nullopt;
  }
  return std::array<double, 2>{(e.b1 * e.a22 - e.b2 * e.a12) / det, (e.a11 * e.b2 - e.a12 * e.b1) / det};
}

// Фолбэк: среднее градиентов инцидентных НЕ-стенных граней.
std::array<double, 2> faceAvgGrad(const std::vector<FaceSlope> &grads, const Dcel &dcel,
                                  const std::vector<int> &incidentV)
{
  double sx = 0, sy = 0;
  int n = 0;
  for (const int he : incidentV)
  {
    if (dcel.halfEdges[static_cast<std::size_t>(he)].wall)
    {
      continue;
    }
    const FaceSlope &fs = grads[static_cast<std::size_t>(he / 3)];
    sx += fs.dzdx;
    sy += fs.dzdy;
    ++n;
  }
  return n > 0 ? std::array<double, 2>{sx / n, sy / n} : std::array<double, 2>{0.0, 0.0};
}

// Per-vertex z-градиент: МНК-план по 1-кольцу; фолбэк — среднее граней.
std::vector<std::array<double, 2>> vertexGrads(const TinField &tin, const Dcel &dcel,
                                               const std::vector<FaceSlope> &grads,
                                               const std::vector<std::vector<int>> &incident)
{
  std::vector<std::array<double, 2>> g(incident.size(), {0.0, 0.0});
  for (std::size_t v = 0; v < incident.size(); ++v)
  {
    const std::optional<std::array<double, 2>> mnk = mnkGrad(tin, dcel, incident[v], static_cast<int>(v));
    g[v] = mnk ? *mnk : faceAvgGrad(grads, dcel, incident[v]);
  }
  return g;
}

// per-vertex MLS-поправка, барицентрический бленд (C0). naive + Σ λ_i·corr_i.
double mlsC0At(const TinField &tin, const Dcel &dcel, const AnisoField &af, int face, Point q)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const std::array<int, 3> corner = {t.a, t.b, t.c};
  const double naive = baryDepth(tin, face, q);
  const Est e{tin, dcel, af};
  const std::array<double, 3> w = baryW(tin, face, q);
  double corr = 0.0;
  for (int i = 0; i < 3; ++i) // бленд per-vertex поправок -> C0 поперёк рёбер
  {
    corr += w[static_cast<std::size_t>(i)] * vertexCorrection(e, corner[static_cast<std::size_t>(i)], naive, q);
  }
  return naive + corr;
}

// Бленд касательных плоскостей вершин: Σ λ_i (z_i + g_i·(q−p_i)). Интерполирует вершины точно
// (λ_i=1 → z_i), воспроизводит градиент; C0 поперёк рёбер, но gradient-consistent (мерим на линейке).
double tangentBlendAt(const TinField &tin, const AnisoField &af, int face, Point q)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const std::array<int, 3> corner = {t.a, t.b, t.c};
  const std::array<double, 3> w = baryW(tin, face, q);
  double r = 0.0;
  for (int i = 0; i < 3; ++i)
  {
    const int v = corner[static_cast<std::size_t>(i)];
    const Point &p = tin.ct.mesh.vertices[static_cast<std::size_t>(v)];
    const double dx = static_cast<double>(q.x - p.x);
    const double dy = static_cast<double>(q.y - p.y);
    const std::array<double, 2> &g = af.vgrad[static_cast<std::size_t>(v)];
    r += w[static_cast<std::size_t>(i)] * (tin.depth[static_cast<std::size_t>(v)] + g[0] * dx + g[1] * dy);
  }
  return r;
}

// Звенит ли грань (для натяжения): контрольные точки CT (выпуклая оболочка Безье) вылезают за
// [min,max] угловых глубин больше, чем на eps. Точно, без сэмплинг-дыр. ПЛОСКИЕ/почти-плоские грани
// (диапазон углов < kFlatRange) НЕ натягиваем: сквозь них изобата не идёт (углы не пересекают контур),
// их звон bracket'у не вредит, а давить = терять гладкость и возвращать фасетные рёбра.
bool faceRings(const TinField &tin, const std::vector<std::array<double, 2>> &vg, int face, double eps)
{
  constexpr double kFlatRange = 0.5; // м: грань «плоская» → звон нормален, не натягиваем
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const double lo = std::min({tin.depth[static_cast<std::size_t>(t.a)], tin.depth[static_cast<std::size_t>(t.b)],
                              tin.depth[static_cast<std::size_t>(t.c)]});
  const double hi = std::max({tin.depth[static_cast<std::size_t>(t.a)], tin.depth[static_cast<std::size_t>(t.b)],
                              tin.depth[static_cast<std::size_t>(t.c)]});
  if (hi - lo < kFlatRange)
  {
    return false;
  }
  const std::array<double, 2> span = cloughTocherControlSpan(tin, vg, face);
  return span[0] < lo - eps || span[1] > hi + eps;
}

// Per-vertex натяжение градиентов против звона: пока есть звенящие грани — ужать градиенты их ВЕРШИН
// вдвое. Уменьшение градиента НЕ увеличивает звон нигде → монотонно сходится (худший случай — линейный
// P1, звона нет). По-вершинно (общий множитель у всех граней вершины) → C1 сохранён, без полок-клампа.
void tensionGradients(const TinField &tin, std::vector<std::array<double, 2>> &vg)
{
  const std::vector<Triangle> &tris = tin.ct.mesh.triangles;
  for (int iter = 0; iter < 24; ++iter) // 2^-24 → ≈линейный: сходимость гарантирована
  {
    bool changed = false;
    for (std::size_t f = 0; f < tris.size(); ++f)
    {
      if (faceRings(tin, vg, static_cast<int>(f), 0.01))
      {
        const Triangle &t = tris[f];
        for (const int vi : {t.a, t.b, t.c})
        {
          vg[static_cast<std::size_t>(vi)] = {vg[static_cast<std::size_t>(vi)][0] * 0.5,
                                              vg[static_cast<std::size_t>(vi)][1] * 0.5};
        }
        changed = true;
      }
    }
    if (!changed)
    {
      break;
    }
  }
}

} // namespace

std::vector<int> kRingNodes(const AnisoField &af, const Dcel &dcel, const std::array<int, 3> &seeds, int k,
                            bool blockWalls)
{
  std::set<int> seen(seeds.begin(), seeds.end());
  std::vector<int> frontier(seen.begin(), seen.end());
  const bool haveWall = blockWalls && !af.wallNode.empty();
  for (int hop = 0; hop < k; ++hop)
  {
    std::vector<int> next;
    for (const int u : frontier)
    {
      for (const int he : af.incident[static_cast<std::size_t>(u)])
      {
        const int w = halfEdgeDest(dcel, he);
        // Стенное ребро ИЛИ узел стены — барьер (при blockWalls): не идём через разрыв
        // (тыл→узел-стены→вода) по НЕ-стенным рёбрам, иначе стенсил тянет чужую сторону (054/§59).
        if (dcel.halfEdges[static_cast<std::size_t>(he)].wall || (haveWall && af.wallNode[static_cast<std::size_t>(w)]))
        {
          continue;
        }
        if (seen.insert(w).second)
        {
          next.push_back(w);
        }
      }
    }
    frontier.swap(next);
  }
  return std::vector<int>(seen.begin(), seen.end());
}

AnisoField buildAnisoField(const TinField &tin, const Dcel &dcel, AnisoParams params)
{
  AnisoField af;
  af.params = params;
  af.grads = faceSlopes(tin);
  af.dirs = vertexDirections(tin, dcel, af.grads);
  af.incident.resize(tin.ct.mesh.vertices.size());
  af.wallNode.assign(tin.ct.mesh.vertices.size(), false);
  for (int he = 0; he < static_cast<int>(dcel.halfEdges.size()); ++he)
  {
    const HalfEdge &e = dcel.halfEdges[static_cast<std::size_t>(he)];
    af.incident[static_cast<std::size_t>(e.origin)].push_back(he);
    if (e.wall) // оба конца wall-ребра — узлы стены (барьер для k-ring)
    {
      af.wallNode[static_cast<std::size_t>(e.origin)] = true;
      af.wallNode[static_cast<std::size_t>(halfEdgeDest(dcel, he))] = true;
    }
  }
  af.vgrad = vertexGrads(tin, dcel, af.grads, af.incident);
  if (params.tension)
  {
    tensionGradients(tin, af.vgrad); // ужать градиенты против CT-звона (anti-overshoot), C1 сохраняется
  }
  return af;
}

double anisoEstimateAt(const TinField &tin, const Dcel &dcel, const AnisoField &af, int face, Point q)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const std::array<int, 3> corner = {t.a, t.b, t.c};
  for (const int v : corner) // hard-pin в исходной вершине (originals-exact)
  {
    if (tin.ct.mesh.vertices[static_cast<std::size_t>(v)] == q)
    {
      return tin.depth[static_cast<std::size_t>(v)];
    }
  }
  if (af.params.method == SurfaceMethod::TangentBlend)
  {
    return tangentBlendAt(tin, af, face, q);
  }
  if (af.params.method == SurfaceMethod::CloughTocher)
  {
    return cloughTocherAt(tin, af.vgrad, face, q); // градиенты уже натянуты (anti-overshoot) в buildAnisoField
  }
  return mlsC0At(tin, dcel, af, face, q);
}

} // namespace leadline
