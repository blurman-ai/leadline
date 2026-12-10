#include "interpolate/tension_surface.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <utility>
#include <vector>

#include "cdt.h"
#include "dcel.h"
#include "geomorph/bank_pit.h"
#include "geomorph/segment_index.h"
#include "geomorph/skeleton.h"
#include "interpolate/closed_contour_guide.h"
#include "interpolate/depare_index.h"
#include "interpolate/sample.h"
#include "interpolate/strip_common.h"
#include "land_mask.h"
#include "log.h"
#include "predicates.h"
#include "quantizer.h"

namespace leadline
{

namespace
{

using GridKey = strip_detail::GridKey;

struct WorldTri
{
  double ax = 0.0, ay = 0.0;
  double bx = 0.0, by = 0.0;
  double cx = 0.0, cy = 0.0;
};

WorldTri worldTriOf(const Triangle &t, const std::vector<Point> &verts, const Quantizer &q)
{
  return WorldTri{q.toWorldX(verts[t.a].x), q.toWorldY(verts[t.a].y), q.toWorldX(verts[t.b].x),
                  q.toWorldY(verts[t.b].y), q.toWorldX(verts[t.c].x), q.toWorldY(verts[t.c].y)};
}

double worldTriArea(const WorldTri &w)
{
  return 0.5 * std::abs((w.bx - w.ax) * (w.cy - w.ay) - (w.cx - w.ax) * (w.by - w.ay));
}

struct DensityField
{
  double cellM = 2000.0;
  std::map<GridKey, int> counts;
};

DensityField buildDensityField(const std::vector<Point> &origNodes, const Quantizer &q, double linkM)
{
  DensityField df;
  df.cellM = std::max(20.0 * linkM, 2000.0);
  for (const Point &p : origNodes)
  {
    const auto cx = static_cast<std::int64_t>(std::floor(q.toWorldX(p.x) / df.cellM));
    const auto cy = static_cast<std::int64_t>(std::floor(q.toWorldY(p.y) / df.cellM));
    ++df.counts[{cx, cy}];
  }
  return df;
}

double faceTargetSpacingM(const DensityField &df, const WorldTri &w, double zMean, const TensionSurfaceParams &p)
{
  const double wx = (w.ax + w.bx + w.cx) / 3.0;
  const double wy = (w.ay + w.by + w.cy) / 3.0;
  const auto it = df.counts.find(
      {static_cast<std::int64_t>(std::floor(wx / df.cellM)), static_cast<std::int64_t>(std::floor(wy / df.cellM))});
  const int cnt = it != df.counts.end() ? std::max(1, it->second) : 1;
  double h = std::sqrt((df.cellM * df.cellM) / static_cast<double>(cnt)) / std::max(1.0, p.densityFactor);
  h *= (zMean <= 50.0) ? 0.85 : ((zMean > 200.0) ? 1.25 : 1.0);
  return std::clamp(h, p.minSpacingM, p.maxSpacingM);
}

struct FreeSeed
{
  Point pos;
  double zP1 = 0.0;
};

double faceTargetH(const TinField &tin, std::size_t f, const DensityField &df, const Quantizer &q,
                   const TensionSurfaceParams &p)
{
  const Triangle &t = tin.ct.mesh.triangles[f];
  const WorldTri wt = worldTriOf(t, tin.ct.mesh.vertices, q);
  return faceTargetSpacingM(df, wt, (tin.depth[t.a] + tin.depth[t.b] + tin.depth[t.c]) / 3.0, p);
}

double estimateScaleFactor(const TinField &tin, const std::vector<bool> &land, const DensityField &df,
                           const Quantizer &q, const TensionSurfaceParams &p)
{
  double est = 0.0;
  for (std::size_t f = 0; f < tin.ct.mesh.triangles.size(); ++f)
  {
    if (!land[f])
    {
      const double h = faceTargetH(tin, f, df, q, p);
      const double area = worldTriArea(worldTriOf(tin.ct.mesh.triangles[f], tin.ct.mesh.vertices, q));
      if (area > 0.6 * h * h)
      {
        est += area / (0.8660254 * h * h);
      }
    }
  }
  return (p.maxFreeNodes > 0 && est > static_cast<double>(p.maxFreeNodes))
             ? std::sqrt(est / static_cast<double>(p.maxFreeNodes))
             : 1.0;
}

bool farFromCorners(const Point &p, const P1Triangle &tri, const Quantizer &q, double minClearM)
{
  const double dA = strip_detail::worldLen(q, p.x - tri.a.x, p.y - tri.a.y);
  const double dB = strip_detail::worldLen(q, p.x - tri.b.x, p.y - tri.b.y);
  const double dC = strip_detail::worldLen(q, p.x - tri.c.x, p.y - tri.c.y);
  return std::min({dA, dB, dC}) >= minClearM;
}

// Horizontal scanline x-interval [xLo, xHi] of world triangle w at y = wy (avoids O(bbox) waste on slivers).
bool scanlineSpan(const WorldTri &w, double wy, double &xLo, double &xHi)
{
  xLo = std::numeric_limits<double>::infinity();
  xHi = -std::numeric_limits<double>::infinity();
  const std::array<std::array<double, 4>, 3> edges = {
      {{w.ax, w.ay, w.bx, w.by}, {w.bx, w.by, w.cx, w.cy}, {w.cx, w.cy, w.ax, w.ay}}};
  for (const auto &e : edges)
  {
    const double y0 = e[1];
    const double y1 = e[3];
    if ((wy >= y0 && wy <= y1) || (wy >= y1 && wy <= y0))
    {
      const double x = (std::abs(y1 - y0) > 1e-12) ? (e[0] + (wy - y0) * (e[2] - e[0]) / (y1 - y0)) : e[0];
      xLo = std::min(xLo, x);
      xHi = std::max(xHi, x);
    }
  }
  return xLo <= xHi;
}

struct SeedCtx
{
  const Quantizer *q = nullptr;
  std::set<GridKey> *taken = nullptr;
  std::vector<FreeSeed> *out = nullptr;
};

void seedFaceHex(const P1Triangle &tri, const WorldTri &wt, double h, SeedCtx &ctx)
{
  const double dy = h * 0.8660254037844386;
  const auto r0 = static_cast<std::int64_t>(std::floor(std::min({wt.ay, wt.by, wt.cy}) / dy));
  const auto r1 = static_cast<std::int64_t>(std::ceil(std::max({wt.ay, wt.by, wt.cy}) / dy));
  for (std::int64_t r = r0; r <= r1; ++r)
  {
    const double wy = static_cast<double>(r) * dy;
    double xLo = 0.0;
    double xHi = 0.0;
    if (!scanlineSpan(wt, wy, xLo, xHi))
    {
      continue;
    }
    const double shift = (r & 1) != 0 ? 0.5 * h : 0.0;
    const auto c0 = static_cast<std::int64_t>(std::floor((xLo - shift) / h));
    const auto c1 = static_cast<std::int64_t>(std::ceil((xHi - shift) / h));
    for (std::int64_t c = c0; c <= c1; ++c)
    {
      const Point pt = ctx.q->toGrid(static_cast<double>(c) * h + shift, wy);
      if (strictlyInsideTriangle(tri.a, tri.b, tri.c, pt) && farFromCorners(pt, tri, *ctx.q, 0.38 * h) &&
          ctx.taken->insert({pt.x, pt.y}).second)
      {
        ctx.out->push_back(FreeSeed{pt, baryDepth(tri, pt)});
      }
    }
  }
}

std::vector<FreeSeed> seedWaterFreeNodes(const TinField &baseTin, const std::vector<bool> &land, const DensityField &df,
                                         const Quantizer &q, const TensionSurfaceParams &p)
{
  const double scaleUp = estimateScaleFactor(baseTin, land, df, q, p);
  std::set<GridKey> taken = strip_detail::nodeKeySet(baseTin.ct.mesh.vertices);
  std::vector<FreeSeed> seeds;
  SeedCtx ctx{&q, &taken, &seeds};
  const auto &verts = baseTin.ct.mesh.vertices;
  for (std::size_t f = 0; f < baseTin.ct.mesh.triangles.size(); ++f)
  {
    if (land[f])
    {
      continue;
    }
    const Triangle &t = baseTin.ct.mesh.triangles[f];
    const double h = faceTargetH(baseTin, f, df, q, p) * scaleUp;
    if (strip_detail::triMeanEdgeM(verts[t.a], verts[t.b], verts[t.c], q) > 1.15 * h)
    {
      const P1Triangle tri{verts[t.a],         verts[t.b],         verts[t.c],
                           baseTin.depth[t.a], baseTin.depth[t.b], baseTin.depth[t.c]};
      seedFaceHex(tri, worldTriOf(t, verts, q), h, ctx);
    }
  }
  return seeds;
}

bool insideStarKernel(const std::vector<Point> &verts, const std::vector<Triangle> &tris,
                      const std::vector<int> &incFaces, int v, const Point &cand)
{
  for (int f : incFaces)
  {
    const Triangle &t = tris[static_cast<std::size_t>(f)];
    const int b = (t.a == v) ? t.b : ((t.b == v) ? t.c : t.a);
    const int c = (t.a == v) ? t.c : ((t.b == v) ? t.a : t.b);
    if (orient2d(verts[static_cast<std::size_t>(b)], verts[static_cast<std::size_t>(c)], cand) <= 0)
    {
      return false;
    }
  }
  return true;
}

std::optional<Point> odtTargetForVertex(const std::vector<Point> &nodes, const std::vector<Triangle> &tris,
                                        const std::vector<int> &incFaces, const Quantizer &q)
{
  double ax = 0.0;
  double ay = 0.0;
  double wSum = 0.0;
  for (int f : incFaces)
  {
    const WorldTri w = worldTriOf(tris[static_cast<std::size_t>(f)], nodes, q);
    const double area = worldTriArea(w);
    ax += area * (w.ax + w.bx + w.cx) / 3.0;
    ay += area * (w.ay + w.by + w.cy) / 3.0;
    wSum += area;
  }
  return wSum > 0.0 ? std::optional<Point>(q.toGrid(ax / wSum, ay / wSum)) : std::nullopt;
}

std::vector<std::vector<int>> freeVertexIncidence(const std::vector<Triangle> &tris, std::size_t nVerts, int origN)
{
  std::vector<std::vector<int>> inc(nVerts);
  for (std::size_t f = 0; f < tris.size(); ++f)
  {
    for (int v : {tris[f].a, tris[f].b, tris[f].c})
    {
      if (v >= origN)
      {
        inc[static_cast<std::size_t>(v)].push_back(static_cast<int>(f));
      }
    }
  }
  return inc;
}

void odtRelaxStep(CdtInput &io, int origN, const Quantizer &q)
{
  const ConstrainedTriangulation ct = delaunayConstrained(io.nodes, io.constraints);
  const std::vector<std::vector<int>> inc = freeVertexIncidence(ct.mesh.triangles, io.nodes.size(), origN);
  std::set<GridKey> taken = strip_detail::nodeKeySet(io.nodes);
  for (std::size_t v = static_cast<std::size_t>(origN); v < io.nodes.size(); ++v)
  {
    if (inc[v].size() < 3)
    {
      continue;
    }
    const std::optional<Point> cand = odtTargetForVertex(io.nodes, ct.mesh.triangles, inc[v], q);
    if (cand.has_value() && *cand != io.nodes[v] && taken.count({cand->x, cand->y}) == 0 &&
        insideStarKernel(io.nodes, ct.mesh.triangles, inc[v], static_cast<int>(v), *cand))
    {
      taken.erase({io.nodes[v].x, io.nodes[v].y});
      taken.insert({cand->x, cand->y});
      io.nodes[v] = *cand;
    }
  }
}

struct CotanGraph
{
  struct Edge
  {
    int u = 0;
    int v = 0;
    double w = 0.0;
  };
  std::vector<Edge> edges;
  std::vector<double> rowSum;
  std::vector<double> invMass;
  double medianEdgeM = 100.0;
};

double positiveHalfCot(double ux, double uy, double vx, double vy)
{
  const double dot = ux * vx + uy * vy;
  const double cross = std::abs(ux * vy - uy * vx);
  return std::clamp(0.5 * dot / std::max(cross, 1e-9), 1e-5, 1e3);
}

void accumulateFaceCotan(const Triangle &t, const WorldTri &w, std::vector<double> &mass,
                         std::map<std::pair<int, int>, double> &edgeW)
{
  const double thirdArea = worldTriArea(w) / 3.0;
  mass[t.a] += thirdArea;
  mass[t.b] += thirdArea;
  mass[t.c] += thirdArea;
  const std::array<std::tuple<int, int, double>, 3> eList = {{
      {t.b, t.c, positiveHalfCot(w.bx - w.ax, w.by - w.ay, w.cx - w.ax, w.cy - w.ay)},
      {t.c, t.a, positiveHalfCot(w.ax - w.bx, w.ay - w.by, w.cx - w.bx, w.cy - w.by)},
      {t.a, t.b, positiveHalfCot(w.ax - w.cx, w.ay - w.cy, w.bx - w.cx, w.by - w.cy)},
  }};
  for (const auto &[u0, v0, wt] : eList)
  {
    edgeW[{std::min(u0, v0), std::max(u0, v0)}] += wt;
  }
}

void finalizeCotanGraph(const std::map<std::pair<int, int>, double> &edgeW, const std::vector<double> &mass,
                        const std::vector<Point> &verts, const Quantizer &q, CotanGraph &g)
{
  g.edges.reserve(edgeW.size());
  std::vector<double> edgeLens;
  edgeLens.reserve(edgeW.size());
  for (const auto &[kv, w] : edgeW)
  {
    g.edges.push_back(CotanGraph::Edge{kv.first, kv.second, w});
    g.rowSum[kv.first] += w;
    g.rowSum[kv.second] += w;
    edgeLens.push_back(
        strip_detail::worldLen(q, verts[kv.first].x - verts[kv.second].x, verts[kv.first].y - verts[kv.second].y));
  }
  g.invMass.resize(mass.size(), 1.0);
  for (std::size_t i = 0; i < mass.size(); ++i)
  {
    g.invMass[i] = 1.0 / std::max(mass[i], 1.0);
  }
  if (!edgeLens.empty())
  {
    std::nth_element(edgeLens.begin(), edgeLens.begin() + static_cast<std::ptrdiff_t>(edgeLens.size() / 2),
                     edgeLens.end());
    g.medianEdgeM = std::max(1.0, edgeLens[edgeLens.size() / 2]);
  }
}

CotanGraph buildCotanGraph(const TinField &tin, const std::vector<bool> &land, const Quantizer &q)
{
  const std::size_t n = tin.ct.mesh.vertices.size();
  CotanGraph g;
  g.rowSum.assign(n, 0.0);
  std::vector<double> mass(n, 0.0);
  std::map<std::pair<int, int>, double> edgeW;
  for (std::size_t f = 0; f < tin.ct.mesh.triangles.size(); ++f)
  {
    if (!land[f])
    {
      const Triangle &t = tin.ct.mesh.triangles[f];
      accumulateFaceCotan(t, worldTriOf(t, tin.ct.mesh.vertices, q), mass, edgeW);
    }
  }
  finalizeCotanGraph(edgeW, mass, tin.ct.mesh.vertices, q, g);
  return g;
}

void applyLcot(const CotanGraph &g, const std::vector<double> &x, std::vector<double> &out)
{
  out.resize(x.size());
  for (std::size_t i = 0; i < x.size(); ++i)
  {
    out[i] = g.rowSum[i] * x[i];
  }
  for (const CotanGraph::Edge &e : g.edges)
  {
    out[e.u] -= e.w * x[e.v];
    out[e.v] -= e.w * x[e.u];
  }
}

void harmonicWarmStart(const CotanGraph &g, int origN, int iters, std::vector<double> &z)
{
  std::vector<double> num(z.size(), 0.0);
  for (int it = 0; it < iters; ++it)
  {
    std::fill(num.begin(), num.end(), 0.0);
    for (const CotanGraph::Edge &e : g.edges)
    {
      num[e.u] += e.w * z[e.v];
      num[e.v] += e.w * z[e.u];
    }
    for (std::size_t i = static_cast<std::size_t>(origN); i < z.size(); ++i)
    {
      if (g.rowSum[i] > 1e-12)
      {
        z[i] = num[i] / g.rowSum[i];
      }
    }
  }
}

struct PcgWork
{
  const CotanGraph *g = nullptr;
  const std::vector<bool> *zeroCurv = nullptr;
  const std::vector<double> *diagPen = nullptr;
  int origN = 0;
  double epsHarm = 0.0;
  std::vector<double> lv;
  std::vector<double> scaled;
};

void applyTensionH(PcgWork &wk, const std::vector<double> &v, std::vector<double> &out)
{
  applyLcot(*wk.g, v, wk.lv);
  wk.scaled.resize(v.size());
  for (std::size_t i = 0; i < v.size(); ++i)
  {
    const bool masked = (wk.zeroCurv != nullptr && !wk.zeroCurv->empty() && (*wk.zeroCurv)[i]);
    wk.scaled[i] = masked ? 0.0 : (wk.g->invMass[i] * wk.lv[i]);
  }
  applyLcot(*wk.g, wk.scaled, out);
  for (std::size_t i = 0; i < static_cast<std::size_t>(wk.origN); ++i)
  {
    out[i] = 0.0;
  }
  const bool hasPen = wk.diagPen != nullptr && !wk.diagPen->empty();
  for (std::size_t i = static_cast<std::size_t>(wk.origN); i < v.size(); ++i)
  {
    out[i] += wk.epsHarm * wk.lv[i] + (hasPen ? (*wk.diagPen)[i] * v[i] : 0.0);
  }
}

std::vector<double> buildDiagPrecond(const CotanGraph &g, const std::vector<double> *diagPen, int origN, double epsHarm)
{
  std::vector<double> invP(g.rowSum.size(), 0.0);
  const bool hasPen = diagPen != nullptr && !diagPen->empty();
  for (std::size_t i = static_cast<std::size_t>(origN); i < invP.size(); ++i)
  {
    const double d = g.rowSum[i] * g.rowSum[i] * g.invMass[i] + epsHarm * g.rowSum[i] + (hasPen ? (*diagPen)[i] : 0.0);
    invP[i] = d > 1e-12 ? 1.0 / d : 0.0;
  }
  return invP;
}

struct PcgState
{
  const std::vector<double> *invP = nullptr;
  int origN = 0;
  std::vector<double> r;
  std::vector<double> pDir;
  std::vector<double> ap;
};

double pcgStep(PcgState &st, double rz, std::vector<double> &z)
{
  double pAp = 0.0;
  for (std::size_t i = static_cast<std::size_t>(st.origN); i < z.size(); ++i)
  {
    pAp += st.pDir[i] * st.ap[i];
  }
  if (pAp <= 1e-24)
  {
    return 0.0;
  }
  const double alpha = rz / pAp;
  double rzNew = 0.0;
  for (std::size_t i = static_cast<std::size_t>(st.origN); i < z.size(); ++i)
  {
    z[i] += alpha * st.pDir[i];
    st.r[i] -= alpha * st.ap[i];
    rzNew += st.r[i] * (*st.invP)[i] * st.r[i];
  }
  const double beta = rzNew / rz;
  for (std::size_t i = static_cast<std::size_t>(st.origN); i < z.size(); ++i)
  {
    st.pDir[i] = (*st.invP)[i] * st.r[i] + beta * st.pDir[i];
  }
  return rzNew;
}

struct TensionSolveCfg
{
  const std::vector<bool> *zeroCurv = nullptr;
  const std::vector<double> *diagPen = nullptr;
  const std::vector<double> *rhsPen = nullptr;
  int origN = 0;
  double epsHarm = 0.0;
  int maxIters = 0;
};

int solveTensionPcg(const CotanGraph &g, const TensionSolveCfg &cfg, std::vector<double> &z)
{
  if (cfg.maxIters <= 0)
  {
    return 0;
  }
  const std::vector<double> invP = buildDiagPrecond(g, cfg.diagPen, cfg.origN, cfg.epsHarm);
  PcgWork wk{&g, cfg.zeroCurv, cfg.diagPen, cfg.origN, cfg.epsHarm, {}, {}};
  PcgState st{&invP, cfg.origN, {}, std::vector<double>(z.size(), 0.0), {}};
  applyTensionH(wk, z, st.r);
  const bool hasRhs = cfg.rhsPen != nullptr && !cfg.rhsPen->empty();
  double rz = 0.0;
  for (std::size_t i = static_cast<std::size_t>(cfg.origN); i < z.size(); ++i)
  {
    st.r[i] = (hasRhs ? (*cfg.rhsPen)[i] : 0.0) - st.r[i];
    st.pDir[i] = invP[i] * st.r[i];
    rz += st.r[i] * st.pDir[i];
  }
  int it = 0;
  for (; it < cfg.maxIters && rz > 1e-18; ++it)
  {
    applyTensionH(wk, st.pDir, st.ap);
    rz = pcgStep(st, rz, z);
  }
  return it;
}

using DistAdj = std::vector<std::vector<std::pair<int, double>>>;

DistAdj buildDistAdj(const CotanGraph &g, const std::vector<Point> &verts, const Quantizer &q)
{
  DistAdj adj(verts.size());
  for (const CotanGraph::Edge &e : g.edges)
  {
    const double d =
        std::max(1e-3, strip_detail::worldLen(q, verts[e.u].x - verts[e.v].x, verts[e.u].y - verts[e.v].y));
    adj[e.u].push_back({e.v, d});
    adj[e.v].push_back({e.u, d});
  }
  return adj;
}

double amleVertexUpdate(const std::vector<std::pair<int, double>> &nbrs, const std::vector<double> &z, double zi)
{
  double sMax = -std::numeric_limits<double>::infinity();
  double sMin = std::numeric_limits<double>::infinity();
  double zHi = zi, dHi = 1.0, zLo = zi, dLo = 1.0;
  for (const auto &[j, d] : nbrs)
  {
    const double sl = (z[j] - zi) / d;
    if (sl > sMax)
    {
      sMax = sl;
      zHi = z[j];
      dHi = d;
    }
    if (sl < sMin)
    {
      sMin = sl;
      zLo = z[j];
      dLo = d;
    }
  }
  return (dLo * zHi + dHi * zLo) / (dHi + dLo);
}

// Oberman (2005) / Almansa et al. (2002) discrete AMLE (infinity-Laplacian) relaxation on water TIN edges.
void solveAmle(const DistAdj &adj, int origN, int iters, std::vector<double> &z)
{
  for (int it = 0; it < iters; ++it)
  {
    for (std::size_t i = static_cast<std::size_t>(origN); i < z.size(); ++i)
    {
      if (!adj[i].empty())
        z[i] = amleVertexUpdate(adj[i], z, z[i]);
    }
  }
}

std::vector<bool> constrainedVertexMask(const CdtInput &in, int origN)
{
  std::vector<bool> mask(in.nodes.size(), false);
  for (const ConstraintSegment &seg : in.constraints)
  {
    if (seg.u >= 0 && seg.u < origN)
      mask[static_cast<std::size_t>(seg.u)] = true;
    if (seg.v >= 0 && seg.v < origN)
      mask[static_cast<std::size_t>(seg.v)] = true;
  }
  return mask;
}

std::pair<double, double> stripBracketOf(double zRef, const std::vector<double> &levels)
{
  for (std::size_t k = 0; k < levels.size(); ++k)
  {
    if (std::abs(zRef - levels[k]) <= 1e-6)
    {
      const double lo = k > 0 ? levels[k - 1] + strip_detail::kBracketEps * (levels[k] - levels[k - 1]) : levels[0];
      const double hi =
          k + 1 < levels.size() ? levels[k + 1] - strip_detail::kBracketEps * (levels[k + 1] - levels[k]) : 1e18;
      return {lo, hi};
    }
  }
  for (std::size_t k = 0; k + 1 < levels.size(); ++k)
  {
    if (zRef > levels[k] && zRef < levels[k + 1])
    {
      const double eps = strip_detail::kBracketEps * (levels[k + 1] - levels[k]);
      return {levels[k] + eps, levels[k + 1] - eps};
    }
  }
  return {-1e18, 1e18};
}

// Local support radius of scattered chart soundings. 2.4 median spacings covers the second ring of a
// cartographic sounding scatter without turning the whole chart into one support neighbourhood.
double soundingSupportRangeM(const SparseChart &chart, const Quantizer &q)
{
  const double spacing = strip_detail::medianSoundingSpacingM(chart.soundings, q);
  return spacing > 0.0 ? 2.4 * spacing : 0.0;
}

struct ClampCtx
{
  const std::vector<double> *levels = nullptr;
  const std::optional<DepareIndex> *depare = nullptr;
  TensionSurfaceStats *stats = nullptr;
  const strip_detail::SoundingGrid *soundings = nullptr;
  double soundingRangeM = 0.0;
};

void clampOneFreeVertex(const Point &pt, double zRef, const ClampCtx &ctx, double &z)
{
  auto [lo, hi] = stripBracketOf(zRef, *ctx.levels);
  if (ctx.soundings != nullptr && ctx.soundingRangeM > 0.0)
  {
    std::vector<strip_detail::SoundingEntry> near;
    ctx.soundings->collectWithin(pt, ctx.soundingRangeM, near);
    for (const strip_detail::SoundingEntry &snd : near)
    {
      lo = std::min(lo, snd.depth);
      hi = std::max(hi, snd.depth);
    }
  }
  if (lo < hi && (z < lo || z > hi))
  {
    z = std::clamp(z, lo, hi);
    ++ctx.stats->bracketClamped;
  }
  const std::optional<DepareRange> area = ctx.depare->has_value() ? (*ctx.depare)->containing(pt) : std::nullopt;
  if (area.has_value() && area->zmin <= hi && area->zmax >= lo)
  {
    const double dLo = std::max(lo, area->zmin);
    const double dHi = std::min(hi, area->zmax);
    if (dLo < dHi && (z < dLo || z > dHi))
    {
      z = std::clamp(z, dLo, dHi);
      ++ctx.stats->depareClamped;
    }
  }
}

struct FcPenalty
{
  std::vector<double> diag;
  std::vector<double> rhs;
};

struct ContourSlopes
{
  std::vector<bool> isContour;
  std::vector<double> sMinus;
  std::vector<double> sPlus;
};

ContourSlopes computeContourSlopes(const CotanGraph &g, const CdtInput &in, const Quantizer &q,
                                   const std::vector<double> &zWork)
{
  const std::size_t n = in.nodes.size();
  ContourSlopes cs{std::vector<bool>(n, false), std::vector<double>(n, 0.0), std::vector<double>(n, 0.0)};
  for (const ConstraintSegment &seg : in.constraints)
  {
    if (!seg.wall)
      cs.isContour[static_cast<std::size_t>(seg.u)] = cs.isContour[static_cast<std::size_t>(seg.v)] = true;
  }
  for (const CotanGraph::Edge &e : g.edges)
  {
    const double d =
        std::max(1e-3, strip_detail::worldLen(q, in.nodes[e.u].x - in.nodes[e.v].x, in.nodes[e.u].y - in.nodes[e.v].y));
    const double sl = (zWork[e.v] - zWork[e.u]) / d;
    if (cs.isContour[e.u])
    {
      cs.sPlus[e.u] = std::max(cs.sPlus[e.u], sl);
      cs.sMinus[e.u] = std::max(cs.sMinus[e.u], -sl);
    }
    if (cs.isContour[e.v])
    {
      cs.sPlus[e.v] = std::max(cs.sPlus[e.v], -sl);
      cs.sMinus[e.v] = std::max(cs.sMinus[e.v], sl);
    }
  }
  return cs;
}

std::vector<std::array<double, 2>> contourUnitBends(const CdtInput &in, const Quantizer &q, std::vector<int> &deg)
{
  const std::size_t n = in.nodes.size();
  std::vector<std::array<double, 2>> bend(n, {0.0, 0.0});
  deg.assign(n, 0);
  for (const ConstraintSegment &seg : in.constraints)
  {
    if (seg.wall)
      continue;
    const double dx = q.toWorldX(in.nodes[seg.v].x) - q.toWorldX(in.nodes[seg.u].x);
    const double dy = q.toWorldY(in.nodes[seg.v].y) - q.toWorldY(in.nodes[seg.u].y);
    const double d = std::hypot(dx, dy);
    if (d <= 1e-6)
      continue;
    bend[seg.u][0] += dx / d;
    bend[seg.u][1] += dy / d;
    bend[seg.v][0] -= dx / d;
    bend[seg.v][1] -= dy / d;
    ++deg[seg.u];
    ++deg[seg.v];
  }
  return bend;
}

std::vector<double> computeContourBendToDeep(const CotanGraph &g, const CdtInput &in, const Quantizer &q,
                                             const std::vector<double> &zWork)
{
  std::vector<int> deg;
  const std::vector<std::array<double, 2>> bend = contourUnitBends(in, q, deg);
  const std::size_t n = in.nodes.size();
  std::vector<std::array<double, 2>> deepDir(n, {0.0, 0.0});
  for (const CotanGraph::Edge &e : g.edges)
  {
    const double dx = q.toWorldX(in.nodes[e.v].x) - q.toWorldX(in.nodes[e.u].x);
    const double dy = q.toWorldY(in.nodes[e.v].y) - q.toWorldY(in.nodes[e.u].y);
    const double d = std::hypot(dx, dy);
    if (d <= 1e-6)
      continue;
    const double sgn = (zWork[e.v] > zWork[e.u] + 1e-6) ? 1.0 : ((zWork[e.u] > zWork[e.v] + 1e-6) ? -1.0 : 0.0);
    if (sgn == 0.0)
      continue;
    const int dst = sgn > 0.0 ? e.u : e.v;
    deepDir[dst][0] += sgn * dx / d;
    deepDir[dst][1] += sgn * dy / d;
  }
  std::vector<double> c(n, 0.0);
  for (std::size_t i = 0; i < n; ++i)
  {
    const double nd = std::hypot(deepDir[i][0], deepDir[i][1]);
    if (deg[i] == 2 && nd > 1e-6)
      c[i] = (bend[i][0] * deepDir[i][0] + bend[i][1] * deepDir[i][1]) / nd;
  }
  return c;
}

// Fritsch & Carlson (1980, SIAM J. Numer. Anal. 17(2):238-246) monotone harmonic-mean normal slope
// on non-wall contour vertices, optionally modulated by signed plan curvature toward deeper water.
FcPenalty buildFcPenalty(const CotanGraph &g, const CdtInput &in, const Quantizer &q, const std::vector<double> &zWork,
                         const TensionSurfaceParams &params)
{
  const ContourSlopes cs = computeContourSlopes(g, in, q, zWork);
  const std::vector<double> cDeep =
      std::abs(params.planCurvGain) > 1e-9 ? computeContourBendToDeep(g, in, q, zWork) : std::vector<double>{};
  const std::size_t n = in.nodes.size();
  FcPenalty out{std::vector<double>(n, 0.0), std::vector<double>(n, 0.0)};
  for (const CotanGraph::Edge &e : g.edges)
  {
    const int ci = cs.isContour[e.u] ? e.u : (cs.isContour[e.v] ? e.v : -1);
    const int fj = cs.isContour[e.u] ? e.v : e.u;
    if (ci < 0 || cs.isContour[fj] || cs.sMinus[ci] <= 1e-9 || cs.sPlus[ci] <= 1e-9)
      continue;
    const double d =
        std::max(1e-3, strip_detail::worldLen(q, in.nodes[ci].x - in.nodes[fj].x, in.nodes[ci].y - in.nodes[fj].y));
    const double sl = (zWork[fj] - zWork[ci]) / d;
    if (std::abs(sl) <= 1e-12)
      continue;
    double sFc = 2.0 * cs.sMinus[ci] * cs.sPlus[ci] / (cs.sMinus[ci] + cs.sPlus[ci]);
    if (!cDeep.empty())
      sFc *= std::clamp(1.0 + params.planCurvGain * cDeep[ci], 0.25, 2.5);
    const double cosTheta = sl > 0.0 ? (sl / cs.sPlus[ci]) : (sl / cs.sMinus[ci]);
    const double wt = params.fcNormalWeight * e.w / (d * d);
    out.diag[fj] += wt;
    out.rhs[fj] += wt * (zWork[ci] + d * cosTheta * sFc);
  }
  return out;
}

// P10: Dean (1991) contour slope-ratio estimator for equilibrium coastal shelf exponent p in [1.0, 1.7].
// Uses contour slopes (S-/S+ across each contour level), avoiding cartographic SOUNDG shoal-bias.
double estimateAdaptiveDepthPower(const CotanGraph &g, const CdtInput &in, const Quantizer &q,
                                  const std::vector<double> &zP1, const std::vector<double> &levels)
{
  if (levels.size() < 3)
    return 1.0;
  const ContourSlopes cs = computeContourSlopes(g, in, q, zP1);
  std::vector<double> samples;
  for (std::size_t i = 0; i < zP1.size(); ++i)
  {
    if (!cs.isContour[i] || cs.sMinus[i] <= 1e-6 || cs.sPlus[i] <= 1e-6)
      continue;
    for (std::size_t k = 1; k + 1 < levels.size(); ++k)
    {
      if (std::abs(zP1[i] - levels[k]) < 1e-3)
      {
        const double zSh = 0.5 * (levels[k - 1] + levels[k]);
        const double zDp = 0.5 * (levels[k] + levels[k + 1]);
        if (zSh > 1e-3 && zDp > zSh * 1.05)
          samples.push_back(std::clamp(1.0 + std::log(cs.sMinus[i] / cs.sPlus[i]) / std::log(zDp / zSh), 0.5, 2.5));
        break;
      }
    }
  }
  if (samples.size() < 10)
    return 1.0;
  const auto mid = samples.begin() + static_cast<std::ptrdiff_t>(samples.size() / 2);
  std::nth_element(samples.begin(), mid, samples.end());
  return std::clamp(*mid, 1.0, 1.7);
}

struct OrientationField
{
  std::vector<double> c2;
  std::vector<double> s2;
  std::vector<bool> pinned;
};

void normalizeOrientation(OrientationField &f, bool pinnedOnly)
{
  for (std::size_t i = 0; i < f.c2.size(); ++i)
  {
    const double r = std::hypot(f.c2[i], f.s2[i]);
    if ((!pinnedOnly || f.pinned[i]) && r > 1e-9)
    {
      f.c2[i] /= r;
      f.s2[i] /= r;
    }
  }
}

OrientationField initContourOrientation(const CdtInput &in, const Quantizer &q)
{
  const std::size_t n = in.nodes.size();
  OrientationField f{std::vector<double>(n, 0.0), std::vector<double>(n, 0.0), std::vector<bool>(n, false)};
  for (const ConstraintSegment &seg : in.constraints)
  {
    if (seg.wall)
      continue;
    const double dx = q.toWorldX(in.nodes[seg.v].x) - q.toWorldX(in.nodes[seg.u].x);
    const double dy = q.toWorldY(in.nodes[seg.v].y) - q.toWorldY(in.nodes[seg.u].y);
    const double d2 = dx * dx + dy * dy;
    if (d2 <= 1e-12)
      continue;
    const double ux = (dx * dx - dy * dy) / d2, uy = (2.0 * dx * dy) / d2;
    f.c2[seg.u] += ux;
    f.s2[seg.u] += uy;
    f.c2[seg.v] += ux;
    f.s2[seg.v] += uy;
    f.pinned[seg.u] = f.pinned[seg.v] = true;
  }
  normalizeOrientation(f, true);
  return f;
}

void diffuseOrientation(const CotanGraph &g, int iters, OrientationField &f)
{
  const std::size_t n = f.c2.size();
  std::vector<double> nc(n), ns(n);
  for (int it = 0; it < iters; ++it)
  {
    std::fill(nc.begin(), nc.end(), 0.0);
    std::fill(ns.begin(), ns.end(), 0.0);
    for (const CotanGraph::Edge &e : g.edges)
    {
      nc[e.u] += e.w * f.c2[e.v];
      ns[e.u] += e.w * f.s2[e.v];
      nc[e.v] += e.w * f.c2[e.u];
      ns[e.v] += e.w * f.s2[e.u];
    }
    for (std::size_t i = 0; i < n; ++i)
    {
      if (!f.pinned[i] && g.rowSum[i] > 1e-12)
      {
        f.c2[i] = nc[i] / g.rowSum[i];
        f.s2[i] = ns[i] / g.rowSum[i];
      }
    }
  }
}

void scaleGraphByOrientation(const CdtInput &in, const Quantizer &q, const OrientationField &f, double gain,
                             CotanGraph &g)
{
  std::fill(g.rowSum.begin(), g.rowSum.end(), 0.0);
  for (CotanGraph::Edge &e : g.edges)
  {
    const double dx = q.toWorldX(in.nodes[e.v].x) - q.toWorldX(in.nodes[e.u].x);
    const double dy = q.toWorldY(in.nodes[e.v].y) - q.toWorldY(in.nodes[e.u].y);
    const double d2 = dx * dx + dy * dy;
    const double mc = 0.5 * (f.c2[e.u] + f.c2[e.v]), ms = 0.5 * (f.s2[e.u] + f.s2[e.v]);
    const double r = std::hypot(mc, ms);
    if (d2 > 1e-12 && r > 1e-9)
    {
      const double dot = ((dx * dx - dy * dy) * mc + (2.0 * dx * dy) * ms) / d2;
      e.w *= 1.0 + gain * std::max(0.0, 0.5 * (r + dot));
    }
    g.rowSum[e.u] += e.w;
    g.rowSum[e.v] += e.w;
  }
}

// P8: Merwade et al. (2006) along-contour-strike anisotropic cotangent weights on the TIN.
void applyStrikeAnisotropy(const CdtInput &in, const Quantizer &q, double gain, CotanGraph &g)
{
  OrientationField f = initContourOrientation(in, q);
  diffuseOrientation(g, 40, f);
  scaleGraphByOrientation(in, q, f, gain, g);
}

// One entry per eligible skeleton segment (on any classified flat face), in skeleton order, with the
// flat-corridor half-width at its midpoint (axis to nearest chart constraint, world m). Shared gate
// evidence for the axis boost and the channel-pit lift gate — measured once per surface build.
struct AxisCorridor
{
  std::vector<AxisSegment> segs; // OWNS copies: the source skeleton vector dies with measureAxisCorridors
  std::vector<double> halfWidthM;
  std::vector<std::array<double, 2>> midWorld; // segment midpoint, world m

