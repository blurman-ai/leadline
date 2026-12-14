#include "interpolate/aniso_estimator.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <optional>
#include <set>
#include <utility>

#include "dcel_ops.h"
#include "interpolate/clough_tocher.h"
#include "interpolate/local_quad.h"
#include "interpolate/sample.h"

namespace leadline
{

namespace
{

// Estimation context: bundle of inputs to avoid dragging (tin,dcel,af) through signatures (≤5 args).
struct Est
{
  const TinField &tin;
  const Dcel &dcel;
  const AnisoField &af;
};

// Cosine/sine of structure direction + anisotropy a(coherence). Tied to ONE vertex, not to
// face, — hence continuity across edges.
struct Steer
{
  double cosT;
  double sinT;
  double invA2;           // 1/a²; along structure (perp to gradient) kernel stretches further
  double h;               // kernel bandwidth ≈ average length of incident edge of vertex
  double coh;             // coherence of vertex: weight of MLS↔naive correction (c→0 ⇒ exactly naive)
  bool decluster = false; // params.declusterStencil, carried to the fit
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

// Steer from per-vertex structure tensor (af.dirs[v]). theta — dominant eigenvector of gradient
// field (≈ direction of steepest descent); kernel stretches across it — along structure.
Steer vertexSteer(const Est &e, int v)
{
  const DirectionField &d = e.af.dirs[static_cast<std::size_t>(v)];
  const bool haveLocal =
      static_cast<std::size_t>(v) < e.af.hLocal.size() && e.af.hLocal[static_cast<std::size_t>(v)] > 0.0;
  const double hBase = haveLocal ? e.af.hLocal[static_cast<std::size_t>(v)] : meanIncidentLen(e, v);
  const double h = hBase * (e.af.params.hScale > 0.0 ? e.af.params.hScale : 1.0);
  if (d.coherence == 0.0) // no direction → isotropic, correction zero
  {
    return Steer{1.0, 0.0, 1.0, h, 0.0};
  }
  const double a = 1.0 + (e.af.params.aMax - 1.0) * d.coherence;
  return Steer{std::cos(d.theta), std::sin(d.theta), 1.0 / (a * a), h, d.coherence, e.af.params.declusterStencil};
}

// Cell declustering (Journel 1983; GSLIB): weight of node i is divided by the number of stencil
// nodes within h/2 of it — a dense contour chain counts as one curve, a lone sounding keeps its vote.
void declusterWeights(const TinField &tin, const std::vector<int> &nodes, double h, std::vector<double> &w)
{
  const std::vector<Point> &vp = tin.ct.mesh.vertices;
  const double r2 = 0.25 * h * h;
  for (std::size_t i = 0; i < nodes.size(); ++i)
  {
    int m = 0;
    for (std::size_t j = 0; j < nodes.size(); ++j)
    {
      const double dx =
          static_cast<double>(vp[static_cast<std::size_t>(nodes[j])].x - vp[static_cast<std::size_t>(nodes[i])].x);
      const double dy =
          static_cast<double>(vp[static_cast<std::size_t>(nodes[j])].y - vp[static_cast<std::size_t>(nodes[i])].y);
      m += (dx * dx + dy * dy <= r2) ? 1 : 0;
    }
    w[i] /= static_cast<double>(m); // m >= 1 (self)
  }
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

// Anisotropic quadratic MLS: overall fit over k-ring with steered weights; value at q = coefficient a.
std::optional<double> mlsQuad(const TinField &tin, const std::vector<int> &nodes, const Steer &s, Point q)
{
  std::vector<double> w;
  w.reserve(nodes.size());
  for (const int v : nodes)
  {
    w.push_back(steeredWeight(s, tin.ct.mesh.vertices[static_cast<std::size_t>(v)], q));
  }
  if (s.decluster)
  {
    declusterWeights(tin, nodes, s.h, w);
  }
  const std::optional<std::array<double, 6>> c = fitLocalQuad(tin, nodes, w, q, s.h);
  return c ? std::optional<double>((*c)[0]) : std::nullopt;
}

std::pair<double, double> nodeRange(const TinField &tin, const std::vector<int> &nodes)
{
  double lo = tin.depth[static_cast<std::size_t>(nodes.front())];
  double hi = lo;
  for (const int v : nodes) // channel may deepen, but not extrapolate beyond k-ring
  {
    lo = std::min(lo, tin.depth[static_cast<std::size_t>(v)]);
    hi = std::max(hi, tin.depth[static_cast<std::size_t>(v)]);
  }
  return {lo, hi};
}

// Trace writers (117 introspection): fill CornerTrace from the SAME values vertexCorrection computes,
// out-of-line only so the estimator stays under the complexity budget — not a second code path.
void traceSteer(CornerTrace *tr, int v, const Steer &s, int ringNodes)
{
  tr->vertex = v;
  tr->coh = s.coh;
  tr->h = s.h;
  tr->ringNodes = ringNodes;
}

void traceMlsResult(CornerTrace *tr, const std::pair<double, double> &r, double raw, double clamped)
{
  tr->ringLo = r.first;
  tr->ringHi = r.second;
  tr->haveMls = true;
  tr->mlsRaw = raw;
  tr->mlsClamped = clamped;
}

// Correction to naive from ONE vertex v, computed at q: coh·(clamp(mls) − naive). Depends only on
// v and q (not face) → on shared edge matches from both sides. tr (optional, 117): fills the
// introspection fields from the SAME values this computation uses — no second code path.
double vertexCorrection(const Est &e, int v, double naive, Point q, CornerTrace *tr)
{
  const Steer s = vertexSteer(e, v);
  if (s.coh == 0.0)
  {
    if (tr)
    {
      traceSteer(tr, v, s, 0);
    }
    return 0.0;
  }
  const std::array<int, 3> seeds = {v, v, v};
  const std::vector<int> nodes = kRingNodes(e.af, e.dcel, seeds, e.af.params.kRing, /*blockWalls=*/true);
  const std::optional<double> mls = mlsQuad(e.tin, nodes, s, q);
  if (tr)
  {
    traceSteer(tr, v, s, static_cast<int>(nodes.size()));
  }
  if (!mls) // few nodes / degeneracy → no correction
  {
    return 0.0;
  }
  const std::pair<double, double> r = nodeRange(e.tin, nodes);
  const double clamped = std::min(r.second, std::max(r.first, *mls));
  if (tr)
  {
    traceMlsResult(tr, r, *mls, clamped);
  }
  return s.coh * (clamped - naive);
}

double det2d(const Point &a, const Point &b, const Point &c)
{
  return static_cast<double>(b.x - a.x) * static_cast<double>(c.y - a.y) -
         static_cast<double>(b.y - a.y) * static_cast<double>(c.x - a.x);
}

// Barycentric weights of q in face (double — blending weights, not predicate). On edge weight of "foreign"
// vertex = 0, remaining two match from both faces → correction continuity.
std::array<double, 3> baryW(const TinField &tin, int face, Point q)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const Point &a = tin.ct.mesh.vertices[static_cast<std::size_t>(t.a)];
  const Point &b = tin.ct.mesh.vertices[static_cast<std::size_t>(t.b)];
  const Point &c = tin.ct.mesh.vertices[static_cast<std::size_t>(t.c)];
  const double inv = 1.0 / det2d(a, b, c);
  return {det2d(q, b, c) * inv, det2d(a, q, c) * inv, det2d(a, b, q) * inv};
}

// Normal equations 2×2 for least-squares plane over 1-ring: Σ Δp Δpᵀ and Σ Δz Δp over NON-wall neighbors.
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
      continue; // don't blend through wall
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

// Least-squares gradient (fit z_i−z_v ≈ g·(p_i−p_v)); nullopt for <2 neighbors / degeneracy. grid-units.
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

// Fallback: average of gradients of incident NON-wall faces.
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

// Per-vertex z-gradient: least-squares plane over 1-ring; fallback — average of faces.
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

// per-vertex MLS correction, barycentric blend (C0). naive + Σ λ_i·corr_i. tr optional (117).
double mlsC0At(const Est &e, int face, Point q, AnisoTrace *tr)
{
  const Triangle &t = e.tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const std::array<int, 3> corner = {t.a, t.b, t.c};
  const double naive = baryDepth(e.tin, face, q);
  const std::array<double, 3> w = baryW(e.tin, face, q);
  double corr = 0.0;
  for (std::size_t i = 0; i < 3; ++i) // blend per-vertex corrections → C0 across edges
  {
    CornerTrace *ct = tr ? &tr->corner[i] : nullptr;
    const double ci = vertexCorrection(e, corner[i], naive, q, ct);
    if (ct)
    {
      ct->baryW = w[i];
      ct->contribution = w[i] * ci;
    }
    corr += w[i] * ci;
  }
  if (tr)
  {
    tr->naive = naive;
    tr->estimate = naive + corr;
  }
  return naive + corr;
}

// Blend of tangent planes at vertices: Σ λ_i (z_i + g_i·(q−p_i)). Interpolates vertices exactly
// (λ_i=1 → z_i), reproduces gradient; C0 across edges, but gradient-consistent (measure on ruler).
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

// Does face ring (for tension): CT control points (Bezier convex hull) escape
// [min,max] of corner depths by more than eps. Exact, no sampling holes. FLAT/near-flat faces
// (corner range < kFlatRange) do NOT tighten: isobath does not pass through them (corners don't cross contour),
// their ringing doesn't harm bracket, and forcing → lose smoothness and get faceted edges.
bool faceRings(const TinField &tin, const std::vector<std::array<double, 2>> &vg, int face, double eps)
{
  constexpr double kFlatRange = 0.5; // m: face "flat" → ringing normal, don't tighten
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

// Per-vertex gradient tension against ringing: while ringing faces exist — halve gradients of their VERTICES.
// Gradient reduction does NOT increase ringing anywhere → converges monotonically (worst case — linear
// P1, no ringing). Per-vertex (common factor for all faces at vertex) → C1 preserved, no clamp-plateaus.
void tensionGradients(const TinField &tin, std::vector<std::array<double, 2>> &vg)
{
  const std::vector<Triangle> &tris = tin.ct.mesh.triangles;
  for (int iter = 0; iter < 24; ++iter) // 2^-24 → ≈linear: convergence guaranteed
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

// Depth-stencil fence (blockWalls=true): wall edges/nodes (054/§59) and land behind the level-0
// coastline (130) are impassable — the stencil must not pull elevations across a charted boundary.
struct StencilFence
{
  const AnisoField *af = nullptr;
  bool haveWall = false;
  bool haveLand = false;

  bool blocked(const Dcel &dcel, int he, int w) const
  {
    if (dcel.halfEdges[static_cast<std::size_t>(he)].wall)
    {
      return true;
    }
    return (haveWall && af->wallNode[static_cast<std::size_t>(w)]) ||
           (haveLand && af->landNode[static_cast<std::size_t>(w)]);
  }
};

StencilFence makeFence(const AnisoField &af, bool blockWalls)
{
  StencilFence fence;
  fence.af = &af;
  fence.haveWall = blockWalls && !af.wallNode.empty();
  fence.haveLand = blockWalls && !af.landNode.empty();
  return fence;
}

std::vector<int> kRingNodes(const AnisoField &af, const Dcel &dcel, const std::array<int, 3> &seeds, int k,
                            bool blockWalls)
{
  std::set<int> seen(seeds.begin(), seeds.end());
  std::vector<int> frontier(seen.begin(), seen.end());
  const StencilFence fence = makeFence(af, blockWalls);
  for (int hop = 0; hop < k; ++hop)
  {
    std::vector<int> next;
    for (const int u : frontier)
    {
      for (const int he : af.incident[static_cast<std::size_t>(u)])
      {
        const int w = halfEdgeDest(dcel, he);
        if (fence.blocked(dcel, he, w))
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

AnisoField buildAnisoField(const TinField &tin, const Dcel &dcel, const AnisoParams &params)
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
    if (e.wall) // both ends of wall-edge — wall nodes (barrier for k-ring)
    {
      af.wallNode[static_cast<std::size_t>(e.origin)] = true;
      af.wallNode[static_cast<std::size_t>(halfEdgeDest(dcel, he))] = true;
    }
  }
  af.vgrad = vertexGrads(tin, dcel, af.grads, af.incident);
  af.landNode.assign(tin.ct.mesh.vertices.size(), false);
  for (std::size_t v = 0; v < tin.depth.size(); ++v) // land = elevation above datum (130 barrier)
  {
    af.landNode[v] = tin.depth[v] < 0.0;
  }
  if (params.tension)
  {
    tensionGradients(tin, af.vgrad); // reduce gradients against CT-ringing (anti-overshoot), C1 preserved
  }
  return af;
}

double anisoEstimateAt(const TinField &tin, const Dcel &dcel, const AnisoField &af, int face, Point q)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const std::array<int, 3> corner = {t.a, t.b, t.c};
  for (const int v : corner) // hard-pin at original vertex (originals-exact)
  {
    if (tin.ct.mesh.vertices[static_cast<std::size_t>(v)] == q)
    {
      return tin.depth[static_cast<std::size_t>(v)];
    }
  }
  // Case-2 contract made EXACT (author's case-1/case-2 ruling; isobath eye 2026-07-11): on a flat
  // face the field is silent — returns the level itself, not level±ε. The ε-wobble had no rmse
  // value (117: flats harm ~0) but turned mid-level isobaths into phantom-island confetti on flats.
  if (tin.depth[static_cast<std::size_t>(t.a)] == tin.depth[static_cast<std::size_t>(t.b)] &&
      tin.depth[static_cast<std::size_t>(t.a)] == tin.depth[static_cast<std::size_t>(t.c)])
  {
    return tin.depth[static_cast<std::size_t>(t.a)];
  }
  if (af.params.method == SurfaceMethod::TangentBlend)
  {
    return tangentBlendAt(tin, af, face, q);
  }
  if (af.params.method == SurfaceMethod::CloughTocher)
  {
    return cloughTocherAt(tin, af.vgrad, face, q); // gradients already tensioned (anti-overshoot) in buildAnisoField
  }
  return mlsC0At(Est{tin, dcel, af}, face, q, nullptr);
}

AnisoTrace anisoEstimateTrace(const TinField &tin, const Dcel &dcel, const AnisoField &af, int face, Point q)
{
  AnisoTrace tr;
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  for (const int v : {t.a, t.b, t.c}) // hard-pin case mirrors anisoEstimateAt
  {
    if (tin.ct.mesh.vertices[static_cast<std::size_t>(v)] == q)
    {
      tr.naive = tr.estimate = tin.depth[static_cast<std::size_t>(v)];
      return tr;
    }
  }
  if (tin.depth[static_cast<std::size_t>(t.a)] == tin.depth[static_cast<std::size_t>(t.b)] &&
      tin.depth[static_cast<std::size_t>(t.a)] == tin.depth[static_cast<std::size_t>(t.c)])
  {
    tr.naive = tr.estimate = tin.depth[static_cast<std::size_t>(t.a)]; // flat silence mirrors anisoEstimateAt
    return tr;
  }
  (void)mlsC0At(Est{tin, dcel, af}, face, q, &tr);
  return tr;
}

} // namespace leadline
