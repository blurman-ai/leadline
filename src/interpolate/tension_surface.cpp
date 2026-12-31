#include "interpolate/tension_surface.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <iomanip>
#include <limits>
#include <map>
#include <numeric>
#include <optional>
#include <queue>
#include <set>
#include <sstream>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "cdt.h"
#include "chart_ops.h"
#include "chart_quantizer.h"
#include "dcel.h"
#include "geomorph/bank_pit.h"
#include "geomorph/channel_bed.h"
#include "geomorph/chart_forms.h"
#include "geomorph/quay_seam.h"
#include "geomorph/segment_index.h"
#include "geomorph/skeleton.h"
#include "interpolate/bounded_quadratic.h"
#include "interpolate/channel_bed_mesh.h"
#include "interpolate/chart_object_mesh.h"
#include "interpolate/closed_contour_guide.h"
#include "interpolate/contour_hinge.h"
#include "interpolate/curved_tin.h"
#include "interpolate/depare_index.h"
#include "interpolate/extremum_limiter.h"
#include "interpolate/graded_mesh.h"
#include "interpolate/hormann_profile.h"
#include "interpolate/line_bend.h"
#include "interpolate/sample.h"
#include "interpolate/source_spacing.h"
#include "interpolate/strip_common.h"
#include "land_mask.h"
#include "log.h"
#include "predicates.h"
#include "tin_build.h"
#include "tin_face.h"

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

std::vector<std::vector<int>> freeVertexIncidence(const std::vector<Triangle> &tris, std::size_t nVerts,
                                                  const std::vector<char> &movable)
{
  std::vector<std::vector<int>> inc(nVerts);
  for (std::size_t f = 0; f < tris.size(); ++f)
  {
    for (int v : {tris[f].a, tris[f].b, tris[f].c})
    {
      if (movable[static_cast<std::size_t>(v)] != 0)
      {
        inc[static_cast<std::size_t>(v)].push_back(static_cast<int>(f));
      }
    }
  }
  return inc;
}

void odtRelaxStep(CdtInput &io, const std::vector<char> &movable, const Quantizer &q)
{
  const ConstrainedTriangulation ct = delaunayConstrained(io.nodes, io.constraints);
  const std::vector<std::vector<int>> inc = freeVertexIncidence(ct.mesh.triangles, io.nodes.size(), movable);
  std::set<GridKey> taken = strip_detail::nodeKeySet(io.nodes);
  for (std::size_t v = 0; v < io.nodes.size(); ++v)
  {
    if (movable[v] == 0 || inc[v].size() < 3)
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
    double bendAtU = 0.0; // the weight of v where the bend is measured at u, and the other way round (#230)
    double bendAtV = 0.0;
  };
  std::vector<Edge> edges;
  std::vector<double> rowSum;
  std::vector<double> bendSum;
  std::vector<double> invMass;
  double medianEdgeM = 100.0;
};

// For what must not push away: springs, averages, the limiter.
double conductance(const CotanGraph::Edge &e) { return std::max(e.w, 1e-5); }

// Signed: the weights of a star add up to a plane only with the negative ones of obtuse angles in it (#230).
double halfCot(double ux, double uy, double vx, double vy)
{
  const double dot = ux * vx + uy * vy;
  const double cross = std::abs(ux * vy - uy * vx);
  return std::clamp(0.5 * dot / std::max(cross, 1e-9), -1e3, 1e3);
}