  // Nearest axis midpoint to a world point; false when none is within maxDistM. Reports the distance
  // too (callers test "is the feature INSIDE that axis's corridor"). Brute force: eligible axis counts
  // are small (thousands) and callers are few; ties keep the lowest index (deterministic).
  [[nodiscard]] bool nearestAxisM(double wx, double wy, double maxDistM, std::size_t &idx, double &distM) const
  {
    double best = maxDistM * maxDistM;
    bool found = false;
    for (std::size_t i = 0; i < midWorld.size(); ++i)
    {
      const double dx = midWorld[i][0] - wx, dy = midWorld[i][1] - wy;
      const double d2 = dx * dx + dy * dy;
      if (d2 < best)
      {
        best = d2;
        idx = i;
        found = true;
      }
    }
    distM = std::sqrt(best);
    return found;
  }
};

struct GeomorphCtx
{
  const TinField *baseTin = nullptr;
  const SparseChart *chart = nullptr;
  const Quantizer *q = nullptr;
  const TensionSurfaceParams *params = nullptr;
  double effPower = 1.0;
  const AxisCorridor *corridor = nullptr; // eligible skeleton axes + half-widths (thalwegWeight > 0 only)
};

// Spatial index over the chart constraints of `in` (nearest-constraint queries for corridor widths).
[[nodiscard]] SegmentIndex buildConstraintIndex(const CdtInput &in)
{
  SegmentIndex idx;
  std::vector<std::pair<Point, Point>> segs;
  segs.reserve(in.constraints.size());
  for (const ConstraintSegment &cs : in.constraints)
    segs.emplace_back(in.nodes[cs.u], in.nodes[cs.v]);
  idx.build(segs);
  return idx;
}

// Measure the eligible skeleton axes of the base TIN: skeleton segments on classified flat faces, each
// with its corridor half-width. Building the skeleton + flat classes + constraint index here (once per
// surface build) is cheaper than recomputing per gate decision.
[[nodiscard]] AxisCorridor measureAxisCorridors(const GeomorphCtx &gctx, const CdtInput &in)
{
  AxisCorridor ac;
  const Dcel baseDcel = buildDcel(gctx.baseTin->ct);
  const std::vector<AxisSegment> skel = contourSkeleton(*gctx.baseTin, baseDcel);
  const std::vector<int> flatCls = floodFlatClass(*gctx.baseTin, baseDcel);
  const SegmentIndex constraintIdx = buildConstraintIndex(in);
  for (const AxisSegment &seg : skel)
  {
    if (seg.face < 0 || static_cast<std::size_t>(seg.face) >= flatCls.size() || flatCls[seg.face] == 0)
      continue;
    const double ax = gctx.q->toWorldX(seg.a.x), ay = gctx.q->toWorldY(seg.a.y);
    const double bx = gctx.q->toWorldX(seg.b.x), by = gctx.q->toWorldY(seg.b.y);
    const std::array<double, 2> midGrid{0.5 * (seg.a.x + seg.b.x), 0.5 * (seg.a.y + seg.b.y)};
    double half = 0.0;
    std::array<double, 2> near{};
    if (constraintIdx.nearest(midGrid, near))
    {
      const double dgx = midGrid[0] - near[0], dgy = midGrid[1] - near[1];
      half = std::hypot(dgx / gctx.q->scaleX(), dgy / gctx.q->scaleY());
    }
    ac.segs.push_back(seg);
    ac.halfWidthM.push_back(half);
    ac.midWorld.push_back({0.5 * (ax + bx), 0.5 * (ay + by)});
  }
  return ac;
}

void applyOneBankLift(const GeomorphCtx &gctx, const CotanGraph &g, const BankLift &lift, TensionSurfaceResult &out,
                      FcPenalty &pen)
{
  const double w = lift.isBank ? gctx.params->bankWeight : gctx.params->thalwegWeight;
  const auto &bv = gctx.baseTin->ct.mesh.vertices;
  const auto &bt = gctx.baseTin->ct.mesh.triangles;
  if (w <= 1e-9 || lift.face < 0 || static_cast<std::size_t>(lift.face) >= bt.size())
    return;
  const Triangle &t = bt[static_cast<std::size_t>(lift.face)];
  const std::int64_t x0 = std::min({bv[t.a].x, bv[t.b].x, bv[t.c].x});
  const std::int64_t x1 = std::max({bv[t.a].x, bv[t.b].x, bv[t.c].x});
  const std::int64_t y0 = std::min({bv[t.a].y, bv[t.b].y, bv[t.c].y});
  const std::int64_t y1 = std::max({bv[t.a].y, bv[t.b].y, bv[t.c].y});
  const double invL2 = 1.0 / std::max(1.0, g.medianEdgeM * g.medianEdgeM);
  for (std::size_t i = static_cast<std::size_t>(out.stats.originalNodes); i < out.input.nodes.size(); ++i)
  {
    const Point &pt = out.input.nodes[i];
    if (pt.x < x0 || pt.x > x1 || pt.y < y0 || pt.y > y1 || !strictlyInsideTriangle(bv[t.a], bv[t.b], bv[t.c], pt))
      continue;
    const double wt = w * g.rowSum[i] * invL2;
    pen.diag[i] += wt;
    pen.rhs[i] += wt * std::pow(std::max(0.0, bankDomeAt(*gctx.baseTin, lift, pt)), gctx.effPower);
    if (!out.heightEvidence.empty())
    {
      out.heightEvidence[i] |= height_evidence::kBankPitGuidance;
    }
  }
}

// Channel-pit evidence for the corridor gate (lift.face must be valid): the pit sits INSIDE its axis's
// corridor — within 2× the nearest axis half-width + 100 m junction margin — and that corridor is narrow
// (half-width ≤ gate). "Near SOME narrow axis" is not enough: bay flats always have a small densified
// pocket nearby.
[[nodiscard]] bool insideNarrowCorridor(const GeomorphCtx &gctx, const BankLift &lift, double gate)
{
  const auto &bt = gctx.baseTin->ct.mesh.triangles;
  const auto &bv = gctx.baseTin->ct.mesh.vertices;
  const Triangle &t = bt[static_cast<std::size_t>(lift.face)];
  const double wx = (gctx.q->toWorldX(bv[t.a].x) + gctx.q->toWorldX(bv[t.b].x) + gctx.q->toWorldX(bv[t.c].x)) / 3.0;
  const double wy = (gctx.q->toWorldY(bv[t.a].y) + gctx.q->toWorldY(bv[t.b].y) + gctx.q->toWorldY(bv[t.c].y)) / 3.0;
  const AxisCorridor &ac = *gctx.corridor;
  std::size_t idx = 0;
  double axisDistM = 0.0;
  if (!ac.nearestAxisM(wx, wy, std::max(2000.0, 3.0 * gate), idx, axisDistM))
    return false;
  return ac.halfWidthM[idx] <= gate && axisDistM <= 2.0 * ac.halfWidthM[idx] + 100.0;
}

// P5 (shoal-bias banks) & P6 (deep-bias channel pits): add soft quadratic guidance from bank_pit lifts.
//
// Channel-study gate (2026-12-07, opt-in `thalwegMaxCorridorM > 0`): with `thalwegWeight > 0` a pit
// (deep-bias) lift is applied only when it sits inside a narrow skeleton corridor (insideNarrowCorridor).
// floodFlatClass labels wide bay flats "channel pits" too, and the ungated deep-bias lifts are what
// regressed US3EC08M. Bank (shoal-bias) lifts follow `bankWeight` and are never gated.
void addBankPitGuidance(const GeomorphCtx &gctx, const CotanGraph &g, TensionSurfaceResult &out, FcPenalty &pen)
{
  const std::vector<BankLift> lifts = detectBankLifts(*gctx.baseTin, buildDcel(gctx.baseTin->ct), *gctx.chart);
  if (lifts.empty())
    return;
  const double gate = gctx.params->thalwegMaxCorridorM;
  const bool gatePits = gate > 0.0 && gctx.params->thalwegWeight > 1e-9 && gctx.corridor != nullptr;
  const std::size_t nFaces = gctx.baseTin->ct.mesh.triangles.size();
  if (pen.diag.empty())
  {
    pen.diag.assign(out.input.nodes.size(), 0.0);
    pen.rhs.assign(out.input.nodes.size(), 0.0);
  }
  int keptPits = 0, skippedPits = 0;
  for (const BankLift &lift : lifts)
  {
    const bool gatedPit = gatePits && !lift.isBank && lift.face >= 0 && static_cast<std::size_t>(lift.face) < nFaces;
    if (gatedPit && !insideNarrowCorridor(gctx, lift, gate))
    {
      ++skippedPits;
      continue;
    }
    if (!lift.isBank)
      ++keptPits;
    applyOneBankLift(gctx, g, lift, out, pen);
  }
  LL_LOG("THALGATE", "pit lifts kept=%d skipped=%d", keptPits, skippedPits);
}

// Add one axis segment's double-angle direction (world m) to the orientation field of its face vertices.
void addAxisDirection(const GeomorphCtx &gctx, const AxisSegment &seg, std::size_t n, OrientationField &f)
{
  const double dx = gctx.q->toWorldX(seg.b.x) - gctx.q->toWorldX(seg.a.x);
  const double dy = gctx.q->toWorldY(seg.b.y) - gctx.q->toWorldY(seg.a.y);
  const double d2 = dx * dx + dy * dy;
  if (d2 <= 1e-12)
    return;
  const Triangle &t = gctx.baseTin->ct.mesh.triangles[static_cast<std::size_t>(seg.face)];
  for (int v : {t.a, t.b, t.c})
    if (v >= 0 && static_cast<std::size_t>(v) < n)
      f.c2[v] += (dx * dx - dy * dy) / d2, f.s2[v] += (2.0 * dx * dy) / d2;
}

// P6+P7: boost edge conductance along typed contour-skeleton (channel/ridge) medial axes.
//
// Channel-study gate (2026-12-07, OPT-IN, default off): a skeleton segment earns the boost only when its
// flat corridor is channel-like — half-width (axis to nearest chart constraint) within
// `thalwegMaxCorridorM`. Measured on the 4-chart probe sweep: gate=300 halves the hook's worst regression
// (US3EC08M +5.1 → +3.2 m vs plain tension) and keeps trench_80's −36 m win, but also clips JP34NC8G's
// −3.1 m win (its corridors run 300–800 m wide) — width does NOT separate win reaches from loss reaches
// on real data, so the gate ships opt-in only and the default path is byte-identical to the ungated
// behavior. Gate stats are logged under the THALGATE tag. See backlog/glm/channel_study/REPORT.md.
void applySkeletonAxisBoost(const GeomorphCtx &gctx, const CdtInput &in, double gain, CotanGraph &g)
{
  if (gctx.corridor == nullptr || gctx.corridor->segs.empty())
    return;
  const AxisCorridor &ac = *gctx.corridor;
  const double gate = gctx.params->thalwegMaxCorridorM;
  const std::size_t n = in.nodes.size();
  OrientationField f{std::vector<double>(n, 0.0), std::vector<double>(n, 0.0), {}};
  int kept = 0, skipped = 0;
  double halfSum = 0.0, halfMax = 0.0;
  for (std::size_t i = 0; i < ac.segs.size(); ++i)
  {
    if (gate > 0.0 && ac.halfWidthM[i] > gate)
    {
      ++skipped;
      continue;
    }
    ++kept;
    halfSum += ac.halfWidthM[i];
    halfMax = std::max(halfMax, ac.halfWidthM[i]);
    addAxisDirection(gctx, ac.segs[i], n, f);
  }
  LL_LOG("THALGATE", "axis segs kept=%d skipped=%d keptHalf mean=%.0fm max=%.0fm gate=%.0fm", kept, skipped,
         kept > 0 ? halfSum / kept : 0.0, halfMax, gate);
  normalizeOrientation(f, false);
  scaleGraphByOrientation(in, *gctx.q, f, gain, g);
}

void transformPowerSpace(std::vector<double> &depth, const std::vector<double> &zP1, int origN, double effPower,
                         bool inverse)
{
  if (std::abs(effPower - 1.0) <= 1e-6 || effPower <= 0.1)
    return;
  if (!inverse)
  {
    for (double &z : depth)
      z = std::pow(std::max(0.0, z), effPower);
    return;
  }
  const double invP = 1.0 / effPower;
  for (std::size_t i = 0; i < static_cast<std::size_t>(origN); ++i)
    depth[i] = zP1[i];
  for (std::size_t i = static_cast<std::size_t>(origN); i < depth.size(); ++i)
    depth[i] = std::pow(std::max(0.0, depth[i]), invP);
}

void applyClosedContourTargets(const GeomorphCtx &gctx, const CotanGraph &g, const ClosedContourGuidance &guide,
                               TensionSurfaceResult &out, FcPenalty &pen)
{
  const double invL2 = 1.0 / std::max(1.0, g.medianEdgeM * g.medianEdgeM);
  for (std::size_t i = 0; i < guide.guided.size(); ++i)
  {
    if (!guide.guided[i])
    {
      continue;
    }
    const double targetWork = std::pow(std::max(0.0, guide.targetDepth[i]), gctx.effPower);
    const double wt = gctx.params->closedContourWeight * g.rowSum[i] * invL2;
    pen.diag[i] += wt;
    pen.rhs[i] += wt * targetWork;
    if (!out.heightEvidence.empty())
    {
      out.heightEvidence[i] |= height_evidence::kClosedContourDerivative;
    }
  }
}

// Continue the measured exterior derivative into a closed single-rung pocket as a soft target.
// The solve remains free to reconcile it with smoothness, contour-normal, bank, bracket, and DEPARE terms.
void addClosedContourGuidance(const GeomorphCtx &gctx, const CotanGraph &g, TensionSurfaceResult &out, FcPenalty &pen)
{
  const TensionSurfaceParams &p = *gctx.params;
  if (p.closedContourWeight <= 1e-9)
  {
    return;
  }
  const ClosedContourGuidance guide =
      detectClosedContourGuidance(*gctx.baseTin, *gctx.chart, *gctx.q, out.input, out.stats.originalNodes);
  out.stats.closedContourPockets = guide.pockets;
  out.stats.closedContourNodes = guide.nodes;
  if (guide.nodes == 0)
  {
    return;
  }
  applyClosedContourTargets(gctx, g, guide, out, pen);
}

// Morphological enclosure gate (Hutchinson 1989 drainage enforcement; Inaba/Gousie contour-slope
// interpolation doctrine, GEBCO One Minute Grid guide A.5.2): a cartographic sounding carries
// DEPRESSION evidence only when shallower contour vertices surround it in most compass octants —
// the signature of a pit interior, a channel bed bounded by same-level flank contours, or a
// closed-depression floor. On an open slope the shallower contours all lie in the upslope
// semicircle (measured: <= 5 of 8 octants on GR4 slope soundings, 8 inside the v2 channel bed);
// broadcasting such a sounding's depth across the strip manufactures spurious pits on terrain the
// chart describes as a monotone slope. Gated-out soundings still pin the surface exactly as
// original vertices — the gate only stops their Shepard broadcast onto free nodes.
constexpr int kEnclosureOctantsRequired = 6;

std::vector<bool> enclosedSoundingMask(const SparseChart &chart, const Quantizer &q, double rangeM)
{
  std::vector<bool> mask(chart.soundings.size(), false);
  constexpr double kPi = 3.14159265358979323846;
  const strip_detail::SoundingGrid grid(chart.soundings, q, rangeM);
  std::vector<strip_detail::SoundingEntry> near;
  for (std::size_t si = 0; si < chart.soundings.size(); ++si)
  {
    const Sounding &snd = chart.soundings[si];
    if (snd.role != SoundingRole::Cartographic)
    {
      continue;
    }
    const double sx = q.toWorldX(snd.pos.x);
    const double sy = q.toWorldY(snd.pos.y);
    bool octant[8] = {};
    // Shallower cartographic soundings witness enclosure the same way contour vertices do: on a flat
    // shelf flanking a channel the next contour may lie far outside the support range, but the
    // shoal-biased scatter still proves the terrain rises around the candidate. On an open slope the
    // downslope octants hold only DEEPER soundings, so they stay empty (GR4 measurement).
    near.clear();
    grid.collectWithin(snd.pos, rangeM, near);
    for (const strip_detail::SoundingEntry &other : near)
    {
      if (other.index == static_cast<int>(si) || other.depth >= snd.depth - 0.25)
      {
        continue;
      }
      const double dx = q.toWorldX(other.pos.x) - sx;
      const double dy = q.toWorldY(other.pos.y) - sy;
      const int o = static_cast<int>(std::floor((std::atan2(dy, dx) + kPi) / (kPi / 4.0))) % 8;
      octant[o] = true;
    }
    for (const Contour &c : chart.contours)
    {
      if (c.level >= snd.depth - 1e-9)
      {
        continue; // only SHALLOWER contour vertices witness enclosure around a deep sounding
      }
      for (const Segment &seg : c.segments)
      {
        for (const Point *pt = &seg.a;; pt = &seg.b)
        {
          const double dx = q.toWorldX(pt->x) - sx;
          const double dy = q.toWorldY(pt->y) - sy;
          if (dx * dx + dy * dy <= rangeM * rangeM)
          {
            const int o = static_cast<int>(std::floor((std::atan2(dy, dx) + kPi) / (kPi / 4.0))) % 8;
            octant[o] = true;
          }
          if (pt == &seg.b)
          {
            break;
          }
        }
      }
    }
    int cover = 0;
    for (const bool o : octant)
    {
      cover += o ? 1 : 0;
    }
    mask[si] = cover >= kEnclosureOctantsRequired;
  }
  return mask;
}

// Shepard (1968) scattered-data guidance: nearby deeper cartographic soundings form a soft local target
// for inserted free vertices. The pinned sounding nodes already constrain the solve exactly; this term keeps
// their evidence competitive with dense contour vertices inside wide shelves and channels instead of
// letting isotropic smoothing average the feature away. Neatline-support scaffolding is excluded.
void addSoundingGuidance(const GeomorphCtx &gctx, const CotanGraph &g, const std::vector<double> &zP1,
                         TensionSurfaceResult &out, FcPenalty &pen)
{
  const TensionSurfaceParams &p = *gctx.params;
  const double range = soundingSupportRangeM(*gctx.chart, *gctx.q);
  if (p.soundingWeight <= 1e-9 || range <= 0.0)
  {
    return;
  }
  const strip_detail::SoundingGrid soundings(gctx.chart->soundings, *gctx.q, range);
  const std::vector<bool> enclosed = enclosedSoundingMask(*gctx.chart, *gctx.q, range);
  const SegmentIndex barriers = buildConstraintIndex(out.input);
  const double invL2 = 1.0 / std::max(1.0, g.medianEdgeM * g.medianEdgeM);
  std::vector<strip_detail::SoundingEntry> near;
  for (std::size_t i = static_cast<std::size_t>(out.stats.originalNodes); i < out.input.nodes.size(); ++i)
  {
    near.clear();
    soundings.collectWithin(out.input.nodes[i], range, near);
    if (near.empty())
    {
      continue;
    }
    double wSum = 0.0;
    double zSum = 0.0;
    const std::array<double, 2> from{static_cast<double>(out.input.nodes[i].x), static_cast<double>(out.input.nodes[i].y)};
    for (const strip_detail::SoundingEntry &snd : near)
    {
      const std::array<double, 2> to{static_cast<double>(snd.pos.x), static_cast<double>(snd.pos.y)};
      if (barriers.crossesAny(from, to))
      {
        continue; // charted contours/walls are hydraulic barriers: no cross-feature sounding bleed
      }
      if (snd.depth <= zP1[i] + 1e-6)
      {
        continue; // depression evidence: pinned shoal soundings already act exactly; do not spread them sideways
      }
      if (snd.index >= 0 && static_cast<std::size_t>(snd.index) < enclosed.size() &&
          !enclosed[static_cast<std::size_t>(snd.index)])
      {
        continue; // open-slope sounding: exact pin stays, but its depth must not broadcast across the strip
      }
      const double d = std::max(
          1e-3, strip_detail::worldLen(*gctx.q, out.input.nodes[i].x - snd.pos.x, out.input.nodes[i].y - snd.pos.y));
      const double w = 1.0 / (d * d);
      wSum += w;
      zSum += w * snd.depth;
    }
    if (wSum <= 0.0)
    {
      continue;
    }
    const double targetWork = std::pow(std::max(0.0, zSum / wSum), gctx.effPower);
    const double wt = p.soundingWeight * g.rowSum[i] * invL2;
    pen.diag[i] += wt;
    pen.rhs[i] += wt * targetWork;
    if (!out.heightEvidence.empty())
    {
      out.heightEvidence[i] |= height_evidence::kSoundingGuidance;
    }
  }
}

void solveFieldInSpace(const GeomorphCtx &gctx, const CotanGraph &g, const std::vector<double> &zP1, double effPower,
                       TensionSurfaceResult &out)
{
  const int origN = out.stats.originalNodes;
  const TensionSurfaceParams &p = *gctx.params;
  out.stats.usedDepthPower = effPower;
  transformPowerSpace(out.input.depth, zP1, origN, effPower, false);
  const std::vector<double> zWorkInit = out.input.depth;
  harmonicWarmStart(g, origN, p.harmonicWarmIters, out.input.depth);
  if (p.amleIters > 0)
    solveAmle(buildDistAdj(g, out.input.nodes, *gctx.q), origN, p.amleIters, out.input.depth);
  const std::vector<bool> zeroCurv =
      (p.navierContours || p.fcNormalWeight > 0.0) ? constrainedVertexMask(out.input, origN) : std::vector<bool>{};
  FcPenalty fc{std::vector<double>(out.input.nodes.size(), 0.0), std::vector<double>(out.input.nodes.size(), 0.0)};
  if (p.fcNormalWeight > 0.0)
  {
    fc = buildFcPenalty(g, out.input, *gctx.q, zWorkInit, p);
  }
  GeomorphCtx g2 = gctx;
  g2.effPower = effPower;
  addClosedContourGuidance(g2, g, out, fc);
  if (p.bankWeight > 1e-9 || p.thalwegWeight > 1e-9)
  {
    addBankPitGuidance(g2, g, out, fc);
  }
  addSoundingGuidance(g2, g, zP1, out, fc);
  const double lt = std::max(1.0, p.tensionScale * g.medianEdgeM);
  const TensionSolveCfg cfg{&zeroCurv, &fc.diag, &fc.rhs, origN, 1.0 / (lt * lt), p.pcgIters};
  out.stats.pcgItersRun = solveTensionPcg(g, cfg, out.input.depth);
  transformPowerSpace(out.input.depth, zP1, origN, effPower, true);
}

int countWallNodes(const CdtInput &input)
{
  int out = 0;
  for (const bool wall : input.wallNode)
  {
    out += wall ? 1 : 0;
  }
  return out;
}

void initializeHeightEvidence(TensionSurfaceResult &out, int origN)
{
  out.heightEvidence.assign(out.input.nodes.size(), 0);
  for (std::size_t i = static_cast<std::size_t>(origN); i < out.heightEvidence.size(); ++i)
  {
    out.heightEvidence[i] |= height_evidence::kTensionSpline;
  }
}

std::optional<DepareIndex> buildDepareClampIndex(const SparseChart &chart, const Quantizer &q, bool enabled,
                                                 double medianEdgeM)
{
  if (!enabled)
  {
    return std::nullopt;
  }
  const std::vector<DeparePolygon> filtered = filterRedundantDepare(chart);
  if (filtered.empty())
  {
    return std::nullopt;
  }
  return DepareIndex(filtered, q, std::max(250.0, 2.5 * medianEdgeM));
}

void clampAndAuditFreeDepths(TensionSurfaceResult &out, const std::vector<double> &zP1,
                             const std::vector<double> &levels, const std::optional<DepareIndex> &depare,
                             const SparseChart &chart, const Quantizer &q)
{
  const double soundingRange = soundingSupportRangeM(chart, q);
  // The bracket-widening permission obeys the same enclosure gate as the guidance broadcast (DECISIONS
  // 2026-12-10): a mid-slope sounding neither pulls free nodes nor permits the solve to leave the strip
  // bracket near it; only soundings enclosed by shallower evidence (pit interiors, channel beds) widen
  // the clamp, because they are the ones a depression can legitimately exceed the bracket through.
  std::vector<Sounding> enclosed;
  if (soundingRange > 0.0)
  {
    const std::vector<bool> mask = enclosedSoundingMask(chart, q, soundingRange);
    for (std::size_t si = 0; si < chart.soundings.size(); ++si)
    {
      if (mask[si])
      {
        enclosed.push_back(chart.soundings[si]);
      }
    }
  }
  const strip_detail::SoundingGrid soundings(enclosed, q, std::max(1.0, soundingRange));
  const ClampCtx ctx{&levels, &depare, &out.stats, !enclosed.empty() ? &soundings : nullptr, soundingRange};
  for (std::size_t i = static_cast<std::size_t>(out.stats.originalNodes); i < out.input.depth.size(); ++i)
  {
    clampOneFreeVertex(out.input.nodes[i], zP1[i], ctx, out.input.depth[i]);
    if (std::abs(out.input.depth[i] - zP1[i]) <= height_evidence::kCoplanarEpsM)
    {
      ++out.stats.coplanarFreeNodes;
      out.heightEvidence[i] |= height_evidence::kP1ResolutionOnly;
    }
    else
    {
      ++out.stats.nonP1FreeNodes;
    }
  }
}

void solveAndClampDepths(const GeomorphCtx &gctx, const ConstrainedTriangulation &ct, TensionSurfaceResult &out)
{
  const int origN = out.stats.originalNodes;
  const std::vector<double> zP1 = out.input.depth;
  const TensionSurfaceParams &p = *gctx.params;
  CotanGraph g = buildCotanGraph(out.tin, landFaceMask(out.tin, *gctx.chart), *gctx.q);
  if (p.anisoGain > 1e-6)
    applyStrikeAnisotropy(out.input, *gctx.q, p.anisoGain, g);
  if (p.thalwegWeight > 1e-6)
    applySkeletonAxisBoost(gctx, out.input, p.thalwegWeight, g);
  out.stats.medianEdgeM = g.medianEdgeM;
  const std::vector<double> levels = strip_detail::ladderLevels(*gctx.chart);
  const bool useAdaptive = p.adaptiveDepthPower && std::abs(p.depthPower - 1.0) <= 1e-6;
  const double effPower = useAdaptive ? estimateAdaptiveDepthPower(g, out.input, *gctx.q, zP1, levels) : p.depthPower;
  initializeHeightEvidence(out, origN);
  solveFieldInSpace(gctx, g, zP1, effPower, out);
  const std::optional<DepareIndex> depare = buildDepareClampIndex(*gctx.chart, *gctx.q, p.depareClamp, g.medianEdgeM);
  clampAndAuditFreeDepths(out, zP1, levels, depare, *gctx.chart, *gctx.q);
  out.tin = buildTinField(ct, out.input.depth);
}

} // namespace

TensionOdtCache prepareTensionMesh(const TinField &baseTin, const CdtInput &baseIn, const SparseChart &chart,
                                   const TensionSurfaceParams &params)
{
  TensionOdtCache cache;
  cache.input = baseIn;
  cache.wallNodes = countWallNodes(cache.input);
  const int origN = static_cast<int>(baseIn.nodes.size());
  cache.originalNodes = origN;
  const Quantizer q(chart.scaleX, chart.scaleY, chart.originX, chart.originY);
  const DensityField df = buildDensityField(baseIn.nodes, q, strip_detail::medianLinkM(baseIn, q));
  const std::vector<FreeSeed> seeds = seedWaterFreeNodes(baseTin, landFaceMask(baseTin, chart), df, q, params);
  cache.input.nodes.reserve(baseIn.nodes.size() + seeds.size());
  cache.input.depth.reserve(baseIn.depth.size() + seeds.size());
  for (const FreeSeed &s : seeds)
  {
    cache.input.nodes.push_back(s.pos);
    cache.input.depth.push_back(s.zP1);
  }
  cache.freeNodes = static_cast<int>(seeds.size());
  for (int it = 0; it < params.odtIters && !seeds.empty(); ++it)
    odtRelaxStep(cache.input, origN, q);
  cache.ct = delaunayConstrained(cache.input.nodes, cache.input.constraints);
  cache.initTin = buildTinField(cache.ct, cache.input.depth);
  return cache;
}

TensionSurfaceResult solveTensionSurface(const TensionOdtCache &cache, const TinField &baseTin,
                                         const SparseChart &chart, const TensionSurfaceParams &params)
{
  TensionSurfaceResult out;
  out.input = cache.input;
  out.tin = cache.initTin;
  out.stats.originalNodes = cache.originalNodes;
  out.stats.freeNodes = cache.freeNodes;
  out.stats.wallNodes = cache.wallNodes;
  if (cache.freeNodes > 0)
  {
    const Quantizer q(chart.scaleX, chart.scaleY, chart.originX, chart.originY);
    GeomorphCtx gctx{&baseTin, &chart, &q, &params};
    AxisCorridor corridor;
    if (params.thalwegWeight > 1e-6)
    {
      corridor = measureAxisCorridors(gctx, cache.input);
      gctx.corridor = &corridor;
    }
    solveAndClampDepths(gctx, cache.ct, out);
  }
  return out;
}

TensionSurfaceResult buildTensionSurface(const TinField &baseTin, const CdtInput &baseIn, const SparseChart &chart,
                                         const TensionSurfaceParams &params)
{
  return solveTensionSurface(prepareTensionMesh(baseTin, baseIn, chart, params), baseTin, chart, params);
}

} // namespace leadline
