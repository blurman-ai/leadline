#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <map>
#include <utility>
#include <vector>

#include "cdt.h"
#include "dcel.h"
#include "interpolate/local_relax.h"
#include "interpolate/local_relax_qp.h"
#include "interpolate/sample.h"
#include "interpolate/strip_common.h"
#include "point.h"
#include "quantizer.h"

namespace leadline
{

namespace
{

constexpr double kLtMinFactor = 2.5;
constexpr double kLtMaxFactor = 30.0;
constexpr double kDefaultLtScale = 4.0;
constexpr int kGlobalPdasIters = 20;
constexpr int kGlobalCgIters = 2000;
constexpr int kLtDiffusionIters = 80;

struct Vec2
{
  double x = 0.0;
  double y = 0.0;
};

Vec2 deltaWorld(const Point &from, const Point &to, const Quantizer &q)
{
  return Vec2{static_cast<double>(to.x - from.x) / q.scaleX(), static_cast<double>(to.y - from.y) / q.scaleY()};
}

double dot2(const Vec2 &a, const Vec2 &b) { return a.x * b.x + a.y * b.y; }

double cross2(const Vec2 &a, const Vec2 &b) { return a.x * b.y - a.y * b.x; }

using EdgeKey = std::pair<int, int>;

struct RawCot
{
  EdgeKey key;
  double w = 0.0;
};

struct GMeshEdge
{
  int a = 0;
  int b = 1;
  double w = 0.0;
  int faces = 0;
};

struct GMesh
{
  const LiveCdt *live = nullptr;
  const Quantizer *q = nullptr;
  const std::vector<NodeBracket> *brackets = nullptr;
  int n = 0;
  int origN = 0;
  std::vector<std::vector<std::pair<int, double>>> adj;
  std::vector<double> mass;
  std::vector<GMeshEdge> edges;
  double medianArea = 1e-9;
};

struct FaceAccum
{
  const LiveCdt *live = nullptr;
  const Quantizer *q = nullptr;
  const std::vector<char> *negative = nullptr;
  int origN = 0;
  std::vector<double> *mass = nullptr;
  std::vector<RawCot> *raw = nullptr;
  std::vector<double> *areas = nullptr;
};

struct GRow
{
  int self = -1;
  double wsum = 0.0;
  double alpha = 0.0;
  double fixedConst = 0.0;
  std::vector<std::pair<int, double>> terms;
};

struct GProblem
{
  std::vector<int> verts;
  std::vector<int> vSlot;
  std::vector<double> z;
  std::vector<double> lo;
  std::vector<double> hi;
  std::vector<GRow> rows;
  std::vector<double> slopeDiag;
  std::vector<double> slopeRhs;
  std::vector<double> diag;
  std::vector<char> active;
  int n = 0;
};

struct RowCtx
{
  const GMesh *m = nullptr;
  const LocalRelaxChartContext *ctx = nullptr;
  GProblem *p = nullptr;
  const std::vector<double> *lt = nullptr;
};

std::array<double, 3> gHalfCots(const Vec2 &ab, const Vec2 &ac, const Vec2 &bc, double area2)
{
  const double cotA = 0.5 * dot2(ab, ac) / area2;
  const double cotB = 0.5 * dot2(Vec2{-ab.x, -ab.y}, bc) / area2;
  const double cotC = 0.5 * dot2(Vec2{-ac.x, -ac.y}, Vec2{-bc.x, -bc.y}) / area2;
  return {cotA, cotB, cotC};
}

bool edgeBlends(const FaceAccum &c, int u, int v)
{
  if (u < c.origN && v < c.origN)
  {
    return c.live->edgeBlendsThrough(u, v);
  }
  return (*c.negative)[static_cast<std::size_t>(u)] == (*c.negative)[static_cast<std::size_t>(v)];
}

bool waterFace(const FaceAccum &c, const Triangle &t)
{
  return edgeBlends(c, t.a, t.b) && edgeBlends(c, t.b, t.c) && edgeBlends(c, t.c, t.a);
}

void accumFace(const FaceAccum &c, int f)
{
  const Triangle t = c.live->face(f);
  if (!waterFace(c, t))
  {
    return;
  }
  const Point &pa = c.live->vertex(t.a);
  const Point &pb = c.live->vertex(t.b);
  const Point &pc = c.live->vertex(t.c);
  const Vec2 ab = deltaWorld(pa, pb, *c.q), ac = deltaWorld(pa, pc, *c.q), bc = deltaWorld(pb, pc, *c.q);
  const double area2 = std::abs(cross2(ab, ac));
  if (area2 <= 1e-18)
  {
    return;
  }
  const double area = 0.5 * area2;
  c.areas->push_back(area);
  (*c.mass)[static_cast<std::size_t>(t.a)] += area / 3.0;
  (*c.mass)[static_cast<std::size_t>(t.b)] += area / 3.0;
  (*c.mass)[static_cast<std::size_t>(t.c)] += area / 3.0;
  const std::array<double, 3> cot = gHalfCots(ab, ac, bc, area2);
  c.raw->push_back({std::minmax(t.b, t.c), cot[0]});
  c.raw->push_back({std::minmax(t.a, t.c), cot[1]});
  c.raw->push_back({std::minmax(t.a, t.b), cot[2]});
}

double medianArea(std::vector<double> &areas)
{
  if (areas.empty())
  {
    return 1e-9;
  }
  std::sort(areas.begin(), areas.end());
  return std::max(areas[areas.size() / 2], 1e-9);
}

std::vector<GMeshEdge> mergeEdges(std::vector<RawCot> &raw)
{
  std::sort(raw.begin(), raw.end(), [](const RawCot &a, const RawCot &b) { return a.key < b.key; });
  std::vector<GMeshEdge> out;
  for (std::size_t i = 0; i < raw.size();)
  {
    const EdgeKey key = raw[i].key;
    double sum = 0.0;
    int faces = 0;
    while (i < raw.size() && raw[i].key == key)
    {
      sum += raw[i].w;
      ++faces;
      ++i;
    }
    const double w = faces == 1 ? std::max(sum, 0.0) : sum;
    if (std::abs(w) > 1e-15)
    {
      out.push_back(GMeshEdge{key.first, key.second, w, faces});
    }
  }
  return out;
}

std::vector<char> barrierSigns(const LiveCdt &live, const std::vector<NodeBracket> &brackets,
                               const LocalRelaxChartContext &ctx, int origN)
{
  std::vector<char> negative(static_cast<std::size_t>(live.vertexCount()), 0);
  for (int i = 0; i < origN; ++i)
  {
    negative[static_cast<std::size_t>(i)] = live.depth(i) < 0.0 ? 1 : 0;
  }
  const bool haveBase = !ctx.baseTin.ct.mesh.triangles.empty();
  const Dcel dcel = haveBase ? buildDcel(ctx.baseTin.ct) : Dcel{};
  int hint = 0;
  for (int i = origN; i < live.vertexCount(); ++i)
  {
    bool neg = i < static_cast<int>(brackets.size()) && brackets[static_cast<std::size_t>(i)].ok &&
               0.5 * (brackets[static_cast<std::size_t>(i)].lo + brackets[static_cast<std::size_t>(i)].hi) < 0.0;
    if (haveBase)
    {
      const int face = locateFace(dcel, live.vertex(i), hint);
      if (face >= 0)
      {
        hint = face;
        neg = baryDepth(ctx.baseTin, face, live.vertex(i)) < 0.0;
      }
    }
    negative[static_cast<std::size_t>(i)] = neg ? 1 : 0;
  }
  return negative;
}

GMesh buildMesh(const LiveCdt &live, const Quantizer &q, const std::vector<NodeBracket> &brackets,
                int originalNodeCount, const LocalRelaxChartContext &ctx)
{
  GMesh m;
  m.live = &live;
  m.q = &q;
  m.brackets = &brackets;
  m.origN = originalNodeCount;
  m.n = live.vertexCount();
  m.mass.assign(static_cast<std::size_t>(m.n), 0.0);
  std::vector<RawCot> raw;
  std::vector<double> areas;
  raw.reserve(static_cast<std::size_t>(live.faceCount()) * 3);
  const std::vector<char> negative = barrierSigns(live, brackets, ctx, originalNodeCount);
  const FaceAccum accum{&live, &q, &negative, originalNodeCount, &m.mass, &raw, &areas};
  for (int f = 0; f < live.faceCount(); ++f)
  {
    accumFace(accum, f);
  }
  m.medianArea = medianArea(areas);
  m.edges = mergeEdges(raw);
  m.adj.assign(static_cast<std::size_t>(m.n), {});
  for (const GMeshEdge &e : m.edges)
  {
    m.adj[static_cast<std::size_t>(e.a)].push_back({e.b, e.w});
    m.adj[static_cast<std::size_t>(e.b)].push_back({e.a, e.w});
  }
  return m;
}

double flatAtten(const Point &pv, const Quantizer &q, const LocalRelaxChartContext &ctx)
{
  double atten = 1.0;
  for (const FlatSoundingPin &pin : ctx.flatSoundings)
  {
    if (!(pin.radiusM > 0.0))
    {
      continue;
    }
    const double d = strip_detail::worldLen(q, static_cast<double>(pv.x - pin.px), static_cast<double>(pv.y - pin.py));
    if (d < pin.radiusM)
    {
      const double sigma = 0.5 * pin.radiusM;
      atten = std::min(atten, 1.0 - std::exp(-(d * d) / (2.0 * sigma * sigma)));
    }
  }
  return atten;
}

void initBaseLt(const GMesh &m, const LocalRelaxChartContext &ctx, double c, double fallback, std::vector<double> &base)
{
  base.assign(static_cast<std::size_t>(m.n), fallback);
  for (int i = 0; i < m.origN && i < static_cast<int>(ctx.origStripWidthM.size()); ++i)
  {
    const double w = ctx.origStripWidthM[static_cast<std::size_t>(i)];
    base[static_cast<std::size_t>(i)] = w > 0.0 ? c * w : fallback;
  }
}

void diffuseLtOnce(const GMesh &m, std::vector<double> &cur)
{
  std::vector<double> next = cur;
  for (int v = m.origN; v < m.n; ++v)
  {
    double sum = 0.0;
    int count = 0;
    for (const auto &nb : m.adj[static_cast<std::size_t>(v)])
    {
      sum += cur[static_cast<std::size_t>(nb.first)];
      ++count;
    }
    if (count > 0)
    {
      next[static_cast<std::size_t>(v)] = sum / static_cast<double>(count);
    }
  }
  cur.swap(next);
}

std::vector<double> buildLt(const GMesh &m, const LocalRelaxChartContext &ctx, const LocalRelaxParams &params)
{
  const double hMed = ctx.medianEdgeM > 0.0 ? ctx.medianEdgeM : 100.0;
  const double fallback = kDefaultLtScale * hMed;
  std::vector<double> base;
  initBaseLt(m, ctx, params.tensionFieldC, fallback, base);
  for (int it = 0; it < kLtDiffusionIters; ++it)
  {
    diffuseLtOnce(m, base);
  }
  const double hLocal = std::max(std::sqrt(m.medianArea * 2.309401076758503), 1.0);
  std::vector<double> lt(static_cast<std::size_t>(m.n), 0.0);
  for (int i = 0; i < m.n; ++i)
  {
    const double bounded = std::clamp(base[static_cast<std::size_t>(i)], kLtMinFactor * hLocal, kLtMaxFactor * hLocal);
    const Point &pv = m.live->vertex(i);
    lt[static_cast<std::size_t>(i)] = bounded * flatAtten(pv, *m.q, ctx);
  }
  return lt;
}

void initUnknowns(const GMesh &m, GProblem &p)
{
  p.vSlot.assign(static_cast<std::size_t>(m.n), -1);
  for (int v = m.origN; v < m.n; ++v)
  {
    const std::size_t idx = static_cast<std::size_t>(v);
    if (idx >= m.brackets->size() || !(*m.brackets)[idx].ok)
    {
      continue;
    }
    p.vSlot[idx] = static_cast<int>(p.verts.size());
    p.verts.push_back(v);
  }
  p.n = static_cast<int>(p.verts.size());
  p.z.resize(static_cast<std::size_t>(p.n));
  p.lo.resize(static_cast<std::size_t>(p.n));
  p.hi.resize(static_cast<std::size_t>(p.n));
  p.active.assign(static_cast<std::size_t>(p.n), 0);
  for (int s = 0; s < p.n; ++s)
  {
    const int v = p.verts[static_cast<std::size_t>(s)];
    const std::size_t idx = static_cast<std::size_t>(v);
    p.lo[static_cast<std::size_t>(s)] = (*m.brackets)[idx].lo;
    p.hi[static_cast<std::size_t>(s)] = (*m.brackets)[idx].hi;
    // Deterministic start independent of the in-loop accumulated height history.
    p.z[static_cast<std::size_t>(s)] = 0.5 * (p.lo[static_cast<std::size_t>(s)] + p.hi[static_cast<std::size_t>(s)]);
  }
}

bool rowLinearPrecise(const GMesh &m, int u, double wsum)
{
  const Point &center = m.live->vertex(u);
  double mx = 0.0;
  double my = 0.0;
  double maxLen = 0.0;
  for (const auto &nb : m.adj[static_cast<std::size_t>(u)])
  {
    const Vec2 d = deltaWorld(center, m.live->vertex(nb.first), *m.q);
    mx += nb.second * d.x;
    my += nb.second * d.y;
    maxLen = std::max(maxLen, std::hypot(d.x, d.y));
  }
  return wsum > 0.0 && std::max(std::abs(mx), std::abs(my)) <= 1e-8 * wsum * std::max(maxLen, 1.0);
}

double rowFixedConst(const GMesh &m, int u, const GRow &row, bool freeRow)
{
  double fixed = freeRow ? 0.0 : row.wsum * m.live->depth(u);
  for (const auto &nb : m.adj[static_cast<std::size_t>(u)])
  {
    if (nb.first < m.origN)
    {
      fixed -= nb.second * m.live->depth(nb.first);
    }
  }
  return fixed;
}

void appendFreeTerms(const GMesh &m, int u, const GProblem &p, GRow &row)
{
  for (const auto &nb : m.adj[static_cast<std::size_t>(u)])
  {
    if (nb.first >= m.origN)
    {
      const int slot = p.vSlot[static_cast<std::size_t>(nb.first)];
      if (slot >= 0)
      {
        row.terms.push_back({slot, -nb.second});
      }
    }
  }
  if (row.self >= 0)
  {
    row.terms.push_back({row.self, row.wsum});
  }
}

void addRow(const RowCtx &c, int u, bool freeRow)
{
  const GMesh &m = *c.m;
  if (m.adj[static_cast<std::size_t>(u)].empty())
  {
    return;
  }
  GRow row;
  row.self = freeRow ? c.p->vSlot[static_cast<std::size_t>(u)] : -1;
  if (freeRow && row.self < 0)
  {
    return;
  }
  for (const auto &nb : m.adj[static_cast<std::size_t>(u)])
  {
    row.wsum += nb.second;
  }
  if (!freeRow && !rowLinearPrecise(m, u, row.wsum))
  {
    return;
  }
  row.fixedConst = rowFixedConst(m, u, row, freeRow);
  appendFreeTerms(m, u, *c.p, row);
  const double mass = std::max(m.mass[static_cast<std::size_t>(u)], 0.1 * m.medianArea);
  const double lt = (*c.lt)[static_cast<std::size_t>(u)];
  row.alpha = (lt * lt) / mass;
  c.p->rows.push_back(std::move(row));
}

void buildRows(const RowCtx &c)
{
  const GMesh &m = *c.m;
  for (int u = 0; u < m.origN; ++u)
  {
    const std::size_t idx = static_cast<std::size_t>(u);
    if (idx < c.ctx->smoothHaloOriginal.size() && c.ctx->smoothHaloOriginal[idx] != 0)
    {
      addRow(c, u, false);
    }
  }
  for (int u = m.origN; u < m.n; ++u)
  {
    if (c.p->vSlot[static_cast<std::size_t>(u)] >= 0)
    {
      addRow(c, u, true);
    }
  }
}

std::pair<int, int> slopeEdgeEnds(const GMesh &m, const GMeshEdge &e)
{
  if (e.a < m.origN && e.b >= m.origN)
  {
    return {e.a, e.b};
  }
  if (e.b < m.origN && e.a >= m.origN)
  {
    return {e.b, e.a};
  }
  return {-1, -1};
}

void addSlopeEdge(const RowCtx &c, const GMeshEdge &e, double weight)
{
  const GMesh &m = *c.m;
  const std::pair<int, int> ends = slopeEdgeEnds(m, e);
  const int ci = ends.first;
  const int ji = ends.second;
  if (ci < 0 || ci >= static_cast<int>(c.ctx->slopeTarget.size()) ||
      !c.ctx->slopeTarget[static_cast<std::size_t>(ci)].valid || !(e.w > 0.0))
  {
    return;
  }
  const int slot = c.p->vSlot[static_cast<std::size_t>(ji)];
  if (slot < 0)
  {
    return;
  }
  const Vec2 d = deltaWorld(m.live->vertex(ci), m.live->vertex(ji), *m.q);
  const double d2 = std::max(d.x * d.x + d.y * d.y, 1e-12);
  const double ltC = (*c.lt)[static_cast<std::size_t>(ci)];
  const double gamma = weight * e.w * (ltC * ltC) / d2;
  const ContourSlopeTarget &tg = c.ctx->slopeTarget[static_cast<std::size_t>(ci)];
  c.p->slopeDiag[static_cast<std::size_t>(slot)] += gamma;
  c.p->slopeRhs[static_cast<std::size_t>(slot)] += gamma * (m.live->depth(ci) + tg.gx * d.x + tg.gy * d.y);
}

void addSlopePenalties(const RowCtx &c, double weight)
{
  for (const GMeshEdge &e : c.m->edges)
  {
    addSlopeEdge(c, e, weight);
  }
}

void buildDiag(GProblem &p)
{
  p.diag.assign(static_cast<std::size_t>(p.n), 0.0);
  for (const GRow &row : p.rows)
  {
    for (const auto &t : row.terms)
    {
      p.diag[static_cast<std::size_t>(t.first)] += row.alpha * t.second * t.second;
    }
    if (row.self >= 0)
    {
      p.diag[static_cast<std::size_t>(row.self)] += row.wsum;
    }
  }
  for (int i = 0; i < p.n; ++i)
  {
    const std::size_t idx = static_cast<std::size_t>(i);
    p.diag[idx] += p.slopeDiag[idx];
    if (!(p.diag[idx] > 1e-18))
    {
      p.diag[idx] = 1.0;
    }
  }
}

void buildProblem(const GMesh &m, const LocalRelaxChartContext &ctx, GProblem &p, const std::vector<double> &lt,
                  const LocalRelaxParams &params)
{
  initUnknowns(m, p);
  const RowCtx rows{&m, &ctx, &p, &lt};
  buildRows(rows);
  p.slopeDiag.assign(static_cast<std::size_t>(p.n), 0.0);
  p.slopeRhs.assign(static_cast<std::size_t>(p.n), 0.0);
  if (params.slopeWeight > 0.0 && !ctx.slopeTarget.empty())
  {
    addSlopePenalties(rows, params.slopeWeight);
  }
  buildDiag(p);
}

void computeGradient(const GProblem &p, std::vector<double> &g)
{
  g.assign(static_cast<std::size_t>(p.n), 0.0);
  for (const GRow &row : p.rows)
  {
    double res = row.fixedConst;
    for (const auto &t : row.terms)
    {
      res += t.second * p.z[static_cast<std::size_t>(t.first)];
    }
    if (row.self >= 0)
    {
      g[static_cast<std::size_t>(row.self)] += res;
    }
    const double scaled = row.alpha * res;
    for (const auto &t : row.terms)
    {
      g[static_cast<std::size_t>(t.first)] += scaled * t.second;
    }
  }
  for (int i = 0; i < p.n; ++i)
  {
    const std::size_t idx = static_cast<std::size_t>(i);
    g[idx] += p.slopeDiag[idx] * p.z[idx] - p.slopeRhs[idx];
  }
}

void applyQ(const GProblem &p, const std::vector<double> &v, std::vector<double> &out)
{
  out.assign(static_cast<std::size_t>(p.n), 0.0);
  for (const GRow &row : p.rows)
  {
    double rs = 0.0;
    for (const auto &t : row.terms)
    {
      rs += t.second * v[static_cast<std::size_t>(t.first)];
    }
    if (row.self >= 0)
    {
      out[static_cast<std::size_t>(row.self)] += rs;
    }
    const double scaled = row.alpha * rs;
    for (const auto &t : row.terms)
    {
      out[static_cast<std::size_t>(t.first)] += scaled * t.second;
    }
  }
  for (int i = 0; i < p.n; ++i)
  {
    out[static_cast<std::size_t>(i)] += p.slopeDiag[static_cast<std::size_t>(i)] * v[static_cast<std::size_t>(i)];
  }
}

double dotVec(const std::vector<double> &a, const std::vector<double> &b)
{
  double sum = 0.0;
  for (std::size_t i = 0; i < a.size(); ++i)
  {
    sum += a[i] * b[i];
  }
  return sum;
}

struct PcgWork
{
  std::vector<double> r;
  std::vector<double> pre;
  std::vector<double> dir;
  std::vector<double> ap;
  double rz = 0.0;
};

void precondition(const GProblem &p, const std::vector<double> &r, std::vector<double> &pre)
{
  pre.resize(static_cast<std::size_t>(p.n));
  for (int i = 0; i < p.n; ++i)
  {
    const std::size_t idx = static_cast<std::size_t>(i);
    pre[idx] = p.active[idx] == 0 ? r[idx] / p.diag[idx] : 0.0;
  }
}

void advancePcg(PcgWork &st, double step, std::vector<double> &delta)
{
  const std::size_t n = delta.size();
  for (std::size_t i = 0; i < n; ++i)
  {
    delta[i] += step * st.dir[i];
    st.r[i] -= step * st.ap[i];
  }
}

void nextPcgDirection(const GProblem &p, PcgWork &st)
{
  precondition(p, st.r, st.pre);
  const double rzNew = dotVec(st.r, st.pre);
  const double beta = st.rz > 0.0 ? rzNew / st.rz : 0.0;
  st.rz = rzNew;
  for (std::size_t i = 0; i < st.dir.size(); ++i)
  {
    st.dir[i] = st.pre[i] + beta * st.dir[i];
  }
}

int pcgStep(const GProblem &p, PcgWork &st, double rhsNorm, std::vector<double> &delta)
{
  applyQ(p, st.dir, st.ap);
  for (int i = 0; i < p.n; ++i)
  {
    if (p.active[static_cast<std::size_t>(i)] != 0)
    {
      st.ap[static_cast<std::size_t>(i)] = 0.0;
    }
  }
  const double denom = dotVec(st.dir, st.ap);
  if (!(denom > 0.0))
  {
    return -1;
  }
  advancePcg(st, st.rz / denom, delta);
  if (std::sqrt(dotVec(st.r, st.r)) <= 1e-10 * rhsNorm)
  {
    return 1;
  }
  nextPcgDirection(p, st);
  return 0;
}

int pcgSolve(const GProblem &p, const std::vector<double> &rhs, int maxIters, std::vector<double> &delta,
             double &relOut)
{
  delta.assign(static_cast<std::size_t>(p.n), 0.0);
  const double rhsNorm = std::sqrt(dotVec(rhs, rhs));
  relOut = 0.0;
  if (maxIters <= 0 || !(rhsNorm > 1e-15))
  {
    return 0;
  }
  PcgWork st;
  st.r = rhs;
  precondition(p, st.r, st.pre);
  st.dir = st.pre;
  st.ap.assign(static_cast<std::size_t>(p.n), 0.0);
  st.rz = dotVec(st.r, st.pre);
  for (int it = 0; it < maxIters; ++it)
  {
    const int rc = pcgStep(p, st, rhsNorm, delta);
    if (rc != 0)
    {
      relOut = std::sqrt(dotVec(st.r, st.r)) / rhsNorm;
      return it + 1;
    }
  }
  relOut = std::sqrt(dotVec(st.r, st.r)) / rhsNorm;
  return maxIters;
}

bool updateActive(GProblem &p, const std::vector<double> &g)
{
  bool changed = false;
  for (int i = 0; i < p.n; ++i)
  {
    const std::size_t idx = static_cast<std::size_t>(i);
    const double cand = p.z[idx] - g[idx] / p.diag[idx];
    const char next = cand < p.lo[idx] ? 1 : (cand > p.hi[idx] ? 2 : 0);
    if (next != p.active[idx])
    {
      p.active[idx] = next;
      changed = true;
    }
    if (next == 1)
    {
      p.z[idx] = p.lo[idx];
    }
    else if (next == 2)
    {
      p.z[idx] = p.hi[idx];
    }
  }
  return changed;
}

void clampFinal(GProblem &p)
{
  for (int i = 0; i < p.n; ++i)
  {
    const std::size_t idx = static_cast<std::size_t>(i);
    if (p.z[idx] < p.lo[idx])
    {
      p.z[idx] = p.lo[idx];
      p.active[idx] = 1;
    }
    else if (p.z[idx] > p.hi[idx])
    {
      p.z[idx] = p.hi[idx];
      p.active[idx] = 2;
    }
  }
}

void countKkt(const GProblem &p, const std::vector<double> &g, LocalRelaxStats &stats)
{
  double worst = 0.0;
  for (int i = 0; i < p.n; ++i)
  {
    const std::size_t idx = static_cast<std::size_t>(i);
    if (p.active[idx] == 1)
    {
      ++stats.clamped;
      ++stats.clampedLo;
    }
    else if (p.active[idx] == 2)
    {
      ++stats.clamped;
      ++stats.clampedHi;
    }
    const double viol =
        p.active[idx] == 0 ? std::abs(g[idx]) : (p.active[idx] == 1 ? std::max(0.0, -g[idx]) : std::max(0.0, g[idx]));
    worst = std::max(worst, viol);
  }
  stats.maxKktViolation = std::max(stats.maxKktViolation, worst);
}

struct PdasScratch
{
  std::vector<double> g;
  std::vector<double> rhs;
  std::vector<double> delta;
};

void prepareRhs(const GProblem &p, PdasScratch &s)
{
  for (int i = 0; i < p.n; ++i)
  {
    const std::size_t idx = static_cast<std::size_t>(i);
    s.rhs[idx] = p.active[idx] == 0 ? -s.g[idx] : 0.0;
  }
}

void applyDelta(GProblem &p, const std::vector<double> &delta)
{
  for (int i = 0; i < p.n; ++i)
  {
    if (p.active[static_cast<std::size_t>(i)] == 0)
    {
      p.z[static_cast<std::size_t>(i)] += delta[static_cast<std::size_t>(i)];
    }
  }
}

bool pdasIteration(GProblem &p, PdasScratch &s, LocalRelaxStats &stats)
{
  ++stats.pdasIters;
  computeGradient(p, s.g);
  prepareRhs(p, s);
  if (std::sqrt(dotVec(s.rhs, s.rhs)) > 1e-14)
  {
    double rel = 0.0;
    stats.solverIters += pcgSolve(p, s.rhs, kGlobalCgIters, s.delta, rel);
  }
  else
  {
    s.delta.assign(static_cast<std::size_t>(p.n), 0.0);
  }
  applyDelta(p, s.delta);
  computeGradient(p, s.g);
  return updateActive(p, s.g);
}

void solvePdas(GProblem &p, LocalRelaxStats &stats)
{
  PdasScratch s;
  s.rhs.assign(static_cast<std::size_t>(p.n), 0.0);
  for (int it = 0; it < kGlobalPdasIters; ++it)
  {
    if (!pdasIteration(p, s, stats))
    {
      break;
    }
  }
  clampFinal(p);
  computeGradient(p, s.g);
  countKkt(p, s.g, stats);
}

void writeBack(LiveCdt &mesh, const GProblem &p, LocalRelaxStats &stats)
{
  for (int s = 0; s < p.n; ++s)
  {
    const int v = p.verts[static_cast<std::size_t>(s)];
    ++stats.relaxedNodes;
    const double before = mesh.depth(v);
    const double settled = p.z[static_cast<std::size_t>(s)];
    if (settled == before || !mesh.setDepth(v, settled))
    {
      continue;
    }
    ++stats.written;
    stats.maxShiftM = std::max(stats.maxShiftM, std::abs(settled - before));
  }
}

} // namespace

LocalRelaxStats relaxBiharmonicQpGlobal(const QpRelaxInputs &in, const LocalRelaxParams &params)
{
  LocalRelaxStats stats;
  if (in.mesh == nullptr || in.quant == nullptr || in.brackets == nullptr || in.chartCtx == nullptr ||
      in.mesh->vertexCount() <= in.originalNodeCount)
  {
    return stats;
  }
  const GMesh mesh = buildMesh(*in.mesh, *in.quant, *in.brackets, in.originalNodeCount, *in.chartCtx);
  const std::vector<double> lt = buildLt(mesh, *in.chartCtx, params);
  GProblem problem;
  buildProblem(mesh, *in.chartCtx, problem, lt, params);
  if (problem.n == 0)
  {
    return stats;
  }
  stats.calls = 1;
  stats.ballMax = mesh.n;
  solvePdas(problem, stats);
  writeBack(*in.mesh, problem, stats);
  return stats;
}

} // namespace leadline
