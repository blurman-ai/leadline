#include "interpolate/aniso_estimator.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <optional>
#include <set>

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

// Узлы в пределах k хопов по сетке от seeds, НЕ пересекая стенные рёбра (поддержка обрывается на стене).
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

using Mat6 = std::array<std::array<double, 6>, 6>;
using Vec6 = std::array<double, 6>;

// Квадратичный базис в локальных (масштабированных на h) координатах с центром в q.
Vec6 quadBasis(double sx, double sy) { return Vec6{1.0, sx, sy, sx * sx, sx * sy, sy * sy}; }

// Прямой ход Гаусса с частичным выбором; false если плохо обусловлена (caller -> P1).
bool forwardEliminate(Mat6 &m, Vec6 &b)
{
  for (std::size_t col = 0; col < 6; ++col)
  {
    std::size_t piv = col;
    for (std::size_t r = col + 1; r < 6; ++r)
    {
      if (std::fabs(m[r][col]) > std::fabs(m[piv][col]))
      {
        piv = r;
      }
    }
    if (std::fabs(m[piv][col]) < 1e-10) // LSQ-кондиционирование (мало узлов/коллинеарность), не гео-эпсилон
    {
      return false;
    }
    std::swap(m[piv], m[col]);
    std::swap(b[piv], b[col]);
    for (std::size_t r = col + 1; r < 6; ++r)
    {
      const double fr = m[r][col] / m[col][col];
      for (std::size_t c = col; c < 6; ++c)
      {
        m[r][c] -= fr * m[col][c];
      }
      b[r] -= fr * b[col];
    }
  }
  return true;
}

bool solveGauss(Mat6 &m, Vec6 &b, Vec6 &x)
{
  if (!forwardEliminate(m, b))
  {
    return false;
  }
  for (int row = 5; row >= 0; --row)
  {
    const std::size_t r = static_cast<std::size_t>(row);
    double sum = b[r];
    for (std::size_t c = r + 1; c < 6; ++c)
    {
      sum -= m[r][c] * x[c];
    }
    x[r] = sum / m[r][r];
  }
  return true;
}

// Анизотропный квадратичный MLS: фит по k-ring со steered-весами; значение в q = константный коэф.
// nullopt при <6 узлах или вырождении (caller падает на P1).
std::optional<double> mlsQuad(const TinField &tin, const std::vector<int> &nodes, const Steer &s, Point q)
{
  if (nodes.size() < 6)
  {
    return std::nullopt;
  }
  Mat6 m{};
  Vec6 b{};
  for (const int v : nodes)
  {
    const Point &p = tin.ct.mesh.vertices[static_cast<std::size_t>(v)];
    const double w = steeredWeight(s, p, q);
    const Vec6 phi = quadBasis(static_cast<double>(p.x - q.x) / s.h, static_cast<double>(p.y - q.y) / s.h);
    const double z = tin.depth[static_cast<std::size_t>(v)];
    for (std::size_t i = 0; i < 6; ++i)
    {
      for (std::size_t k = 0; k < 6; ++k)
      {
        m[i][k] += w * phi[i] * phi[k];
      }
      b[i] += w * z * phi[i];
    }
  }
  Vec6 c{};
  return solveGauss(m, b, c) ? std::optional<double>(c[0]) : std::nullopt;
}

} // namespace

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
