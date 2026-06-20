#include "interpolate/aniso_estimator.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <optional>
#include <set>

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

// Косинус/синус направления структуры в грани (по её градиенту) + анизотропия a(coherence).
struct Steer
{
  double cosT;
  double sinT;
  double invA2; // 1/a²; вдоль структуры (perp к градиенту) ядро тянется дальше
  double h;     // полоса ядра ≈ средняя длина ребра грани
  double coh; // когерентность грани: вес блендинга MLS↔наив (c→0 ⇒ ровно наив)
};

Steer faceSteer(const TinField &tin, const AnisoField &af, int face)
{
  const FaceSlope &g = af.grads[static_cast<std::size_t>(face)];
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const auto &v = tin.ct.mesh.vertices;
  const double cAvg =
      (af.dirs[static_cast<std::size_t>(t.a)].coherence + af.dirs[static_cast<std::size_t>(t.b)].coherence +
       af.dirs[static_cast<std::size_t>(t.c)].coherence) /
      3.0;
  const double h = (dist(v[static_cast<std::size_t>(t.a)], v[static_cast<std::size_t>(t.b)]) +
                    dist(v[static_cast<std::size_t>(t.b)], v[static_cast<std::size_t>(t.c)]) +
                    dist(v[static_cast<std::size_t>(t.c)], v[static_cast<std::size_t>(t.a)])) /
                   3.0;
  const double mag = std::sqrt(g.dzdx * g.dzdx + g.dzdy * g.dzdy);
  if (mag == 0.0) // плоская грань -> изотропно, и нет направления -> бленд к наиву нулевой
  {
    return Steer{1.0, 0.0, 1.0, h, 0.0};
  }
  const double a = 1.0 + (af.params.aMax - 1.0) * cAvg;
  return Steer{g.dzdx / mag, g.dzdy / mag, 1.0 / (a * a), h, cAvg};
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

} // namespace

std::vector<int> kRingNodes(const AnisoField &af, const Dcel &dcel, const std::array<int, 3> &seeds, int k)
{
  std::set<int> seen(seeds.begin(), seeds.end());
  std::vector<int> frontier(seeds.begin(), seeds.end());
  for (int hop = 0; hop < k; ++hop)
  {
    std::vector<int> next;
    for (const int u : frontier)
    {
      for (const int he : af.incident[static_cast<std::size_t>(u)])
      {
        if (dcel.halfEdges[static_cast<std::size_t>(he)].wall)
        {
          continue;
        }
        const int w = halfEdgeDest(dcel, he);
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
  for (int he = 0; he < static_cast<int>(dcel.halfEdges.size()); ++he)
  {
    af.incident[static_cast<std::size_t>(dcel.halfEdges[static_cast<std::size_t>(he)].origin)].push_back(he);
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
  const double naive = baryDepth(tin, face, q);
  const Steer s = faceSteer(tin, af, face);
  const std::vector<int> nodes = kRingNodes(af, dcel, corner, af.params.kRing);
  const std::optional<double> mls = mlsQuad(tin, nodes, s, q);
  if (!mls) // мало узлов / вырождение -> наивная P1
  {
    return naive;
  }
  double lo = tin.depth[static_cast<std::size_t>(nodes.front())];
  double hi = lo;
  for (const int v : nodes) // кламп к диапазону k-ring: канал может углубляться, но не экстраполировать
  {
    lo = std::min(lo, tin.depth[static_cast<std::size_t>(v)]);
    hi = std::max(hi, tin.depth[static_cast<std::size_t>(v)]);
  }
  const double clamped = std::min(hi, std::max(lo, *mls));
  return naive + s.coh * (clamped - naive); // бленд по когерентности: нет направления -> ровно наив
}

} // namespace leadline