void accumulateFaceCotan(const Triangle &t, const WorldTri &w, std::vector<double> &mass,
                         std::map<std::pair<int, int>, double> &edgeW)
{
  const double thirdArea = worldTriArea(w) / 3.0;
  mass[t.a] += thirdArea;
  mass[t.b] += thirdArea;
  mass[t.c] += thirdArea;
  const std::array<std::tuple<int, int, double>, 3> eList = {{
      {t.b, t.c, halfCot(w.bx - w.ax, w.by - w.ay, w.cx - w.ax, w.cy - w.ay)},
      {t.c, t.a, halfCot(w.ax - w.bx, w.ay - w.by, w.cx - w.bx, w.cy - w.by)},
      {t.a, t.b, halfCot(w.ax - w.cx, w.ay - w.cy, w.bx - w.cx, w.by - w.cy)},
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
    g.edges.push_back(CotanGraph::Edge{kv.first, kv.second, w, w, w});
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
  g.bendSum = g.rowSum;
  return g;
}

void harmonicWarmStart(const CotanGraph &g, int origN, int iters, std::vector<double> &z)
{
  std::vector<double> num(z.size(), 0.0);
  std::vector<double> sum(z.size(), 0.0);
  for (const CotanGraph::Edge &e : g.edges)
  {
    sum[e.u] += conductance(e);
    sum[e.v] += conductance(e);
  }
  for (int it = 0; it < iters; ++it)
  {
    std::fill(num.begin(), num.end(), 0.0);
    for (const CotanGraph::Edge &e : g.edges)
    {
      num[e.u] += conductance(e) * z[e.v];
      num[e.v] += conductance(e) * z[e.u];
    }
    for (std::size_t i = static_cast<std::size_t>(origN); i < z.size(); ++i)
    {
      if (sum[i] > 1e-12)
      {
        z[i] = num[i] / sum[i];
      }
    }
  }
}

// Both Laplacians by rows. A row sums its neighbours by their number.
struct TensionRows
{
  std::vector<std::size_t> from;
  std::vector<int> at;
  std::vector<double> w;     // where the bend is measured at the vertex of the row
  std::vector<double> wBack; // where it is measured at the neighbour
  std::vector<double> wTension;

  void build(const CotanGraph &g, const CotanGraph *gTension)
  {
    from.assign(g.rowSum.size() + 1, 0);
    for (const CotanGraph::Edge &e : g.edges)
    {
      ++from[static_cast<std::size_t>(e.u) + 1];
      ++from[static_cast<std::size_t>(e.v) + 1];
    }
    std::partial_sum(from.begin(), from.end(), from.begin());
    at.resize(from.back());
    w.resize(from.back());
    wBack.resize(from.back());
    wTension.resize(from.back());
    std::vector<std::size_t> next(from.begin(), from.end() - 1);
    for (std::size_t k = 0; k < g.edges.size(); ++k)
    {
      const CotanGraph::Edge &e = g.edges[k];
      const double tension = gTension != nullptr ? gTension->edges[k].w : e.w;
      for (const bool first : {true, false})
      {
        const std::size_t to = next[static_cast<std::size_t>(first ? e.u : e.v)]++;
        at[to] = first ? e.v : e.u;
        w[to] = first ? e.bendAtU : e.bendAtV;
        wBack[to] = first ? e.bendAtV : e.bendAtU;
        wTension[to] = tension;
      }
    }
  }
};

struct PcgWork
{
  const CotanGraph *g = nullptr;
  const CotanGraph *gTension = nullptr; // #204: Laplacian whose weights carry the local tension boost
  const std::vector<bool> *zeroCurv = nullptr;
  const std::vector<double> *diagPen = nullptr;
  int origN = 0;
  double epsHarm = 0.0;
  std::vector<double> lvTension;
  std::vector<double> scaled;
  TensionRows rows; // built at the first product
  WorkerTeam team;
};

void bothLaplacians(PcgWork &wk, const std::vector<double> &v, std::size_t begin, std::size_t end)
{
  const TensionRows &rows = wk.rows;
  const std::vector<double> &rowTension = wk.gTension != nullptr ? wk.gTension->rowSum : wk.g->rowSum;
  const bool anyMask = wk.zeroCurv != nullptr && !wk.zeroCurv->empty();
  for (std::size_t i = begin; i < end; ++i)
  {
    double plain = wk.g->bendSum[i] * v[i];
    double tension = rowTension[i] * v[i];
    for (std::size_t k = rows.from[i]; k < rows.from[i + 1]; ++k)
    {
      const double x = v[static_cast<std::size_t>(rows.at[k])];
      plain -= rows.w[k] * x;
      tension -= rows.wTension[k] * x;
    }
    wk.scaled[i] = anyMask && (*wk.zeroCurv)[i] ? 0.0 : wk.g->invMass[i] * plain;
    wk.lvTension[i] = tension;
  }
}

void bendAndStretch(const PcgWork &wk, const std::vector<double> &v, std::size_t begin, std::size_t end,
                    std::vector<double> &out)
{
  const TensionRows &rows = wk.rows;
  const bool hasPen = wk.diagPen != nullptr && !wk.diagPen->empty();
  for (std::size_t i = begin; i < end; ++i)
  {
    if (i < static_cast<std::size_t>(wk.origN))
    {
      out[i] = 0.0;
      continue;
    }
    double sum = wk.g->bendSum[i] * wk.scaled[i];
    for (std::size_t k = rows.from[i]; k < rows.from[i + 1]; ++k)
    {
      sum -= rows.wBack[k] * wk.scaled[static_cast<std::size_t>(rows.at[k])];
    }
    out[i] = sum + (wk.epsHarm * wk.lvTension[i] + (hasPen ? (*wk.diagPen)[i] * v[i] : 0.0));
  }
}

void applyTensionH(PcgWork &wk, const std::vector<double> &v, std::vector<double> &out)
{
  const std::size_t n = v.size();
  if (wk.rows.from.empty())
  {
    wk.rows.build(*wk.g, wk.gTension);
  }
  wk.lvTension.resize(n);
  wk.scaled.resize(n);
  wk.team.each(n, [&](std::size_t begin, std::size_t end) { bothLaplacians(wk, v, begin, end); });
  out.resize(n);
  wk.team.each(n, [&](std::size_t begin, std::size_t end) { bendAndStretch(wk, v, begin, end, out); });
}

// The diagonal of the operator over the free vertices; zero where nothing holds a vertex to the water.
std::vector<double> diagonalOf(const PcgWork &wk)
{
  const CotanGraph &g = *wk.g;
  const std::vector<double> &tension = wk.gTension != nullptr ? wk.gTension->rowSum : g.rowSum;
  const auto bend = [&wk, &g](int at, double w)
  {
    const auto i = static_cast<std::size_t>(at);
    const bool hinged = wk.zeroCurv != nullptr && !wk.zeroCurv->empty() && (*wk.zeroCurv)[i];
    return hinged ? 0.0 : g.invMass[i] * w * w;
  };
  std::vector<double> out(g.rowSum.size(), 0.0);
  for (std::size_t i = 0; i < out.size(); ++i)
  {
    const double pen = wk.diagPen != nullptr && !wk.diagPen->empty() ? (*wk.diagPen)[i] : 0.0;
    out[i] = bend(static_cast<int>(i), g.bendSum[i]) + wk.epsHarm * tension[i] + pen;
  }
  for (const CotanGraph::Edge &e : g.edges)
  {
    out[static_cast<std::size_t>(e.u)] += bend(e.v, e.bendAtV);
    out[static_cast<std::size_t>(e.v)] += bend(e.u, e.bendAtU);
  }
  std::fill(out.begin(), out.begin() + wk.origN, 0.0);
  std::replace_if(out.begin(), out.end(), [](double d) { return d <= 1e-12; }, 0.0);
  return out;
}

struct SsorPrecond
{
  // The free neighbours of every vertex on one side of it in the order of the sweep.
  struct Side
  {
    std::vector<int> from;
    std::vector<int> at;
    std::vector<double> w;

    [[nodiscard]] double sum(std::size_t i, double start, const std::vector<double> &x) const
    {
      double out = start;
      for (auto p = static_cast<std::size_t>(from[i]); p < static_cast<std::size_t>(from[i + 1]); ++p)
      {
        out += w[p] * x[static_cast<std::size_t>(at[p])];
      }
      return out;
    }
  };

  int origN = 0;
  Side before;
  Side after;
  std::vector<double> diag;
  std::vector<double> invDiag;
  std::vector<double> mass;
  std::vector<double> tmp;

  // Calls with the row, the other vertex and the weight of every edge between free vertices.
  template <class Call> void eachOnSide(const CotanGraph &g, bool earlier, const Call &call) const
  {
    for (const CotanGraph::Edge &e : g.edges)
    {
      const auto [low, high] = std::minmax(e.u, e.v);
      if (low >= origN)
      {
        call(static_cast<std::size_t>(earlier ? high : low), earlier ? low : high, e.w);
      }
    }
  }

  [[nodiscard]] Side sideOf(const CotanGraph &g, bool earlier) const
  {
    Side out;
    out.from.assign(g.rowSum.size() + 1, 0);
    eachOnSide(g, earlier, [&out](std::size_t row, int, double) { ++out.from[row + 1]; });
    std::partial_sum(out.from.begin(), out.from.end(), out.from.begin());
    out.at.resize(static_cast<std::size_t>(out.from.back()));
    out.w.resize(out.at.size());
    std::vector<int> next(out.from.begin(), out.from.end() - 1);
    eachOnSide(g, earlier,
               [&](std::size_t row, int other, double w)
               {
                 const auto p = static_cast<std::size_t>(next[row]++);
                 out.at[p] = other;
                 out.w[p] = w;
               });
    return out;
  }

  void build(const CotanGraph &g, const CotanGraph *gTension, const std::vector<double> *diagPen, double epsHarm)
  {
    const std::size_t n = g.rowSum.size();
    const bool hasPen = diagPen != nullptr && !diagPen->empty();
    const std::vector<double> &harmRow = gTension != nullptr ? gTension->rowSum : g.rowSum;
    diag.assign(n, 0.0);
    invDiag.assign(n, 0.0);
    mass.assign(n, 1.0);
    tmp.assign(n, 0.0);
    before = sideOf(g, true);
    after = sideOf(g, false);
    for (std::size_t i = static_cast<std::size_t>(origN); i < n; ++i)
    {
      mass[i] = 1.0 / std::max(g.invMass[i], 1e-12);
      const double extra = std::max(0.0, epsHarm * harmRow[i] + (hasPen ? (*diagPen)[i] : 0.0));
      const double d = g.rowSum[i] + std::sqrt(mass[i] * extra);
      diag[i] = d;
      invDiag[i] = d > 1e-12 ? 1.0 / d : 0.0;
    }
  }

  void forwardSweep(const std::vector<double> &rhs, std::vector<double> &out) const
  {
    for (std::size_t i = static_cast<std::size_t>(origN); i < diag.size(); ++i)
    {
      out[i] = before.sum(i, rhs[i], out) * invDiag[i];
    }
  }

  void backwardSweep(std::vector<double> &out) const
  {
    for (std::size_t i = diag.size(); i-- > static_cast<std::size_t>(origN);)
    {
      out[i] = after.sum(i, out[i] * diag[i], out) * invDiag[i];
    }
  }

  void applySingle(const std::vector<double> &rhs, std::vector<double> &out) const
  {
    forwardSweep(rhs, out);
    backwardSweep(out);
  }

  void apply(const std::vector<double> &rhs, std::vector<double> &z)
  {
    applySingle(rhs, tmp);
    for (std::size_t i = static_cast<std::size_t>(origN); i < diag.size(); ++i)
    {
      tmp[i] *= mass[i];
    }
    applySingle(tmp, z);
  }
};

struct PcgState
{
  SsorPrecond *precond = nullptr;
  int origN = 0;
  std::vector<double> r;
  std::vector<double> zPre;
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
  for (std::size_t i = static_cast<std::size_t>(st.origN); i < z.size(); ++i)
  {
    z[i] += alpha * st.pDir[i];
    st.r[i] -= alpha * st.ap[i];
  }
  st.precond->apply(st.r, st.zPre);
  double rzNew = 0.0;
  for (std::size_t i = static_cast<std::size_t>(st.origN); i < z.size(); ++i)
  {
    rzNew += st.r[i] * st.zPre[i];
  }
  const double beta = rzNew / rz;
  for (std::size_t i = static_cast<std::size_t>(st.origN); i < z.size(); ++i)
  {
    st.pDir[i] = st.zPre[i] + beta * st.pDir[i];
  }
  return rzNew;
}

struct TensionSolveCfg
{
  const std::vector<bool> *zeroCurv = nullptr;
  const std::vector<double> *diagPen = nullptr;
  const std::vector<double> *rhsPen = nullptr;
  const CotanGraph *gTension = nullptr; // #204: null keeps the frozen scalar-tension operator
  int origN = 0;
  double epsHarm = 0.0;
  int maxIters = 0;
  bool *hitCap = nullptr;
};

// Diagnostic (LL_DIAG env): true residual b - Hz on free nodes after the capped PCG, absolute and relative to b.
void reportPcgResidual(PcgWork &wk, const TensionSolveCfg &cfg, const std::vector<double> &z, int iters)
{
  if (std::getenv("LL_DIAG") == nullptr)
  {
    return;
  }
  std::vector<double> hz;
  applyTensionH(wk, z, hz);
  const bool hasRhs = cfg.rhsPen != nullptr && !cfg.rhsPen->empty();
  double bn = 0.0;
  double rn = 0.0;
  for (std::size_t i = static_cast<std::size_t>(cfg.origN); i < z.size(); ++i)
  {
    const double b = hasRhs ? (*cfg.rhsPen)[i] : 0.0;
    bn += b * b;
    rn += (b - hz[i]) * (b - hz[i]);
  }
  const std::optional<double> ratio = pcgRelativeResidual(std::sqrt(rn), std::sqrt(bn));
  if (ratio.has_value())
  {
    std::fprintf(stderr, "DIAG pcg iters=%d free=%zu rN=%.6g rN/b=%.6g\n", iters,
                 z.size() - static_cast<std::size_t>(cfg.origN), std::sqrt(rn), *ratio);
    return;
  }
  std::fprintf(stderr, "DIAG pcg iters=%d free=%zu rN=%.6g rN/b=n/a (no rhs)\n", iters,
               z.size() - static_cast<std::size_t>(cfg.origN), std::sqrt(rn));
}

void notePcgCap(const TensionSolveCfg &cfg, int it, double rz)
{
  const bool hitCap = (it == cfg.maxIters && rz > 1e-18);
  if (cfg.hitCap != nullptr)
  {
    *cfg.hitCap = hitCap;
  }
  if (hitCap)
  {
    std::fprintf(stderr, "WARN pcg hit cap=%d rz=%.6g\n", cfg.maxIters, rz);
  }
}

double initPcgResidual(PcgWork &wk, const TensionSolveCfg &cfg, const std::vector<double> &z, PcgState &st)
{
  applyTensionH(wk, z, st.r);
  const bool hasRhs = cfg.rhsPen != nullptr && !cfg.rhsPen->empty();
  for (std::size_t i = static_cast<std::size_t>(cfg.origN); i < z.size(); ++i)
  {
    st.r[i] = (hasRhs ? (*cfg.rhsPen)[i] : 0.0) - st.r[i];
  }
  st.precond->apply(st.r, st.zPre);
  double rz = 0.0;
  for (std::size_t i = static_cast<std::size_t>(cfg.origN); i < z.size(); ++i)
  {
    st.pDir[i] = st.zPre[i];
    rz += st.r[i] * st.zPre[i];
  }
  return rz;
}

int solveTensionPcg(const CotanGraph &g, const TensionSolveCfg &cfg, std::vector<double> &z)
{
  if (cfg.maxIters <= 0)
  {
    return 0;
  }
  SsorPrecond precond;
  precond.origN = cfg.origN;
  precond.build(g, cfg.gTension, cfg.diagPen, cfg.epsHarm);
  PcgWork wk{&g, cfg.gTension, cfg.zeroCurv, cfg.diagPen, cfg.origN, cfg.epsHarm, {}, {}, {}, {}};
  PcgState st{&precond, cfg.origN, {}, std::vector<double>(z.size(), 0.0), std::vector<double>(z.size(), 0.0), {}};
  double rz = initPcgResidual(wk, cfg, z, st);
  int it = 0;
  for (; it < cfg.maxIters && rz > 1e-18; ++it)
  {
    applyTensionH(wk, st.pDir, st.ap);
    rz = pcgStep(st, rz, z);
  }
  notePcgCap(cfg, it, rz);
  reportPcgResidual(wk, cfg, z, it);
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

// #212: half the chart bracket interval (the two rungs bracketing z); zero outside the ladder.
double bracketDeviationHalfGap(const std::vector<double> &levels, double z)
{
  if (levels.size() < 2)
  {
    return 0.0;
  }
  const auto it = std::lower_bound(levels.begin(), levels.end(), z);
  if (it != levels.end() && *it == z)
  {
    if (it + 1 != levels.end())
    {
      return 0.5 * (*(it + 1) - *it);
    }
    return 0.5 * (*it - *(it - 1));
  }
  if (it == levels.begin() || it == levels.end())
  {
    return 0.0;
  }
  return 0.5 * (*it - *(it - 1));
}

struct ClampCtx
{
  const std::vector<double> *levels = nullptr;
  const std::optional<DepareIndex> *depare = nullptr;
  TensionSurfaceStats *stats = nullptr;
  bool boundDeviation = false;
};

struct FreeClampTarget
{
  Point pt;
  double zRef = 0.0;
  double zP1 = 0.0;
};

void applyBracketDeviation(const FreeClampTarget &t, const ClampCtx &ctx, double &z, double &lo, double &hi)
{
  const double half = ctx.boundDeviation ? bracketDeviationHalfGap(*ctx.levels, t.zP1) : 0.0;
  if (!(half > 0.0))
  {
    return;
  }
  const double devLo = t.zP1 - half;
  const double devHi = t.zP1 + half;
  if (z < devLo || z > devHi)
  {
    z = std::clamp(z, devLo, devHi);
    ++ctx.stats->bracketDeviationClamped;
  }
  const bool intersects = std::max(lo, devLo) < std::min(hi, devHi);
  lo = intersects ? std::max(lo, devLo) : devLo;
  hi = intersects ? std::min(hi, devHi) : devHi;
}

bool clampToDepare(const std::optional<DepareRange> &area, double lo, double hi, double &z)
{
  if (!area.has_value())
  {
    return false;
  }
  // The contour and sounding evidence outranks the depth-area fill, so the two brackets must overlap. For an area
  // dredged to one depth that is the least depth in it (S-57 DRVAL1), and nothing tells the greatest. It is no evidence
  // of a depth past the charted lines either (rule D4): there it would hold single vertices of the mesh down (#303).
  const double deepest = area->zmax > area->zmin ? area->zmax : std::numeric_limits<double>::infinity();
  const double dLo = std::max(lo, area->zmin);
  const double dHi = std::min(hi, deepest);
  if (dLo >= dHi || (z >= dLo && z <= dHi))
  {
    return false;
  }
  z = std::clamp(z, dLo, dHi);
  return true;
}

void clampOneFreeVertex(const FreeClampTarget &t, const ClampCtx &ctx, double &z)
{
  auto [lo, hi] = stripBracketOf(t.zRef, *ctx.levels);
  applyBracketDeviation(t, ctx, z, lo, hi);
  if (lo < hi && (z < lo || z > hi))
  {
    z = std::clamp(z, lo, hi);
    ++ctx.stats->bracketClamped;
  }
  const std::optional<DepareRange> area = ctx.depare->has_value() ? (*ctx.depare)->containing(t.pt) : std::nullopt;
  if (clampToDepare(area, lo, hi, z))
  {
    ++ctx.stats->depareClamped;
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

// `bend` is that of lineBends: the turn of the line, made positive where it opens towards deeper water.
std::vector<double> bendToDeep(const CotanGraph &g, const CdtInput &in, const Quantizer &q,
                               const std::vector<double> &zWork, const std::vector<std::array<double, 2>> &bend)
{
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
    if (nd > 1e-6)
      c[i] = (bend[i][0] * deepDir[i][0] + bend[i][1] * deepDir[i][1]) / nd;
  }
  return c;
}

constexpr double kNoCorridor = std::numeric_limits<double>::infinity();

// Inputs of the Fritsch-Carlson contour-normal penalty.
struct FcPenaltyInput
{
  const CotanGraph *g = nullptr;
  const CdtInput *in = nullptr;
  const Quantizer *q = nullptr;
  const std::vector<double> *zWork = nullptr; // solve-space depths the edge slopes are read from
  const TensionSurfaceParams *params = nullptr;
  const std::vector<double> *zReal = nullptr; // pre-transform depths; chart-exact at contour vertices
  const LevelLines *ll = nullptr;             // chart ladder; null disables the corridor caps
  double effPower = 1.0;
  TensionSurfaceStats *stats = nullptr;
};

// The two nearest different chart objects of a node and the way to them along the mesh, in metres (#298).
struct NearObjects
{
  std::array<int, 2> object{-1, -1};
  std::array<double, 2> distM{kNoCorridor, kNoCorridor};
};

// Per-vertex evidence the penalty reads: side slopes, plan bend toward deeper water (P3) and the #227
// corridor caps [shallow side, deep side].
struct FcSlopes
{
  std::vector<int> object; // chart object of every charted node
  std::vector<NearObjects> near;
  ContourSlopes cs;
  std::vector<double> cDeep;
  std::vector<std::array<double, 2>> cap; // empty = no capping; kNoCorridor where a side has no strip
  int capped = 0;
};

// Depth in solve space: the power transform is monotone, so the monotone region maps 1:1 into it.
double solveDepth(double z, double effPower) { return std::abs(effPower - 1.0) > 1e-9 ? std::pow(z, effPower) : z; }

// #227: 3x the strip secant from vertex i to ladder rung kk (rung gap / strip width), the sufficient
// monotone region of Fritsch & Carlson 1980. kNoCorridor at a ladder end or without rung geometry.
double stripCorridorCap(const FcPenaltyInput &x, std::size_t i, int kk)
{
  if (kk < 0 || kk >= static_cast<int>(x.ll->levels.size()))
  {
    return kNoCorridor;
  }
  const Point &p = x.in->nodes[i];
  double w = 0.0;
  if (!rungDistanceM(*x.ll, kk, {static_cast<double>(p.x), static_cast<double>(p.y)}, *x.q, w))
  {
    return kNoCorridor;
  }
  const double zRung = solveDepth(x.ll->levels[static_cast<std::size_t>(kk)], x.effPower);
  return 3.0 * std::abs(zRung - (*x.zWork)[i]) / w;
}

std::vector<std::array<double, 2>> contourCorridorCaps(const FcPenaltyInput &x, const std::vector<bool> &isContour)
{
  std::vector<std::array<double, 2>> cap(x.in->nodes.size(), {kNoCorridor, kNoCorridor});
  for (std::size_t i = 0; i < cap.size(); ++i)
  {
    if (!isContour[i])
    {
      continue;
    }
    const int k = strip_detail::findLevelIndex(x.ll->levels, (*x.zReal)[i]);
    if (k >= 0)
    {
      cap[i] = {stripCorridorCap(x, i, k - 1), stripCorridorCap(x, i, k + 1)};
    }
  }
  return cap;
}

// World length in metres of the graph edge between nodes u and v.
double nodeDistanceM(const FcPenaltyInput &x, std::size_t u, std::size_t v)
{
  return std::max(1e-3, strip_detail::worldLen(*x.q, static_cast<double>(x.in->nodes[u].x - x.in->nodes[v].x),
                                               static_cast<double>(x.in->nodes[u].y - x.in->nodes[v].y)));
}

std::vector<int> chartObjectsOf(const CdtInput &mesh, int origN)
{
  CdtInput charted;
  charted.nodes.assign(mesh.nodes.begin(), mesh.nodes.begin() + origN);
  charted.depth.assign(mesh.depth.begin(), mesh.depth.begin() + origN);
  charted.wallNode.assign(mesh.wallNode.begin(), mesh.wallNode.begin() + origN);
  std::copy_if(mesh.constraints.begin(), mesh.constraints.end(), std::back_inserter(charted.constraints),
               [&](const ConstraintSegment &c) { return c.u < origN && c.v < origN; });
  return labelChartObjects(charted);
}

// Dijkstra from all charted nodes at once; a node is passed on once for each of its two nearest objects.
std::vector<NearObjects> nearObjectsOf(const FcPenaltyInput &x, const std::vector<int> &object)
{
  const DistAdj next = buildDistAdj(*x.g, x.in->nodes, *x.q);
  using Step = std::tuple<double, int, int>; // metres, node, object
  std::priority_queue<Step, std::vector<Step>, std::greater<>> open;
  for (std::size_t i = 0; i < object.size(); ++i)
  {
    open.push({0.0, static_cast<int>(i), object[i]});
  }
  std::vector<NearObjects> out(next.size());
  while (!open.empty())
  {
    const auto [dist, node, from] = open.top();
    open.pop();
    NearObjects &n = out[node];
    if (n.object[0] == from || n.object[1] >= 0)
    {
      continue;
    }
    const std::size_t k = n.object[0] < 0 ? 0 : 1;
    n.object[k] = from;
    n.distM[k] = dist;
    for (const auto &[other, d] : next[node])
    {
      open.push({dist + d, other, from});
    }
  }
  return out;
}

std::vector<std::array<double, 2>> metresOf(const FcPenaltyInput &x)
{
  std::vector<std::array<double, 2>> out(x.in->nodes.size());
  std::transform(x.in->nodes.begin(), x.in->nodes.end(), out.begin(),
                 [&x](const Point &p) { return std::array<double, 2>{x.q->toWorldX(p.x), x.q->toWorldY(p.y)}; });
  return out;
}

// #316: the width of the strip beside each charted line, at its nodes: the median way to the next chart object, every
// node counted by the length of line it stands for. Infinite where there is no other object.
std::vector<double> stripWidths(const FcPenaltyInput &x, const FcSlopes &s)
{
  std::map<int, std::vector<std::pair<double, double>>> ways; // object -> way, metres of line
  for (const ConstraintSegment &c : x.in->constraints)
  {
    const auto u = static_cast<std::size_t>(c.u);
    const auto v = static_cast<std::size_t>(c.v);
    if (!c.wall && u < s.object.size() && v < s.object.size())
    {
      const double half = 0.5 * nodeDistanceM(x, u, v);
      ways[s.object[u]].push_back({s.near[u].distM[1], half});
      ways[s.object[v]].push_back({s.near[v].distM[1], half});
    }
  }
  std::map<int, double> width;
  for (auto &[object, way] : ways)
  {
    std::sort(way.begin(), way.end());
    double left =
        0.5 * std::accumulate(way.begin(), way.end(), 0.0, [](double sum, const auto &w) { return sum + w.second; });
    const auto mid = std::find_if(way.begin(), way.end(), [&](const auto &w) { return (left -= w.second) <= 0.0; });
    width[object] = mid == way.end() ? way.back().first : mid->first;
  }
  std::vector<double> out(s.object.size(), kNoCorridor);
  std::transform(s.object.begin(), s.object.end(), out.begin(),
                 [&](int object) { return width.count(object) != 0 ? width[object] : kNoCorridor; });
  return out;
}

FcSlopes fcSlopesOf(const FcPenaltyInput &x)
{
  FcSlopes s;
  s.cs = computeContourSlopes(*x.g, *x.in, *x.q, *x.zWork);
  s.object = chartObjectsOf(*x.in, x.stats->fixedNodes);
  s.near = nearObjectsOf(x, s.object);
  if (std::abs(x.params->planCurvGain) > 1e-9)
  {
    s.cDeep = bendToDeep(*x.g, *x.in, *x.q, *x.zWork, lineBends(metresOf(x), x.in->constraints, stripWidths(x, s)));
  }
  if (x.ll != nullptr && x.params->normalCorridorCap)
  {
    s.cap = contourCorridorCaps(x, s.cs.isContour);
  }
  return s;
}

// Harmonic mean of the two side slopes, modulated by the signed plan curvature toward deeper water (P3).
double fcNormalSlope(const FcPenaltyInput &x, const FcSlopes &s, int ci)
{
  const double harm = 2.0 * s.cs.sMinus[static_cast<std::size_t>(ci)] * s.cs.sPlus[static_cast<std::size_t>(ci)] /
                      (s.cs.sMinus[static_cast<std::size_t>(ci)] + s.cs.sPlus[static_cast<std::size_t>(ci)]);
  if (s.cDeep.empty())
  {
    return harm;
  }
  return harm * std::clamp(1.0 + x.params->planCurvGain * s.cDeep[static_cast<std::size_t>(ci)], 0.25, 2.5);
}

// The cap of the strip the neighbour feeds; a missing secant on that side falls back to the other
// side (the one-sided corridor of a ladder end).
double fcCorridorOf(const FcSlopes &s, int ci, int side)
{
  if (s.cap.empty())
  {
    return kNoCorridor;
  }
  const double own = s.cap[static_cast<std::size_t>(ci)][static_cast<std::size_t>(side)];
  return own == kNoCorridor ? s.cap[static_cast<std::size_t>(ci)][static_cast<std::size_t>(side == 0 ? 1 : 0)] : own;
}

// #298: how much of the slope at the line is left at node v, d metres off: the cubic of Fritsch & Carlson goes
// over into the slope of the chart as (1 - t)^2, t = the part of the way from the line to the next chart object.
double lineSlopeShare(const FcSlopes &s, std::size_t line, std::size_t v, double d)
{
  const NearObjects &n = s.near[v];
  const double beyond = n.distM[line < s.object.size() && n.object[0] == s.object[line] ? 1 : 0];
  const double left = std::isfinite(beyond) ? beyond / (d + beyond) : 1.0;
  return left * left;
}

// Edge e joins the contour vertex ci to the non-contour neighbour fj, and ci has slope evidence on
// both sides (the harmonic mean needs it).
bool fcEdgeEnds(const FcSlopes &s, const CotanGraph::Edge &e, int &ci, int &fj)
{
  const auto isContour = [&](int v) { return s.cs.isContour[static_cast<std::size_t>(v)]; };
  ci = isContour(e.u) ? e.u : (isContour(e.v) ? e.v : -1);
  fj = isContour(e.u) ? e.v : e.u;
  if (ci < 0 || isContour(fj))
  {
    return false;
  }
  const auto u = static_cast<std::size_t>(ci);
  return s.cs.sMinus[u] > 1e-9 && s.cs.sPlus[u] > 1e-9;
}

// One graph edge from a contour vertex ci to a non-contour neighbour fj: a soft spring to the curve that
// leaves ci with the normal slope sFc and meets the chart where the strip ends (#298).
void addFcEdgePenalty(FcPenalty &out, const FcPenaltyInput &x, FcSlopes &s, const CotanGraph::Edge &e)
{
  int ci = -1;
  int fj = -1;
  if (!fcEdgeEnds(s, e, ci, fj))
  {
    return;
  }
  const auto u = static_cast<std::size_t>(ci);
  const auto v = static_cast<std::size_t>(fj);
  const double d = nodeDistanceM(x, u, v);
  const double sl = ((*x.zWork)[v] - (*x.zWork)[u]) / d;
  if (std::abs(sl) <= 1e-12)
  {
    return;
  }
  double sFc = fcNormalSlope(x, s, ci);
  const double sCap = fcCorridorOf(s, ci, sl > 0.0 ? 1 : 0); // a deep-side neighbour feeds the deep strip
  if (sCap < sFc)
  {
    sFc = sCap;
    ++s.capped;
  }
  const double cosTheta = sl / (sl > 0.0 ? s.cs.sPlus[u] : s.cs.sMinus[u]);
  const double slope = sl + (cosTheta * sFc - sl) * lineSlopeShare(s, u, v, d);
  const double wt = x.params->fcNormalWeight * conductance(e) / (d * d);
  out.diag[v] += wt;
  out.rhs[v] += wt * ((*x.zWork)[u] + d * slope);
}

// Fritsch & Carlson (1980, SIAM J. Numer. Anal. 17(2):238-246) monotone harmonic-mean normal slope
// on non-wall contour vertices, optionally modulated by signed plan curvature toward deeper water.
//
// #227 corridor cap (opt-in `normalCorridorCap`, `ll` set): the max-over-edges evidence the harmonic
// mean reads can exceed a strip's own average slope by an order of magnitude wherever a steep isobath
// package faces a wide plain (measured: 6.5-7 % of vertex-strips violate the monotone corridor). The
// chart-readable guard is the strip the vertex feeds: the slope toward a neighbour is capped at 3x
// that side's strip secant, in solve space.
FcPenalty buildFcPenalty(const FcPenaltyInput &x)
{
  FcSlopes s = fcSlopesOf(x);
  FcPenalty out{std::vector<double>(x.in->nodes.size(), 0.0), std::vector<double>(x.in->nodes.size(), 0.0)};
  for (const CotanGraph::Edge &e : x.g->edges)
  {
    addFcEdgePenalty(out, x, s, e);
  }
  x.stats->normalCorridorCapped = s.capped;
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
  std::vector<double> nc(n), ns(n), sum(n);
  for (const CotanGraph::Edge &e : g.edges)
  {
    sum[e.u] += conductance(e);
    sum[e.v] += conductance(e);
  }
  for (int it = 0; it < iters; ++it)
  {
    std::fill(nc.begin(), nc.end(), 0.0);
    std::fill(ns.begin(), ns.end(), 0.0);
    for (const CotanGraph::Edge &e : g.edges)
    {
      nc[e.u] += conductance(e) * f.c2[e.v];
      ns[e.u] += conductance(e) * f.s2[e.v];
      nc[e.v] += conductance(e) * f.c2[e.u];
      ns[e.v] += conductance(e) * f.s2[e.u];
    }
    for (std::size_t i = 0; i < n; ++i)
    {
      if (!f.pinned[i] && sum[i] > 1e-12)
      {
        f.c2[i] = nc[i] / sum[i];
        f.s2[i] = ns[i] / sum[i];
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

// What the neighbours of a vertex pull on a plane: the sum of weight times offset, and of weight times offset squared.
struct StarMoments
{
  double x = 0.0;
  double y = 0.0;
  double xx = 0.0;
  double xy = 0.0;
  double yy = 0.0;

  void add(double w, const std::array<double, 2> &d)
  {
    x += w * d[0];
    y += w * d[1];
    xx += w * d[0] * d[0];
    xy += w * d[0] * d[1];
    yy += w * d[1] * d[1];
  }
};

// The tilt (a, b) that brings the pull of the boosted star back to that of the plain one; none for a star on one line.
std::optional<std::array<double, 2>> tiltOf(const StarMoments &boosted, const StarMoments &plain)
{
  const double det = boosted.xx * boosted.yy - boosted.xy * boosted.xy;
  const double trace = boosted.xx + boosted.yy;
  if (det <= 1e-6 * trace * trace)
  {
    return std::nullopt;
  }
  const double dx = plain.x - boosted.x;
  const double dy = plain.y - boosted.y;
  return std::array<double, 2>{(boosted.yy * dx - boosted.xy * dy) / det, (boosted.xx * dy - boosted.xy * dx) / det};
}

std::array<double, 2> offsetOf(const CotanGraph::Edge &e, const CdtInput &in, const Quantizer &q)
{
  return {q.toWorldX(in.nodes[e.v].x) - q.toWorldX(in.nodes[e.u].x),
          q.toWorldY(in.nodes[e.v].y) - q.toWorldY(in.nodes[e.u].y)};
}

double tiltedBy(const std::array<double, 2> &tilt, const std::array<double, 2> &d)
{
  return tilt[0] * d[0] + tilt[1] * d[1];
}

using Tilts = std::vector<std::optional<std::array<double, 2>>>;

// A star that would need to turn a weight over goes back to its plain weights.
void dropTurnedOver(const CotanGraph &g, const std::vector<std::array<double, 2>> &offset, Tilts &tilts)
{
  for (std::size_t k = 0; k < g.edges.size(); ++k)
  {
    for (const int at : {g.edges[k].u, g.edges[k].v})
    {
      auto &tilt = tilts[static_cast<std::size_t>(at)];
      if (tilt && std::abs(tiltedBy(*tilt, offset[k])) >= 1.0)
      {
        tilt.reset();
      }
    }
  }
}

Tilts tiltsOf(const CotanGraph &g, const CotanGraph &plain, const std::vector<std::array<double, 2>> &offset)
{
  const std::size_t n = g.rowSum.size();
  std::vector<StarMoments> now(n);
  std::vector<StarMoments> should(n);
  for (std::size_t k = 0; k < g.edges.size(); ++k)
  {
    const CotanGraph::Edge &e = g.edges[k];
    const std::array<double, 2> back = {-offset[k][0], -offset[k][1]};
    now[e.u].add(e.w, offset[k]);
    now[e.v].add(e.w, back);
    should[e.u].add(plain.edges[k].w, offset[k]);
    should[e.v].add(plain.edges[k].w, back);
  }
  Tilts out(n);
  std::transform(now.begin(), now.end(), should.begin(), out.begin(), tiltOf);
  dropTurnedOver(g, offset, out);
  return out;
}

// #230: boosted weights take a plane for a bend and dent single vertices. Every star is tilted, or left plain, until it
// feels a plane as the plain weights do; the boost stays in what is truly bent.
void keepPlanes(const CdtInput &in, const Quantizer &q, const CotanGraph &plain, CotanGraph &g)
{
  std::vector<std::array<double, 2>> offset(g.edges.size());
  std::transform(g.edges.begin(), g.edges.end(), offset.begin(),
                 [&](const CotanGraph::Edge &e) { return offsetOf(e, in, q); });
  const Tilts tilt = tiltsOf(g, plain, offset);
  std::fill(g.bendSum.begin(), g.bendSum.end(), 0.0);
  for (std::size_t k = 0; k < g.edges.size(); ++k)
  {
    CotanGraph::Edge &e = g.edges[k];
    const double unboosted = plain.edges[k].w;
    e.bendAtU = tilt[e.u] ? e.w * (1.0 + tiltedBy(*tilt[e.u], offset[k])) : unboosted;
    e.bendAtV = tilt[e.v] ? e.w * (1.0 - tiltedBy(*tilt[e.v], offset[k])) : unboosted;
    g.bendSum[e.u] += e.bendAtU;
    g.bendSum[e.v] += e.bendAtV;
  }
}

// P8: Merwade et al. (2006) along-contour-strike anisotropic cotangent weights on the TIN.
void applyStrikeAnisotropy(const CdtInput &in, const Quantizer &q, double gain, CotanGraph &g)
{
  OrientationField f = initContourOrientation(in, q);
  diffuseOrientation(g, 40, f);
  scaleGraphByOrientation(in, q, f, gain, g);
}

// #238: channel axes from the source-evidence detector (geomorph/channel_axes), one entry per supported
// axis segment in world m with its half-width. Shared evidence for the axis boost and the channel-pit
// lift gate, measured once per surface build.
struct AxisCorridor
{
  std::vector<std::array<double, 4>> worldSegs; // ax, ay, bx, by (world m)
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
  const ChartForms *forms = nullptr;
  const TensionSurfaceParams *params = nullptr;
  double effPower = 1.0;
  const std::vector<double> *bedTarget = nullptr;    // #258 soft depths of channel-bed nodes
  const std::vector<double> *bedMost = nullptr;      // #262 the deepest their soundings allow
  const std::vector<double> *nodeSpacingM = nullptr; // #288 Step 4: local chart-object spacing D(x)
  const AxisCorridor *corridor = nullptr;            // #238 channel axes + half-widths (thalwegWeight > 0 only)
};

// #238: channel-axis corridor from the source-evidence detector (supported axis runs only).
[[nodiscard]] AxisCorridor measureChannelAxisCorridor(const std::vector<channels::ChannelAxis> &axes)
{
  AxisCorridor ac;
  for (const channels::ChannelAxis &a : axes)
    for (std::size_t k = 1; k < a.points.size(); ++k)
    {
      if (a.evidence[k - 1].status != channels::SectionStatus::Supported ||
          a.evidence[k].status != channels::SectionStatus::Supported)
        continue;
      const auto &p0 = a.points[k - 1], &p1 = a.points[k];
      ac.worldSegs.push_back({p0[0], p0[1], p1[0], p1[1]});
      ac.halfWidthM.push_back(0.25 * (a.widthM[k - 1] + a.widthM[k]));
      ac.midWorld.push_back({0.5 * (p0[0] + p1[0]), 0.5 * (p0[1] + p1[1])});
    }
  LL_LOG("AXIS238", "channel axis corridor supported segs=%zu", ac.worldSegs.size());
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
  for (std::size_t i = static_cast<std::size_t>(out.stats.fixedNodes); i < out.input.nodes.size(); ++i)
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
  if (!ac.nearestAxisM(wx, wy, std::max(2000.0, 3.0 * std::min(gate, 1.0e4)), idx, axisDistM))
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
  const std::vector<BankLift> &lifts = gctx.forms->lifts;
  if (lifts.empty())
    return;
  // #238: with channel axes, a deep-bias pit lift is kept only inside a source-evidence channel corridor;
  // `thalwegMaxCorridorM > 0` additionally caps the corridor half-width.
  const double gate = gctx.params->thalwegMaxCorridorM > 0.0 ? gctx.params->thalwegMaxCorridorM : 1.0e5;
  const bool gatePits = gctx.params->thalwegWeight > 1e-9 && gctx.corridor != nullptr;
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

// P6+P7 (#238): boost edge conductance along the source-evidence channel axes, for every node within an
// axis segment's half-width (orientation = local axis direction; Merwade et al. 2006 along-channel
// anisotropy).
using AxisBuckets = std::map<std::pair<long, long>, std::vector<std::size_t>>;

struct AxisGrid
{
  const AxisCorridor &ac;
  const Quantizer &q;
  double cell;
  AxisBuckets buckets;
};

void bucketSegments(AxisGrid &ag)
{
  for (std::size_t i = 0; i < ag.ac.worldSegs.size(); ++i)
  {
    const auto &sg = ag.ac.worldSegs[i];
    const double h = ag.ac.halfWidthM[i];
    const long cx0 = static_cast<long>(std::floor((std::min(sg[0], sg[2]) - h) / ag.cell));
    const long cx1 = static_cast<long>(std::floor((std::max(sg[0], sg[2]) + h) / ag.cell));
    const long cy0 = static_cast<long>(std::floor((std::min(sg[1], sg[3]) - h) / ag.cell));
    const long cy1 = static_cast<long>(std::floor((std::max(sg[1], sg[3]) + h) / ag.cell));
    for (long cx = cx0; cx <= cx1; ++cx)
      for (long cy = cy0; cy <= cy1; ++cy)
        ag.buckets[{cx, cy}].push_back(i);
  }
}

int accumulateOrientation(const CdtInput &in, const AxisGrid &ag, OrientationField &f)
{
  int touched = 0;
  for (std::size_t v = 0; v < in.nodes.size(); ++v)
  {
    const double wx = ag.q.toWorldX(in.nodes[v].x), wy = ag.q.toWorldY(in.nodes[v].y);
    const auto it =
        ag.buckets.find({static_cast<long>(std::floor(wx / ag.cell)), static_cast<long>(std::floor(wy / ag.cell))});
    if (it == ag.buckets.end())
      continue;
    bool hit = false;
    for (std::size_t i : it->second)
    {
      const auto &sg = ag.ac.worldSegs[i];
      const double dx = sg[2] - sg[0], dy = sg[3] - sg[1];
      const double d2 = dx * dx + dy * dy;
      if (d2 <= 1e-12)
        continue;
      const double t = std::clamp(((wx - sg[0]) * dx + (wy - sg[1]) * dy) / d2, 0.0, 1.0);
      const double ex = sg[0] + t * dx - wx, ey = sg[1] + t * dy - wy;
      if (ex * ex + ey * ey > ag.ac.halfWidthM[i] * ag.ac.halfWidthM[i])
        continue;
      f.c2[v] += (dx * dx - dy * dy) / d2;
      f.s2[v] += (2.0 * dx * dy) / d2;
      hit = true;
    }
    touched += hit ? 1 : 0;
  }
  return touched;
}

void applyChannelAxisBoost(const GeomorphCtx &gctx, const CdtInput &in, double gain, CotanGraph &g)
{
  if (gctx.corridor == nullptr || gctx.corridor->worldSegs.empty())
    return;
  const std::size_t n = in.nodes.size();
  OrientationField f{std::vector<double>(n, 0.0), std::vector<double>(n, 0.0), {}};
  AxisGrid ag{*gctx.corridor, *gctx.q, 250.0, {}}; // uniform bucket grid over segment bounding boxes, world m
  bucketSegments(ag);
  const int touched = accumulateOrientation(in, ag, f);
  LL_LOG("AXIS238", "channel axis boost segs=%zu nodes touched=%d of %zu", ag.ac.worldSegs.size(), touched, n);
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
  // #227 emptyPocketFlat: the same accepted empty pockets, retargeted to the ring level (flat
  // interior) instead of the derivative-continuation dome. An empty closed isobath supports a
  // plateau at its level only; a dome invents a crest/floor height the chart does not show.
  const bool flat = gctx.params->emptyPocketFlat && guide.pocketLevel.size() == guide.guided.size();
  for (std::size_t i = 0; i < guide.guided.size(); ++i)
  {
    if (!guide.guided[i])
    {
      continue;
    }
    const double targetReal = flat ? guide.pocketLevel[i] : guide.targetDepth[i];
    const double targetWork = std::pow(std::max(0.0, targetReal), gctx.effPower);
    const double wt = gctx.params->closedContourWeight * g.rowSum[i] * invL2;
    pen.diag[i] += wt;
    pen.rhs[i] += wt * targetWork;
    if (flat)
    {
      ++out.stats.emptyPocketFlatNodes;
    }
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
  // #227 emptyPocketFlat replaces the derivative-continuation dome wholesale: every closed ring with
  // no interior chart evidence is read as a plateau at its level, regardless of exterior slope votes.
  const ClosedContourGuidance guide = detectClosedContourGuidance(
      ClosedContourScan{gctx.baseTin, gctx.chart, gctx.q, &out.input, out.stats.fixedNodes, p.emptyPocketFlat});
  out.stats.closedContourPockets = guide.pockets;
  out.stats.closedContourNodes = guide.nodes;
  if (guide.nodes == 0)
  {
    return;
  }
  applyClosedContourTargets(gctx, g, guide, out, pen);
}

// #258: channel-bed nodes pull towards their estimated depth with the weight of the closed-contour targets.
void addBedTargets(const GeomorphCtx &gctx, const CotanGraph &g, FcPenalty &pen)
{
  if (gctx.bedTarget == nullptr)
  {
    return;
  }
  const double invL2 = 1.0 / std::max(1.0, g.medianEdgeM * g.medianEdgeM);
  for (std::size_t i = 0; i < gctx.bedTarget->size(); ++i)
  {
    const double target = (*gctx.bedTarget)[i];
    if (std::isfinite(target))
    {
      const double wt = gctx.params->closedContourWeight * g.rowSum[i] * invL2;
      pen.diag[i] += wt;
      pen.rhs[i] += wt * std::pow(std::max(0.0, target), gctx.effPower);
    }
  }
}

void addHeightEvidenceGuidance(const GeomorphCtx &gctx, const CotanGraph &g, TensionSurfaceResult &out, FcPenalty &fc)
{
  addBedTargets(gctx, g, fc);
  addClosedContourGuidance(gctx, g, out, fc);
  if (gctx.params->bankWeight > 1e-9 || gctx.params->thalwegWeight > 1e-9)
  {
    addBankPitGuidance(gctx, g, out, fc);
  }
}

// The zero-curvature mask of the solve; counts the constrained vertices it leaves without the Stage-4 hinge.
std::vector<bool> hingeMaskOf(const GeomorphCtx &gctx, TensionSurfaceResult &out)
{
  const TensionSurfaceParams &p = *gctx.params;
  if (!p.navierContours)
  {
    return {};
  }
  const ContourHingeParams hinge{p.contourKinkHinges, p.contourHingeKinkRatio};
  std::vector<bool> mask = contourHingeMask(out.input, *gctx.baseTin, *gctx.q, hinge);
  out.stats.hingeReleasedVertices = countReleasedHinges(mask, out.input, out.stats.fixedNodes);
  return mask;
}

// Height vectors of one solve: zP1 holds the solve input (originals exact, free nodes = proposal heights);
// zRef is the reference the contour-slope penalty reads (#195: original-TIN P1 by default).
struct SolveHeights
{
  const std::vector<double> *zP1 = nullptr;
  const std::vector<double> *zRef = nullptr;
  const std::vector<double> *zChart = nullptr; // original-chart TIN P1: answer-free #213 bracket-strip level
  double effPower = 1.0;
};

// #204 flat-sounding tension.
//
// A charted sounding inside a patch of its own data that is FLAT — every base-TIN neighbour departs from
// it by less than the chart's own strip slope predicts over that distance (gap x d / strip width) — carries
// no relief for the surface to follow. The biharmonic term is then free to swing across that depth between
// the soundings, which on a sounded shelf whose soundings all sit on one level rings a closed fake isobath
// around an isolated sounding.
//
// The cure is the parameter Smith & Wessel (1990) already give the model — the tension length Lt — taken
// as a FIELD instead of a scalar: within the sounding's own data spacing the harmonic term is boosted, and
// as Lt -> 0 the operator tends to the Laplacian, whose discrete solution obeys the maximum principle
// (Ciarlet & Raviart 1973) and therefore cannot cross the level where its data do not. The boost is carried
// by the harmonic Laplacian's EDGE weights, so the operator stays symmetric and the PCG is unchanged.
//
// Both gates are read off the chart, not chosen: the flat test compares the neighbour's actual departure
// with the strip's mean slope (threshold 1.0), and the support radius is the sounding's distance to its
// nearest base-TIN neighbour (the chart's own sounding spacing there). A sounding on a slope keeps the
// unchanged operator, which is what leaves the sharp turn at a pinned sounding smooth rather than conical.
struct SoundingPatch
{
  int pin = -1;         // base-TIN vertex index of the charted sounding
  double depth = 0.0;   // charted depth
  double widthM = 0.0;  // local strip width at the sounding
  double gapM = 0.0;    // depth gap of the bracketing rung pair
  double radiusM = 0.0; // nearest base-TIN neighbour distance: the sounding's own data spacing
  double relief = 0.0;  // worst neighbour departure over the strip slope predicts over its distance
};

struct BaseTinPatchCtx
{
  const std::vector<std::vector<int>> *ring = nullptr;
  const std::vector<Point> *verts = nullptr;
  const std::vector<double> *depthM = nullptr;
  const Quantizer *q = nullptr;
};

std::vector<std::vector<int>> baseTinRings(const ConstrainedTriangulation &ct)
{
  std::vector<std::vector<int>> ring(ct.mesh.vertices.size());
  for (const Triangle &t : ct.mesh.triangles)
  {
    ring[static_cast<std::size_t>(t.a)].push_back(t.b);
    ring[static_cast<std::size_t>(t.a)].push_back(t.c);
    ring[static_cast<std::size_t>(t.b)].push_back(t.a);
    ring[static_cast<std::size_t>(t.b)].push_back(t.c);
    ring[static_cast<std::size_t>(t.c)].push_back(t.a);
    ring[static_cast<std::size_t>(t.c)].push_back(t.b);
  }
  return ring;
}

// The rung pair that measures the strip through `depth`: the rungs immediately below and above it,
// widened to the next rung out on both sides when the depth IS a rung (the strip the level lives in,
// not the two half-strips either side of it).
struct Rungs
{
  int shallow = -1;
  int deep = -1;
};

Rungs rungsAt(const std::vector<double> &levels, double depth)
{
  const int above = static_cast<int>(std::upper_bound(levels.begin(), levels.end(), depth) - levels.begin());
  if (above <= 0 || above >= static_cast<int>(levels.size()))
  {
    return {};
  }
  if (levels[static_cast<std::size_t>(above - 1)] == depth && above - 2 >= 0)
  {
    return Rungs{above - 2, above};
  }
  return Rungs{above - 1, above};
}

// Reads the sounding's own chart patch: its support radius and the worst neighbour departure measured in
// units of the strip slope. Returns false when no radius exists (a sounding without neighbours).
bool measureSoundingPatch(const BaseTinPatchCtx &ctx, SoundingPatch &patch)
{
  patch.radiusM = std::numeric_limits<double>::infinity();
  for (const int nb : (*ctx.ring)[static_cast<std::size_t>(patch.pin)])
  {
    const Point &a = (*ctx.verts)[static_cast<std::size_t>(patch.pin)];
    const Point &b = (*ctx.verts)[static_cast<std::size_t>(nb)];
    const double d = strip_detail::worldLen(*ctx.q, b.x - a.x, b.y - a.y);
    if (!(d > 0.0))
    {
      continue;
    }
    patch.radiusM = std::min(patch.radiusM, d);
    if (patch.widthM > 0.0 && patch.gapM > 0.0)
    {
      patch.relief = std::max(patch.relief, std::abs((*ctx.depthM)[static_cast<std::size_t>(nb)] - patch.depth) *
                                                patch.widthM / (patch.gapM * d));
    }
  }
  return std::isfinite(patch.radiusM);
}

struct FlatTensionCtx
{
  BaseTinPatchCtx patch;
  const std::vector<Point> *nodes = nullptr; // every node of the solved mesh
  const LevelLines *ll = nullptr;
  const std::map<GridKey, int> *nodeAt = nullptr;
  std::size_t firstFree = 0; // first free-node index
  double gain = 0.0;
};

// One charted sounding's strip patch; false when the sounding is not a cartographic node of a ladder strip.
bool soundingPatch(const FlatTensionCtx &c, const Sounding &snd, SoundingPatch &patch)
{
  if (snd.role != SoundingRole::Cartographic)
  {
    return false;
  }
  const auto found = c.nodeAt->find({snd.pos.x, snd.pos.y});
  if (found == c.nodeAt->end())
  {
    return false;
  }
  const Rungs rungs = rungsAt(c.ll->levels, snd.depth);
  if (rungs.shallow < 0)
  {
    return false;
  }
  patch = SoundingPatch{found->second, snd.depth, 0.0,
                        c.ll->levels[static_cast<std::size_t>(rungs.deep)] -
                            c.ll->levels[static_cast<std::size_t>(rungs.shallow)]};
  patch.widthM = strip_detail::stripWidthM(*c.ll, rungs.shallow, rungs.deep,
                                           (*c.patch.verts)[static_cast<std::size_t>(patch.pin)], *c.patch.q);
  return true;
}

// Boosts the free nodes inside one charted sounding's own data spacing. Returns false when the sounding's
// patch is a slope — it then keeps the unchanged operator.
bool boostFlatSounding(const FlatTensionCtx &c, SoundingPatch &patch, std::vector<double> &boost)
{
  if (!measureSoundingPatch(c.patch, patch) || !(patch.widthM > 0.0) || !(patch.gapM > 0.0) || patch.relief >= 1.0)
  {
    return false;
  }
  const Point &pin = (*c.patch.verts)[static_cast<std::size_t>(patch.pin)];
  for (std::size_t j = c.firstFree; j < c.nodes->size(); ++j)
  {
    const double d = strip_detail::worldLen(*c.patch.q, (*c.nodes)[j].x - pin.x, (*c.nodes)[j].y - pin.y);
    if (d < patch.radiusM)
    {
      boost[j] = std::max(boost[j], 1.0 + c.gain * std::exp(-(d * d) / (patch.radiusM * patch.radiusM)));
    }
  }
  return true;
}

// Symmetric weighted Laplacian: each edge carries the mean of its endpoints' tension factor.
void scaleGraphForTension(CotanGraph &g, const std::vector<double> &factor)
{
  for (CotanGraph::Edge &e : g.edges)
  {
    e.w *= 0.5 * (factor[static_cast<std::size_t>(e.u)] + factor[static_cast<std::size_t>(e.v)]);
  }
  std::fill(g.rowSum.begin(), g.rowSum.end(), 0.0);
  for (const CotanGraph::Edge &e : g.edges)
  {
    g.rowSum[static_cast<std::size_t>(e.u)] += e.w;
    g.rowSum[static_cast<std::size_t>(e.v)] += e.w;
  }
}

void reportFlatPatch(const SoundingPatch &patch, const Quantizer &q, const std::vector<Point> &verts, bool boosted)
{
  if (std::getenv("LL_DIAG") == nullptr)
  {
    return;
  }
  const Point &p = verts[static_cast<std::size_t>(patch.pin)];
  std::fprintf(stderr, "DIAG flat_sounding gate=%s at=(%.1f,%.1f) z=%.3f width=%.1f gap=%.3f radius=%.1f relief=%.4f\n",
               boosted ? "flat" : "slope", q.toWorldX(p.x), q.toWorldY(p.y), patch.depth, patch.widthM, patch.gapM,
               patch.radiusM, patch.relief);
}

// One pass over the chart's soundings: boosts the flat ones, counts both verdicts.
void boostFlatSoundings(const GeomorphCtx &gctx, const FlatTensionCtx &ctx, const std::vector<Point> &verts,
                        std::vector<double> &boost, TensionSurfaceStats &stats)
{
  for (const Sounding &snd : gctx.chart->soundings)
  {
    SoundingPatch patch;
    if (!soundingPatch(ctx, snd, patch))
    {
      continue;
    }
    const bool boosted = boostFlatSounding(ctx, patch, boost);
    stats.flatSoundingPins += boosted ? 1 : 0;
    stats.flatSoundingSlopePins += boosted ? 0 : 1;
    reportFlatPatch(patch, *gctx.q, verts, boosted);
  }
}

std::map<GridKey, int> baseVertexIndex(const ConstrainedTriangulation &base)
{
  std::map<GridKey, int> nodeAt;
  for (std::size_t i = 0; i < base.mesh.vertices.size(); ++i)
  {
    nodeAt[{base.mesh.vertices[i].x, base.mesh.vertices[i].y}] = static_cast<int>(i);
  }
  return nodeAt;
}

struct FlatBoostRun
{
  const CdtInput *in = nullptr;
  const std::vector<double> *depthM = nullptr;
  const LevelLines *ll = nullptr;
  std::vector<double> *boost = nullptr;
  TensionSurfaceStats *stats = nullptr;
};

void buildFlatSoundingBoost(const GeomorphCtx &gctx, const FlatBoostRun &run)
{
  const ConstrainedTriangulation &base = gctx.baseTin->ct;
  const std::vector<std::vector<int>> ring = baseTinRings(base);
  const std::map<GridKey, int> nodeAt = baseVertexIndex(base);
  FlatTensionCtx ctx;
  ctx.patch = BaseTinPatchCtx{&ring, &base.mesh.vertices, run.depthM, gctx.q};
  ctx.nodes = &run.in->nodes;
  ctx.ll = run.ll;
  ctx.nodeAt = &nodeAt;
  ctx.firstFree = static_cast<std::size_t>(run.stats->fixedNodes);
  ctx.gain = gctx.params->flatSoundingTension;
  boostFlatSoundings(gctx, ctx, base.mesh.vertices, *run.boost, *run.stats);
  for (std::size_t j = static_cast<std::size_t>(run.stats->fixedNodes); j < run.boost->size(); ++j)
  {
    run.stats->flatSoundingNodes += (*run.boost)[j] > 1.0 ? 1 : 0;
  }
}

std::optional<CotanGraph> flatSoundingTensionGraph(const GeomorphCtx &gctx, const CdtInput &in,
                                                   const std::vector<double> &depthM, const CotanGraph &g,
                                                   TensionSurfaceStats &stats)
{
  const LevelLines ll = buildLevelLines(*gctx.chart);
  std::vector<double> boost(in.nodes.size(), 1.0);
  buildFlatSoundingBoost(gctx, FlatBoostRun{&in, &depthM, &ll, &boost, &stats});
  if (stats.flatSoundingPins == 0)
  {
    return std::nullopt;
  }
  CotanGraph out = g;
  scaleGraphForTension(out, boost);
  return out;
}

// #213: per-vertex tension length L_t(x) = clamp(c * w(x), k_min * medianEdgeM, k_max * medianEdgeM),
// with w(x) the chart's local bracket-strip width at the vertex. The strip pair comes from the vertex's
// original-chart P1 level, never from the reconstruction, so the field stays answer-free.
constexpr double kTensionFieldMinMedianEdge = 0.5;
constexpr double kTensionFieldMaxMedianEdge = 10.0;

struct TensionFieldCtx
{
  const LevelLines *ll = nullptr;
  const Quantizer *q = nullptr;
  const std::vector<Point> *nodes = nullptr;
  const std::vector<double> *zChart = nullptr;
  const TensionSurfaceParams *params = nullptr;
  double medianEdgeM = 0.0;
};

double localTensionLengthM(const TensionFieldCtx &ctx, const Point &pt, double zChart)
{
  const double minL = kTensionFieldMinMedianEdge * ctx.medianEdgeM;
  const double maxL = kTensionFieldMaxMedianEdge * ctx.medianEdgeM;
  const int pair = rungPairAt(*ctx.ll, zChart);
  const double widthM = pair >= 0 ? strip_detail::stripWidthM(*ctx.ll, pair, pair + 1, pt, *ctx.q) : 0.0;
  return widthM > 0.0 ? std::clamp(ctx.params->tensionFieldC * widthM, minL, maxL) : -1.0;
}

void summarizeFieldLengths(std::vector<double> &lens, TensionSurfaceStats &stats)
{
  stats.tensionFieldNodes = static_cast<int>(lens.size());
  if (lens.empty())
  {
    return;
  }
  std::sort(lens.begin(), lens.end());
  stats.tensionFieldMinM = lens.front();
  stats.tensionFieldMedianM = lens[lens.size() / 2];
  stats.tensionFieldMaxM = lens.back();
}

void measureTensionField(const TensionFieldCtx &ctx, std::vector<double> &lengths, TensionSurfaceStats &stats)
{
  const double fallback = std::max(1.0, ctx.params->tensionScale * ctx.medianEdgeM);
  lengths.assign(ctx.nodes->size(), fallback);
  std::vector<double> freeLens;
  freeLens.reserve(ctx.nodes->size() - static_cast<std::size_t>(stats.fixedNodes));
  for (std::size_t i = 0; i < ctx.nodes->size(); ++i)
  {
    const double lt = localTensionLengthM(ctx, (*ctx.nodes)[i], (*ctx.zChart)[i]);
    const bool freeNode = i >= static_cast<std::size_t>(stats.fixedNodes);
    if (lt > 0.0)
    {
      lengths[i] = lt;
      if (freeNode)
      {
        freeLens.push_back(lt);
      }
    }
    else if (freeNode)
    {
      ++stats.tensionFieldFallbackNodes;
    }
  }
  summarizeFieldLengths(freeLens, stats);
}

std::optional<CotanGraph> tensionFieldGraph(const GeomorphCtx &gctx, const CdtInput &in,
                                            const std::vector<double> &zChart, const CotanGraph &g,
                                            TensionSurfaceStats &stats)
{
  const TensionSurfaceParams &p = *gctx.params;
  const LevelLines ll = buildLevelLines(*gctx.chart);
  std::vector<double> boost(in.nodes.size(), 1.0);
  if (p.flatSoundingTension > 0.0)
  {
    buildFlatSoundingBoost(gctx, FlatBoostRun{&in, &zChart, &ll, &boost, &stats});
  }
  const TensionFieldCtx ctx{&ll, gctx.q, &in.nodes, &zChart, &p, g.medianEdgeM};
  std::vector<double> lengths;
  measureTensionField(ctx, lengths, stats);
  std::vector<double> coeff(in.nodes.size(), 1.0);
  for (std::size_t i = 0; i < coeff.size(); ++i)
  {
    coeff[i] = boost[i] / (lengths[i] * lengths[i]);
  }
  CotanGraph out = g;
  scaleGraphForTension(out, coeff);
  return out;
}

// Diagnostic (LL_DIAG env): the tension length of this solve and the mesh edge it is derived from.
void reportTensionLength(const TensionSurfaceParams &p, const CotanGraph &g, double lt)
{
  if (std::getenv("LL_DIAG") == nullptr)
  {
    return;
  }
  if (p.tensionScaleField)
  {
    std::fprintf(stderr, "DIAG tension L_t=%.2f m medianEdgeM=%.2f m scale=%.2f field=1 c=%.4f\n", lt, g.medianEdgeM,
                 p.tensionScale, p.tensionFieldC);
    return;
  }
  std::fprintf(stderr, "DIAG tension L_t=%.2f m medianEdgeM=%.2f m scale=%.2f\n", lt, g.medianEdgeM, p.tensionScale);
}

// The operator of the spline as it was solved, for the solve inside bounds after it (#280). Heights to the power.
struct SolvedSpline
{
  std::vector<bool> zeroCurv;
  std::vector<double> diagPen;
  std::optional<CotanGraph> field;
  double epsHarm = 0.0;
  double effPower = 1.0;
};

void reportTensionField(const TensionSurfaceParams &p, const TensionSurfaceStats &stats)
{
  if (p.tensionScaleField && std::getenv("LL_DIAG") != nullptr)
  {
    std::fprintf(stderr, "DIAG tension_field nodes=%d fallback=%d min=%.2f median=%.2f max=%.2f c=%.4f\n",
                 stats.tensionFieldNodes, stats.tensionFieldFallbackNodes, stats.tensionFieldMinM,
                 stats.tensionFieldMedianM, stats.tensionFieldMaxM, p.tensionFieldC);
  }
}

struct PenaltyTerms
{
  const std::vector<bool> *zeroCurv = nullptr;
  const std::vector<double> *diag = nullptr;
  const std::vector<double> *rhs = nullptr;
};

CotanGraph objectSpacingTensionGraph(const CotanGraph &g, const std::vector<double> &nodeSpacingM, double tensionScale,
                                     TensionSurfaceStats &stats)
{
  std::vector<double> coeff(g.rowSum.size(), 0.0);
  std::vector<double> lens;
  lens.reserve(g.rowSum.size());
  for (std::size_t i = 0; i < coeff.size(); ++i)
  {
    const double d = i < nodeSpacingM.size() ? nodeSpacingM[i] : g.medianEdgeM;
    const double lt = std::max(1.0, tensionScale * d);
    coeff[i] = 1.0 / (lt * lt);
    if (i >= static_cast<std::size_t>(stats.fixedNodes))
    {
      lens.push_back(lt);
    }
  }
  summarizeFieldLengths(lens, stats);
  CotanGraph out = g;
  scaleGraphForTension(out, coeff);
  return out;
}

// Schedules the tensioned-spline solve with the optional flat-sounding (#204), per-vertex (#213), or
// #288 chart-object-spacing tension field (L_t(x) = tensionScale * D(x), independent of mesh edge h).
SolvedSpline solveWithTensionField(const GeomorphCtx &gctx, const CotanGraph &g, const PenaltyTerms &terms,
                                   const SolveHeights &h, TensionSurfaceResult &out)
{
  const TensionSurfaceParams &p = *gctx.params;
  const double scalarLt = std::max(1.0, p.tensionScale * g.medianEdgeM);
  double epsHarm = 1.0 / (scalarLt * scalarLt);
  std::optional<CotanGraph> field;
  if (p.tensionScaleField)
  {
    field = tensionFieldGraph(gctx, out.input, *h.zChart, g, out.stats);
    epsHarm = 1.0;
  }
  else if (p.flatSoundingTension > 0.0)
  {
    field = flatSoundingTensionGraph(gctx, out.input, *h.zP1, g, out.stats);
  }
  else if (gctx.nodeSpacingM != nullptr && !gctx.nodeSpacingM->empty())
  {
    field = objectSpacingTensionGraph(g, *gctx.nodeSpacingM, p.tensionScale, out.stats);
    epsHarm = 1.0;
  }
  const double reportLt = out.stats.tensionFieldNodes > 0 ? out.stats.tensionFieldMedianM : scalarLt;
  reportTensionLength(p, g, reportLt);
  reportTensionField(p, out.stats);
  const TensionSolveCfg cfg{terms.zeroCurv,       terms.diag, terms.rhs,  field ? &*field : nullptr,
                            out.stats.fixedNodes, epsHarm,    p.pcgIters, &out.stats.pcgHitCap};
  out.stats.pcgItersRun = solveTensionPcg(g, cfg, out.input.depth);
  return {{}, {}, std::move(field), epsHarm, h.effPower};
}

// #227 corridor caps need the chart ladder + per-rung R-trees; built once per solve, only when opted in.
std::optional<LevelLines> corridorLadder(const GeomorphCtx &gctx)
{
  if (!gctx.params->normalCorridorCap || gctx.chart == nullptr)
  {
    return std::nullopt;
  }
  return buildLevelLines(*gctx.chart);
}

struct FcHeights
{
  const std::vector<double> &zRef; // to the power of the solve
  const std::vector<double> &zReal;
  double effPower = 1.0;
};

FcPenalty penaltiesOf(const GeomorphCtx &gctx, const CotanGraph &g, const FcHeights &z, TensionSurfaceResult &out)
{
  const std::optional<LevelLines> llCap = corridorLadder(gctx); // #227, opt-in
  FcPenalty fc{std::vector<double>(out.input.nodes.size(), 0.0), std::vector<double>(out.input.nodes.size(), 0.0)};
  if (gctx.params->fcNormalWeight > 0.0)
  {
    fc = buildFcPenalty(FcPenaltyInput{&g, &out.input, gctx.q, &z.zRef, gctx.params, &z.zReal,
                                       llCap ? &*llCap : nullptr, z.effPower, &out.stats});
  }
  GeomorphCtx g2 = gctx;
  g2.effPower = z.effPower;
  addHeightEvidenceGuidance(g2, g, out, fc);
  return fc;
}

void addQuayTargets(const CotanGraph &g, const FcHeights &h, const TensionSurfaceResult &out, FcPenalty &fc)
{
  for (std::size_t i = out.stats.fixedNodes; !out.tin.quayFeet.empty() && i < h.zReal.size(); ++i)
  {
    if (inferredQuayFoot(out.tin.quayFeet[i]))
    {
      const double wt = g.rowSum[i] * g.invMass[i];
      fc.diag[i] += wt;
      fc.rhs[i] += wt * std::pow(std::max(0.0, h.zReal[i]), h.effPower);
    }
  }
}

SolvedSpline solveFieldInSpace(const GeomorphCtx &gctx, const CotanGraph &g, const SolveHeights &h,
                               TensionSurfaceResult &out)
{
  // zP1 aliases out.input.depth and the forward power transform rewrites it in place; keep the
  // pre-transform depths for real-space ladder lookups (contour vertices are chart-exact there).
  const std::vector<double> zReal = *h.zP1;
  const std::vector<double> &zP1 = *h.zP1;
  const double effPower = h.effPower;
  const int origN = out.stats.fixedNodes;
  const TensionSurfaceParams &p = *gctx.params;
  out.stats.usedDepthPower = effPower;
  transformPowerSpace(out.input.depth, zP1, origN, effPower, false);
  std::vector<double> zRefWork = *h.zRef;
  transformPowerSpace(zRefWork, zP1, origN, effPower, false);
  harmonicWarmStart(g, origN, p.harmonicWarmIters, out.input.depth);
  const std::vector<bool> zeroCurv = hingeMaskOf(gctx, out);
  FcPenalty fc = penaltiesOf(gctx, g, FcHeights{zRefWork, zReal, effPower}, out);
  addQuayTargets(g, FcHeights{zRefWork, zReal, effPower}, out, fc);
  const PenaltyTerms terms{&zeroCurv, &fc.diag, &fc.rhs};
  SolvedSpline solved = solveWithTensionField(gctx, g, terms, h, out);
  // P12 AMLE is a relaxation of the solved surface, not an initial guess: run after the PCG solve so
  // `--tension-amle` acts at any `--tension-pcg` cap (pcg = 0 still sees pure harmonic + AMLE, as before).
  if (p.amleIters > 0)
    solveAmle(buildDistAdj(g, out.input.nodes, *gctx.q), origN, p.amleIters, out.input.depth);
  transformPowerSpace(out.input.depth, zP1, origN, effPower, true);
  solved.zeroCurv = zeroCurv;
  solved.diagPen = std::move(fc.diag);
  return solved;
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
  DepareIndex out(filtered, q, std::max(250.0, 2.5 * medianEdgeM));
  out.widenBrokenBounds(chart.soundings);
  return out;
}

// The reference and the refined mesh use the same side-dependent chart evidence.
TinField waterReference(const TinField &base, const SparseChart &chart)
{
  return splitQuaySeam(base, QuayDepths(chart, base), landFaceMask(base, chart), static_cast<int>(base.depth.size()));
}

// The face at the rim next to a point: the vertices that the mesher puts on the rim stand a little outside of it.
int rimFaceBeside(const Dcel &dcel, const Point &p)
{
  int face = -1;
  double nearest = std::numeric_limits<double>::infinity();
  for (const HalfEdge &e : dcel.halfEdges)
  {
    if (e.twin >= 0)
    {
      continue;
    }
    const Point a = dcel.vertices[static_cast<std::size_t>(e.origin)];
    const Point b = dcel.vertices[static_cast<std::size_t>(dcel.halfEdges[static_cast<std::size_t>(e.next)].origin)];
    const auto dx = static_cast<double>(b.x - a.x);
    const auto dy = static_cast<double>(b.y - a.y);
    const auto px = static_cast<double>(p.x - a.x);
    const auto py = static_cast<double>(p.y - a.y);
    const double t = std::clamp((px * dx + py * dy) / (dx * dx + dy * dy), 0.0, 1.0);
    const double off = std::hypot(px - t * dx, py - t * dy);
    if (off < nearest)
    {
      nearest = off;
      face = e.face;
    }
  }
  return face;
}

// Barycentric P1 of every free node on the original chart TIN (originals keep their own depth). A node
// on the rim takes the face beside it.
std::vector<double> originalTinP1(const GeomorphCtx &gctx, const TensionSurfaceResult &out)
{
  std::vector<double> z = out.input.depth;
  const TinField water = waterReference(*gctx.baseTin, *gctx.chart);
  const Dcel dcel = buildDcel(gctx.baseTin->ct);
  int hint = 0;
  for (std::size_t i = static_cast<std::size_t>(out.stats.fixedNodes); i < z.size(); ++i)
  {
    if (!out.tin.quayFeet.empty() && out.tin.quayFeet[i] != QuayFoot::None)
      continue; // the two wet sides have distinct reference depths at the same XY
    const int inside = locateFace(dcel, out.input.nodes[i], hint);
    const int f = inside < 0 ? rimFaceBeside(dcel, out.input.nodes[i]) : inside;
    if (f >= 0)
    {
      hint = f;
      z[i] = baryDepth(water, f, out.input.nodes[i]);
    }
  }
  return z;
}

struct ClampPass
{
  const std::vector<double> *zRef = nullptr;
  const std::vector<double> *trueP1 = nullptr;
  const std::vector<double> *levels = nullptr;
  const std::optional<DepareIndex> *depare = nullptr;
  bool boundDeviation = false;
  const std::vector<double> *bedMost = nullptr;
};

// Clamp against the bracket of zRef.
void clampFreeDepths(const TensionSurfaceResult &out, const ClampPass &pass, TensionSurfaceStats &stats,
                     std::vector<double> &depth)
{
  const ClampCtx ctx{pass.levels, pass.depare, &stats, pass.boundDeviation};
  for (std::size_t i = static_cast<std::size_t>(out.stats.fixedNodes); i < depth.size(); ++i)
  {
    const FreeClampTarget t{out.input.nodes[i], (*pass.zRef)[i], (*pass.trueP1)[i]};
    if (!out.tin.quayFeet.empty() && out.tin.quayFeet[i] != QuayFoot::None)
    {
      // A wall coordinate has two possible depth areas. Its side's evidence was already resolved.
      const auto [lo, hi] = stripBracketOf(t.zRef, *ctx.levels);
      const double least = out.tin.quayFeet[i] == QuayFoot::Dredged ? t.zRef : lo;
      depth[i] = std::clamp(depth[i], std::max(0.0, least), std::max(std::max(0.0, least), hi));
    }
    else
      clampOneFreeVertex(t, ctx, depth[i]);
    // Beside a charted sounding the spline overshoots. A bed deeper than every sounding near it is nobody's depth.
    if (pass.bedMost != nullptr && i < pass.bedMost->size() && (*pass.bedMost)[i] < depth[i])
    {
      depth[i] = (*pass.bedMost)[i];
    }
  }
}

// The coplanarity audit always measures departure from the original-TIN P1 (#195: a proposal height is not P1, so
// comparing against it misreports shape coverage).
void auditFreeDepths(const std::vector<double> &trueP1, TensionSurfaceResult &out)
{
  for (std::size_t i = static_cast<std::size_t>(out.stats.fixedNodes); i < out.input.depth.size(); ++i)
  {
    if (std::abs(out.input.depth[i] - trueP1[i]) <= height_evidence::kCoplanarEpsM)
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

// Diagnostic (LL_DIAG env): what a second clamp would still move after the limiter, which runs last.
void reportPastBounds(const TensionSurfaceResult &out, const ClampPass &pass)
{
  if (std::getenv("LL_DIAG") == nullptr)
  {
    return;
  }
  TensionSurfaceStats unused;
  std::vector<double> bounded = out.input.depth;
  clampFreeDepths(out, pass, unused, bounded);
  int count = 0;
  double worst = 0.0;
  for (std::size_t i = 0; i < bounded.size(); ++i)
  {
    const double off = std::abs(bounded[i] - out.input.depth[i]);
    count += off > 1e-6 ? 1 : 0;
    worst = std::max(worst, off);
  }
  std::fprintf(stderr, "DIAG past bounds nodes=%d worst=%.3f\n", count, worst);
}

// Diagnostic (LL_DIAG env): depth power and the honest P1 audit of one solve.
void reportSolveAudit(const TensionSurfaceResult &out, double effPower, bool refOriginals)
{
  if (std::getenv("LL_DIAG") != nullptr)
  {
    std::fprintf(
        stderr,
        "DIAG effPower=%.6f\nDIAG final audit: nonP1_vs_trueP1=%d coplanar_vs_trueP1=%d of %d ref_originals=%d "
        "bracket_deviation=%d\n",
        effPower, out.stats.nonP1FreeNodes, out.stats.coplanarFreeNodes, out.stats.freeNodes, refOriginals ? 1 : 0,
        out.stats.bracketDeviationClamped);
  }
}

// The interval that clampFreeDepths brings every free vertex into.
LimiterBounds clampBounds(const TensionSurfaceResult &out, const ClampPass &pass)
{
  constexpr double kFar = 1e17; // past every depth, inside the ends of an open bracket
  TensionSurfaceStats unused;
  LimiterBounds b{std::vector<double>(out.input.depth.size(), -kFar),
                  std::vector<double>(out.input.depth.size(), kFar)};
  clampFreeDepths(out, pass, unused, b.least);
  clampFreeDepths(out, pass, unused, b.most);
  return b;
}

std::vector<LimiterRole> limiterRoles(const GeomorphCtx &gctx, const TensionSurfaceResult &out)
{
  std::vector<LimiterRole> role(out.input.nodes.size(), LimiterRole::Free);
  std::fill(role.begin(), role.begin() + out.stats.fixedNodes, LimiterRole::Sounding);
  for (const ConstraintSegment &c : out.input.constraints)
  {
    role[static_cast<std::size_t>(c.u)] = role[static_cast<std::size_t>(c.v)] = LimiterRole::Line;
  }
  for (std::size_t i = 0; gctx.bedTarget != nullptr && i < gctx.bedTarget->size(); ++i)
  {
    if (static_cast<int>(i) >= out.stats.fixedNodes && std::isfinite((*gctx.bedTarget)[i]))
    {
      role[i] = LimiterRole::Bed;
    }
  }
  return role;
}

std::vector<char> frameVertices(const TensionSurfaceResult &out)
{
  std::vector<std::pair<int, int>> edges;
  edges.reserve(out.tin.ct.mesh.triangles.size() * 3);
  for (const Triangle &t : out.tin.ct.mesh.triangles)
  {
    edges.push_back(std::minmax(t.a, t.b));
    edges.push_back(std::minmax(t.b, t.c));
    edges.push_back(std::minmax(t.c, t.a));
  }
  std::sort(edges.begin(), edges.end());
  std::vector<char> onFrame(out.input.nodes.size(), 0);
  for (std::size_t i = 0; i < edges.size();)
  {
    std::size_t j = i + 1;
    while (j < edges.size() && edges[j] == edges[i])
    {
      ++j;
    }
    if (j - i == 1)
    {
      onFrame[static_cast<std::size_t>(edges[i].first)] = 1;
      onFrame[static_cast<std::size_t>(edges[i].second)] = 1;
    }
    i = j;
  }
  return onFrame;
}

std::vector<std::pair<int, int>> equalDepthEdges(const TensionSurfaceResult &out, std::vector<char> &badNode)
{
  std::vector<std::pair<int, int>> edges;
  for (const ConstraintSegment &c : out.input.constraints)
  {
    const double zu = out.input.depth[static_cast<std::size_t>(c.u)];
    const double zv = out.input.depth[static_cast<std::size_t>(c.v)];
    if (zu == zv && zu > 0.0)
    {
      edges.push_back(std::minmax(c.u, c.v));
    }
    else
    {
      badNode[static_cast<std::size_t>(c.u)] = 1;
      badNode[static_cast<std::size_t>(c.v)] = 1;
    }
  }
  std::sort(edges.begin(), edges.end());
  edges.erase(std::unique(edges.begin(), edges.end()), edges.end());
  return edges;
}

int findRoot(std::vector<int> &parent, int x)
{
  while (parent[static_cast<std::size_t>(x)] != x)
  {
    int &up = parent[static_cast<std::size_t>(x)];
    up = parent[static_cast<std::size_t>(up)];
    x = up;
  }
  return x;
}

std::vector<char> closedLineVertices(const TensionSurfaceResult &out, const std::vector<char> &onFrame)
{
  const std::size_t n = out.input.nodes.size();
  std::vector<int> parent(n);
  std::iota(parent.begin(), parent.end(), 0);
  std::vector<char> badNode(n, 0);
  const std::vector<std::pair<int, int>> edges = equalDepthEdges(out, badNode);
  std::vector<int> deg(n, 0);
  for (const auto &e : edges)
  {
    ++deg[static_cast<std::size_t>(e.first)];
    ++deg[static_cast<std::size_t>(e.second)];
    if (const int ra = findRoot(parent, e.first), rb = findRoot(parent, e.second); ra != rb)
      parent[static_cast<std::size_t>(ra)] = rb;
  }
  std::vector<char> badComp(n, 0);
  for (std::size_t i = 0; i < n; ++i)
    if (deg[i] == 1 || badNode[i] != 0 || onFrame[i] != 0)
      badComp[static_cast<std::size_t>(findRoot(parent, static_cast<int>(i)))] = 1;
  std::vector<char> closed(n, 0);
  for (std::size_t i = 0; i < n; ++i)
    if (deg[i] >= 2 && badComp[static_cast<std::size_t>(findRoot(parent, static_cast<int>(i)))] == 0)
      closed[i] = 1;
  return closed;
}

void logExtremaStats(const LimiterStats &s)
{
  if (std::getenv("LL_DIAG") != nullptr)
    std::fprintf(stderr,
                 "DIAG extrema hollows=%d humps=%d rounds=%d moved=%d out_of_rounds=%d closed_hollows=%d "
                 "closed_nodes=%d closed_shoals=%d closed_shoal_nodes=%d closed_contradictions=%d "
                 "closed_no_next_level=%d closed_ambiguous=%d failed_solves=%d left_behind_lines=%d\n",
                 s.hollows, s.humps, s.rounds, s.movedNodes, s.outOfRounds, s.closedRingHollows, s.closedRingNodes,
                 s.closedRingShoals, s.closedRingShoalNodes, s.closedRingContradictions, s.closedRingNoNextLevel,
                 s.ambiguousClosedRings, s.failedSolves, s.leftBehindLines);
}

void fillClosedRingTopology(const GeomorphCtx &gctx, const TensionSurfaceResult &out, LimiterMesh &mesh)
{
  const std::vector<bool> shore = unsolvedFaceMask(out.tin, *gctx.chart);
  mesh.faces.reserve(out.tin.ct.mesh.triangles.size());
  for (std::size_t f = 0; f < out.tin.ct.mesh.triangles.size(); ++f)
  {
    if (f < shore.size() && shore[f])
      continue;
    const Triangle &t = out.tin.ct.mesh.triangles[f];
    mesh.faces.push_back({t.a, t.b, t.c});
  }
  mesh.levelEdges.reserve(out.input.constraints.size());
  for (const ConstraintSegment &c : out.input.constraints)
    mesh.levelEdges.push_back(std::minmax(c.u, c.v));
  std::sort(mesh.levelEdges.begin(), mesh.levelEdges.end());
  mesh.levelEdges.erase(std::unique(mesh.levelEdges.begin(), mesh.levelEdges.end()), mesh.levelEdges.end());
  for (const Contour &c : gctx.chart->contours)
  {
    if (c.level > 0.0)
      mesh.chartLevels.push_back(c.level);
  }
  std::sort(mesh.chartLevels.begin(), mesh.chartLevels.end());
  mesh.chartLevels.erase(std::unique(mesh.chartLevels.begin(), mesh.chartLevels.end()), mesh.chartLevels.end());
}

LimiterMesh limiterMesh(const GeomorphCtx &gctx, const CotanGraph &g, const TensionSurfaceResult &out)
{
  LimiterMesh mesh;
  mesh.role = limiterRoles(gctx, out);
  mesh.onFrame = frameVertices(out);
  mesh.closedLine = closedLineVertices(out, mesh.onFrame);
  fillClosedRingTopology(gctx, out, mesh);
  std::transform(out.input.nodes.begin(), out.input.nodes.end(), std::back_inserter(mesh.worldAt),
                 [&](Point p) { return std::array<double, 2>{gctx.q->toWorldX(p.x), gctx.q->toWorldY(p.y)}; });
  std::transform(g.edges.begin(), g.edges.end(), std::back_inserter(mesh.edges),
                 [](const CotanGraph::Edge &e) { return LimiterEdge{e.u, e.v, conductance(e)}; });
  return mesh;
}

// The least change of the solved spline, in its own energy, that brings it into bounds (#280).
class BoundedSpline
{
public:
  BoundedSpline(const CotanGraph &g, const SolvedSpline &s, const TensionSurfaceResult &out)
      : power_(std::abs(s.effPower - 1.0) > 1e-6 ? s.effPower : 1.0),
        work_{&g, s.field ? &*s.field : nullptr, &s.zeroCurv, &s.diagPen, out.stats.fixedNodes, s.epsHarm, {}, {}, {},
              {}},
        spline_(raised(out.input.depth))
  {
    q_.apply = [this](const std::vector<double> &v, std::vector<double> &hv) { applyTensionH(work_, v, hv); };
    q_.diagonal = diagonalOf(work_);
  }

  // False without a sound answer, and then `depth` is as it was.
  bool solve(const LimiterBounds &bounds, int mostProducts, std::vector<double> &depth)
  {
    const auto start = std::chrono::steady_clock::now();
    constexpr double kShare = 1e-4;
    q_.least = raised(bounds.least);
    q_.most = raised(bounds.most);
    std::vector<double> x = raised(depth);
    for (std::size_t i = 0; i < x.size(); ++i)
    {
      if (q_.diagonal[i] == 0.0)
      {
        q_.least[i] = q_.most[i] = x[i];
      }
    }
    BoundedQuadratic held = q_;
    std::replace(held.diagonal.begin(), held.diagonal.end(), 0.0, 1.0);
    const BoundedQuadraticStats stats = solveBoundedQuadratic(held, spline_, kShare, mostProducts, x);
    products_ += stats.products;
    seconds_ += std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    if (!stats.converged())
    {
      return false;
    }
    for (std::size_t i = static_cast<std::size_t>(work_.origN); i < x.size(); ++i)
    {
      depth[i] = std::clamp(std::pow(std::max(0.0, x[i]), 1.0 / power_), bounds.least[i], bounds.most[i]);
    }
    return true;
  }

  void report() const
  {
    if (std::getenv("LL_DIAG") != nullptr)
    {
      std::fprintf(stderr, "DIAG bounded spline products=%d seconds=%.1f\n", products_, seconds_);
    }
  }

private:
  [[nodiscard]] std::vector<double> raised(std::vector<double> z) const
  {
    for (double &v : z)
    {
      v = std::isfinite(v) ? std::pow(std::max(0.0, v), power_) : v;
    }
    return z;
  }

  double power_;
  PcgWork work_;
  std::vector<double> spline_;
  BoundedQuadratic q_;
  int products_ = 0;
  double seconds_ = 0.0;
};

// #267: no hollow and no hump without a charted depth in it.
// #270: deep hollows inside closed isobaths with no sounding, bed, or deeper contour stay at the ring level.
// #280: both are bounds under which the spline is solved again, and so are the charted levels around a vertex.
// Returns 1 for the vertices whose depth it decides (#257).
std::vector<char> takeOutUnchartedExtrema(const GeomorphCtx &gctx, const CotanGraph &g, const SolvedSpline &solved,
                                          const ClampPass &bounds, TensionSurfaceResult &out)
{
  constexpr double kHalfDecimetre = 0.05; // a sounding is charted to 0.1 m
  if (!gctx.params->limitExtrema)
  {
    clampFreeDepths(out, bounds, out.stats, out.input.depth);
    return {};
  }
  LimiterRun run;
  run.limitClosedRingHollows = true;
  run.bounds = clampBounds(out, bounds);
  BoundedSpline spline(g, solved, out);
  run.solve = [&](const LimiterBounds &b, std::vector<double> &depth)
  { return spline.solve(b, gctx.params->boundedProducts, depth); };
  clampFreeDepths(out, bounds, out.stats, out.input.depth);
  LimiterStats stats = limitUnchartedExtrema(limiterMesh(gctx, g, out), kHalfDecimetre, out.input.depth, run);
  out.stats.extremumRounds = stats.rounds;
  out.stats.extremaCutOnly = stats.outOfRounds;
  out.stats.failedSolves = stats.failedSolves;
  logExtremaStats(stats);
  spline.report();
  return std::move(stats.decided);
}

void solveAndClampDepths(const GeomorphCtx &gctx, TensionSurfaceResult &out)
{
  const int origN = out.stats.fixedNodes;
  const std::vector<double> trueP1 = originalTinP1(gctx, out);
  const std::vector<double> zP1 = out.input.depth;
  const TensionSurfaceParams &p = *gctx.params;
  const std::vector<double> &zRef = p.referenceFromOriginals ? trueP1 : zP1;
  CotanGraph g = buildCotanGraph(out.tin, unsolvedFaceMask(out.tin, *gctx.chart), *gctx.q);
  const CotanGraph plain = g;
  if (p.anisoGain > 1e-6)
    applyStrikeAnisotropy(out.input, *gctx.q, p.anisoGain, g);
  if (p.thalwegWeight > 1e-6)
    applyChannelAxisBoost(gctx, out.input, p.thalwegWeight, g);
  keepPlanes(out.input, *gctx.q, plain, g);
  out.stats.medianEdgeM = g.medianEdgeM;
  const std::vector<double> levels = strip_detail::ladderLevels(*gctx.chart);
  const bool useAdaptive = p.adaptiveDepthPower && std::abs(p.depthPower - 1.0) <= 1e-6;
  const double effPower = useAdaptive ? estimateAdaptiveDepthPower(g, out.input, *gctx.q, zRef, levels) : p.depthPower;
  initializeHeightEvidence(out, origN);
  const SolvedSpline solved = solveFieldInSpace(gctx, g, SolveHeights{&zP1, &zRef, &trueP1, effPower}, out);
  const std::optional<DepareIndex> depare = buildDepareClampIndex(*gctx.chart, *gctx.q, p.depareClamp, g.medianEdgeM);
  const ClampPass bounds{&zRef, &trueP1, &levels, &depare, p.bracketDeviation, gctx.bedMost};
  std::vector<char> limited = takeOutUnchartedExtrema(gctx, g, solved, bounds, out);
  reportPastBounds(out, bounds);
  auditFreeDepths(trueP1, out);
  reportSolveAudit(out, effPower, p.referenceFromOriginals);
  out.tin.depth = out.input.depth;
  out.tin.limited = std::move(limited);
}

} // namespace

void odtRelocateFreeVertices(CdtInput &io, int origN, const Quantizer &q, int iters)
{
  std::vector<char> movable(io.nodes.size(), 0);
  std::fill(movable.begin() + static_cast<std::ptrdiff_t>(origN), movable.end(), 1);
  for (int it = 0; it < iters; ++it)
  {
    odtRelaxStep(io, movable, q);
  }
}

void odtRelocateBedAdjacentVertices(TensionOdtCache &cache, const Quantizer &q)
{
  CdtInput &io = cache.input;
  std::vector<char> protectedNode(io.nodes.size(), 0);
  std::fill(protectedNode.begin(), protectedNode.begin() + static_cast<std::ptrdiff_t>(cache.fixedNodes), 1);
  const ConstrainedTriangulation ct = delaunayConstrained(io.nodes, io.constraints);
  for (const ConstraintSegment &constraint : ct.constrained)
  {
    protectedNode[static_cast<std::size_t>(constraint.u)] = 1;
    protectedNode[static_cast<std::size_t>(constraint.v)] = 1;
  }
  std::vector<char> movable(io.nodes.size(), 0);
  for (const Triangle &t : ct.mesh.triangles)
  {
    if (cache.bedMeshNode[static_cast<std::size_t>(t.a)] == 0 &&
        cache.bedMeshNode[static_cast<std::size_t>(t.b)] == 0 && cache.bedMeshNode[static_cast<std::size_t>(t.c)] == 0)
      continue;
    for (const int v : {t.a, t.b, t.c})
    {
      const std::size_t i = static_cast<std::size_t>(v);
      if (protectedNode[i] == 0 && cache.bedMeshNode[i] == 0)
      {
        movable[i] = 1;
      }
    }
  }
  odtRelaxStep(io, movable, q);
}

std::optional<double> pcgRelativeResidual(double residualNorm, double rhsNorm)
{
  if (!(rhsNorm > 0.0))
  {
    return std::nullopt;
  }
  const double ratio = residualNorm / rhsNorm;
  return std::isfinite(ratio) ? std::optional<double>(ratio) : std::nullopt;
}

namespace
{

// The mesh without the free nodes that no bed uses. `at` gives the place of a node of the cache in it, or -1.
struct BedMesh
{
  TinField tin;
  std::vector<int> at;
};

// Nodes of the chart, nodes that came with the beds, and nodes a bed runs through.
std::vector<char> nodesOfBeds(std::size_t seedEnd, const TensionOdtCache &cache)
{
  std::vector<char> used(cache.input.nodes.size(), 0);
  std::fill(used.begin(), used.begin() + cache.fixedNodes, 1);
  std::fill(used.begin() + static_cast<std::ptrdiff_t>(seedEnd), used.end(), 1);
  for (const ConstraintSegment &c : cache.input.constraints)
  {
    used[static_cast<std::size_t>(c.u)] = used[static_cast<std::size_t>(c.v)] = 1;
  }
  return used;
}

BedMesh meshOfBeds(std::size_t seedEnd, const TensionOdtCache &cache)
{
  const std::vector<Point> &nodes = cache.input.nodes;
  const std::vector<char> used = nodesOfBeds(seedEnd, cache);
  BedMesh out;
  out.at.assign(nodes.size(), -1);
  CdtInput in;
  for (std::size_t i = 0; i < nodes.size(); ++i)
  {
    if (used[i] != 0)
    {
      out.at[i] = static_cast<int>(in.nodes.size());
      in.nodes.push_back(nodes[i]);
      in.depth.push_back(cache.input.depth[i]);
    }
  }
  for (const ConstraintSegment &c : cache.input.constraints)
  {
    in.constraints.push_back({out.at[static_cast<std::size_t>(c.u)], out.at[static_cast<std::size_t>(c.v)], c.wall});
  }
  out.tin = buildTinField(delaunayConstrained(in.nodes, in.constraints), in.depth);
  return out;
}

// A free node takes its depth, and with it the charted levels it may not leave, from the triangles of the chart. Where
// a bed cut those triangles they were a dam: there the node takes them from the chart and the beds together (#262).
// Nodes from `seedEnd` on came with the beds.
void referToBeds(std::size_t seedEnd, TensionOdtCache &cache)
{
  if (cache.chartedConstraints < 0)
  {
    return;
  }
  const BedMesh mesh = meshOfBeds(seedEnd, cache);
  const Dcel dcel = buildDcel(mesh.tin.ct);
  int hint = 0;
  for (auto i = static_cast<std::size_t>(cache.fixedNodes); i < seedEnd; ++i)
  {
    const int face = mesh.at[i] < 0 ? locateFace(dcel, cache.input.nodes[i], hint) : -1;
    if (face < 0)
    {
      continue;
    }
    hint = face;
    const Triangle &t = mesh.tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
    if (std::max({t.a, t.b, t.c}) >= cache.fixedNodes) // the charted nodes come first in both
    {
      // Deeper only: a bed also turns edges in the water beside it, and one from shore to shore is a new dam.
      cache.input.depth[i] = std::max(cache.input.depth[i], baryDepth(mesh.tin, face, cache.input.nodes[i]));
    }
  }
}

void layChannelBeds(const SparseChart &chart, const TinField &baseTin, const ChartForms &forms,
                    const TensionSurfaceParams &params, TensionOdtCache &cache)
{
  if (params.channelBeds)
  {
    const std::size_t seedEnd = insertChannelBeds(findChannelBeds(chart, baseTin, forms.channels), cache);
    if (!cache.bedMeshNode.empty())
    {
      odtRelocateBedAdjacentVertices(cache, quantizerFromChart(chart));
    }
    referToBeds(seedEnd, cache);
  }
}

void enforceRuleM3(const SparseChart &chart, const Quantizer &q, TensionOdtCache &cache)
{
  std::vector<int> objId = labelChartObjects(cache.input);
  objId.resize(static_cast<std::size_t>(cache.fixedNodes));
  const DirectObjectEdgeStats m3 = splitDirectObjectEdges(chart, q, objId, cache.input);
  cache.freeNodes = static_cast<int>(cache.input.nodes.size()) - cache.fixedNodes;
  LL_LOG("M3", "split=%d rounds=%d rem_split=%d rem_constr=%d", m3.splitCount, m3.rounds, m3.remainingSplittable,
         m3.remainingConstrained);
}

// The seabed bends at the top of a bank and at the bottom of a pit. The classification names them; a sounding of the
// slope, the floor or a channel is none of them.
std::vector<FinePlace> placesOfForms(const ChartForms &forms, const TinField &baseTin,
                                     const std::vector<double> &spacingM, const TensionSurfaceParams &p)
{
  std::vector<FinePlace> out;
  if (!(p.formRefinement > 1.0))
  {
    return out;
  }
  const TinField field{baseTin.ct, spacingM};
  const Dcel dcel = buildDcel(baseTin.ct);
  for (const LandformObject &o : forms.landforms.objects)
  {
    const bool form = o.kind == LandformKind::Bank || o.kind == LandformKind::Pit;
    const int face = form && o.hasExtremum ? locateFace(dcel, o.extremum, 0) : -1;
    if (face >= 0)
    {
      out.push_back({o.extremum, baryDepth(field, face, o.extremum) / (p.cellsPerSpacing * p.formRefinement)});
    }
  }
  return out;
}

std::vector<FinePlace> joined(std::vector<FinePlace> a, const std::vector<FinePlace> &b)
{
  a.insert(a.end(), b.begin(), b.end());
  return a;
}

// The cell of a bank or a pit at every charted node; none where forms ask for no finer cells.
std::vector<double> cellsOfForms(std::vector<double> spacingM, const TensionSurfaceParams &p)
{
  if (!(p.formRefinement > 1.0))
  {
    return {};
  }
  for (double &m : spacingM)
  {
    m /= p.cellsPerSpacing * p.formRefinement;
  }
  return spacingM;
}

// The cell of open water at every charted node.
std::vector<double> openCells(std::vector<double> spacingM, const TensionSurfaceParams &p)
{
  for (double &m : spacingM)
  {
    m /= std::max(0.1, p.cellsPerSpacing);
  }
  return spacingM;
}

// The vertices of the graded mesh, with the depth of the plain triangulation as a first guess (#288 M1/M2).
void addGradedVertices(const GradedMeshInput &in, const TinField &water, TensionOdtCache &cache)
{
  const auto append = [&cache](const Point &p, double depth)
  {
    cache.input.nodes.push_back(p);
    cache.input.wallNode.push_back(false);
    cache.input.depth.push_back(depth);
  };
  GradedMesh mesh = gradedMesh(in);
  for (const GradedVertex &v : mesh.onLines)
  {
    append(v.pos, in.base->depth[static_cast<std::size_t>(v.charted)]);
  }
  cache.fixedNodes = static_cast<int>(cache.input.nodes.size());
  cache.input.constraints = std::move(mesh.constraints);
  for (const GradedVertex &v : mesh.free)
  {
    append(v.pos, baryDepth(water, v.baseFace, v.pos));
  }
  cache.freeNodes = static_cast<int>(cache.input.nodes.size()) - cache.fixedNodes;
}

// The spacing of the soundings at every vertex of the mesh, linear on the triangles of the chart.
std::vector<double> spacingAtNodes(const TinField &baseTin, const SoundingSpacing &spacing, const CdtInput &mesh)
{
  std::vector<double> out = spacing.atNodeM;
  const TinField field{baseTin.ct, spacing.atNodeM};
  const Dcel dcel = buildDcel(baseTin.ct);
  int hint = 0;
  for (std::size_t i = out.size(); i < mesh.nodes.size(); ++i)
  {
    const int inside = locateFace(dcel, mesh.nodes[i], hint);
    const int face = inside < 0 ? rimFaceBeside(dcel, mesh.nodes[i]) : inside;
    out.push_back(face < 0 ? spacing.typicalM : baryDepth(field, face, mesh.nodes[i]));
    hint = std::max(face, 0);
  }
  return out;
}

// #300: where an isobath runs into the shore or into another isobath, its last side has a depth of its own at each end.
// It is no line of one depth, so the floor passes it as any other side: the levels between the two have to cross it.
// For the classifier it still is the line it was.
CdtInput withoutSlopedLines(CdtInput in)
{
  const auto sloped = [&in](const ConstraintSegment &c) { return !c.wall && in.depth[c.u] != in.depth[c.v]; };
  in.constraints.erase(std::remove_if(in.constraints.begin(), in.constraints.end(), sloped), in.constraints.end());
  return in;
}

void splitQuays(const TinField &base, const SparseChart &chart, TensionOdtCache &cache)
{
  const int fixed = cache.fixedNodes;
  cache.initTin = splitQuaySeam(cache.initTin, QuayDepths(chart, base), landFaceMask(cache.initTin, chart), fixed);
  if (cache.initTin.quayFeet.empty())
    return;
  const auto &feet = cache.initTin.quayFeet;
  const int relaxed = static_cast<int>(std::count_if(feet.begin(), feet.end(), inferredQuayFoot));
  const int added = static_cast<int>(feet.size() - cache.input.depth.size()) - relaxed;
  cache.ct = cache.initTin.ct;
  cache.input.nodes = cache.ct.mesh.vertices;
  cache.input.depth = cache.initTin.depth;
  cache.input.constraints = cache.ct.constrained;
  cache.input.wallNode.insert(cache.input.wallNode.begin() + fixed, added, true);
  cache.input.wallNode.resize(feet.size(), true);
  const auto insertAtSeam = [fixed, added, relaxed](auto &values, auto empty)
  {
    if (!values.empty())
    {
      values.insert(values.begin() + fixed, added, empty);
      values.resize(values.size() + relaxed, empty);
    }
  };
  insertAtSeam(cache.bedTarget, std::numeric_limits<double>::quiet_NaN());
  insertAtSeam(cache.bedMost, std::numeric_limits<double>::quiet_NaN());
  insertAtSeam(cache.bedMeshNode, char{0});
  cache.fixedNodes += added;
  cache.wallNodes += added + relaxed;
  cache.freeNodes += relaxed;
}

} // namespace

std::vector<double> soundingSpacingAt(const TinField &baseTin, const SparseChart &chart, const CdtInput &mesh)
{
  if (baseTin.ct.mesh.triangles.empty())
  {
    return {};
  }
  const SoundingSpacing spacing = measureSoundingSpacing(
      baseTin, landFaceMask(baseTin, chart), labelChartObjects(cdtInputFromChart(chart)), quantizerFromChart(chart));
  return spacingAtNodes(baseTin, spacing, mesh);
}

std::string tensionMeshKey(const TensionSurfaceParams &params)
{
  std::ostringstream key;
  key << std::setprecision(17) << params.cellsPerSpacing << ',' << params.formRefinement << ',' << params.densityFactor
      << ',' << params.minSpacingM << ',' << params.maxSpacingM << ',' << params.maxFreeNodes << ',' << params.odtIters
      << ',' << params.channelBeds;
  return key.str();
}

TensionOdtCache prepareTensionMesh(const TinField &baseTin, const CdtInput &chartIn, const SparseChart &chart,
                                   const ChartForms &forms, const TensionSurfaceParams &params)
{
  const CdtInput baseIn = withoutSlopedLines(chartIn);
  TensionOdtCache cache;
  cache.input = baseIn;
  cache.wallNodes = countWallNodes(cache.input);
  cache.originalNodes = static_cast<int>(baseIn.nodes.size());
  cache.fixedNodes = cache.originalNodes;
  const Quantizer q = quantizerFromChart(chart);
  const std::vector<bool> baseLand = landFaceMask(baseTin, chart);
  const TinField water = waterReference(baseTin, chart);
  const SoundingSpacing spacing = measureSoundingSpacing(baseTin, baseLand, labelChartObjects(baseIn), q);
  const std::vector<double> formCells = cellsOfForms(spacing.atNodeM, params);
  const std::vector<FinePlace> bends = joined(placesOfForms(forms, baseTin, spacing.atNodeM, params),
                                              placesOfLineEnds(baseIn, baseTin.ct.mesh, q, formCells));
  addGradedVertices({&baseIn, &baseTin, &baseLand, &spacing.atNodeM, &q, params.cellsPerSpacing, params.maxFreeNodes,
                     joined(bends, placesOfTightGaps(baseIn, q, formCells, openCells(spacing.atNodeM, params)))},
                    water, cache);
  odtRelocateFreeVertices(cache.input, cache.fixedNodes, q, params.odtIters);
  enforceRuleM3(chart, q, cache);
  layChannelBeds(chart, baseTin, forms, params, cache);
  cache.ct = delaunayConstrained(cache.input.nodes, cache.input.constraints);
  forgetBedEdges(cache);
  cache.initTin = buildTinField(cache.ct, cache.input.depth);
  splitQuays(baseTin, chart, cache);
  cache.nodeSpacingM = spacingAtNodes(baseTin, spacing, cache.input);
  return cache;
}

namespace
{

GeomorphCtx contextOf(const TensionOdtCache &cache, const TinField &baseTin, const SparseChart &chart,
                      const Quantizer &q, const TensionSurfaceParams &params)
{
  GeomorphCtx out;
  out.baseTin = &baseTin;
  out.chart = &chart;
  out.q = &q;
  out.params = &params;
  out.bedTarget = cache.bedTarget.empty() ? nullptr : &cache.bedTarget;
  out.bedMost = cache.bedMost.empty() ? nullptr : &cache.bedMost;
  out.nodeSpacingM = cache.nodeSpacingM.empty() ? nullptr : &cache.nodeSpacingM;
  return out;
}

std::vector<char> bedNodesOf(const TensionOdtCache &cache)
{
  std::vector<char> out(cache.bedTarget.size(), 0);
  for (auto n = static_cast<std::size_t>(cache.fixedNodes); n < out.size(); ++n)
  {
    out[n] = std::isfinite(cache.bedTarget[n]) ? 1 : 0;
  }
  return out;
}

// #288: patches on the triangles, once the depths of the vertices are final.
void curveFacets(const SparseChart &chart, TensionSurfaceResult &out)
{
  const std::vector<bool> undrawn = isobathFaceMask(out.tin, chart);
  const CurvingStats s =
      curveTin(out.tin, unsolvedFaceMask(out.tin, chart), strip_detail::ladderLevels(chart), {.undrawn = &undrawn});
  out.stats.curvedExtremaLeft = s.extremaLeft;
  out.stats.curvedExtremaWorstM = s.extremaWorstM;
  LL_LOG("curved", "gentler=%d unlimited=%d rounds=%d extrema left=%d worst=%.6f m", s.limitedSlopes, s.unlimited,
         s.extremaRounds, s.extremaLeft, s.extremaWorstM);
}

// The mesh with its first guess, before any solve.
TensionSurfaceResult unsolvedSurface(const TensionOdtCache &cache)
{
  TensionSurfaceResult out;
  out.input = cache.input;
  out.tin = cache.initTin;
  out.stats.originalNodes = cache.originalNodes;
  out.stats.fixedNodes = cache.fixedNodes;
  out.stats.freeNodes = cache.freeNodes;
  out.stats.wallNodes = cache.wallNodes;
  return out;
}

} // namespace

TensionSurfaceResult solveTensionSurface(const TensionOdtCache &cache, const TinField &baseTin,
                                         const SparseChart &chart, const ChartForms &forms,
                                         const TensionSurfaceParams &params)
{
  TensionSurfaceResult out = unsolvedSurface(cache);
  if (cache.freeNodes > 0)
  {
    const Quantizer q = quantizerFromChart(chart);
    GeomorphCtx gctx = contextOf(cache, baseTin, chart, q, params);
    gctx.forms = &forms;
    AxisCorridor corridor;
    if (params.thalwegWeight > 1e-6)
    {
      corridor = measureChannelAxisCorridor(forms.axes);
      gctx.corridor = &corridor;
    }
    solveAndClampDepths(gctx, out);
  }
  out.bedNode = bedNodesOf(cache);
  if (params.curvedFacets)
  {
    curveFacets(chart, out);
  }
  return out;
}

TensionSurfaceResult buildTensionSurface(const TinField &baseTin, const CdtInput &baseIn, const SparseChart &chart,
                                         const ChartForms &forms, const TensionSurfaceParams &params)
{
  return solveTensionSurface(prepareTensionMesh(baseTin, baseIn, chart, forms, params), baseTin, chart, forms, params);
}

} // namespace leadline
