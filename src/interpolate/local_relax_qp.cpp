#include "interpolate/local_relax_qp.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <map>
#include <utility>
#include <vector>

#include "geomorph/slope.h"
#include "interpolate/local_relax.h"
#include "interpolate/source_spacing.h"
#include "interpolate/strip_common.h"
#include "profile/profiler.h"

namespace leadline
{

namespace
{

constexpr double kMinAreaRatio = 0.1;
constexpr double kTensionFieldMinFactor = 2.5;
constexpr double kTensionFieldMaxFactor = 30.0;
constexpr double kDefaultTensionScale = 4.0;
constexpr double kCgRelTol = 1e-10;
constexpr int kMinQpCgIters = 40;

using EdgeKey = std::pair<int, int>;

struct Vec2
{
  double x = 0.0;
  double y = 0.0;
};

Vec2 worldDelta(const Point &from, const Point &to, const Quantizer &q)
{
  return Vec2{static_cast<double>(to.x - from.x) / q.scaleX(), static_cast<double>(to.y - from.y) / q.scaleY()};
}

double dot2(const Vec2 &a, const Vec2 &b) { return a.x * b.x + a.y * b.y; }

double cross2(const Vec2 &a, const Vec2 &b) { return a.x * b.y - a.y * b.x; }

bool containsSorted(const std::vector<int> &sorted, int v)
{
  return std::binary_search(sorted.begin(), sorted.end(), v);
}

int findSorted(const std::vector<int> &sorted, int v)
{
  const auto it = std::lower_bound(sorted.begin(), sorted.end(), v);
  return (it != sorted.end() && *it == v) ? static_cast<int>(it - sorted.begin()) : -1;
}

// --- Chart context builders (run once per chart before the insertion loop) -----------------------

// Smooth original vertices C_smooth (BRIEF §0.1): underwater originals whose contour turn in world
// metres is < 50 deg and which are not junctions. Sharp source-contour breaks (>= 50 deg), walls,
// coastlines and isolated flat-patch SOUNDG pins stay 0 (Navier hinge / free boundary).
bool isContourKink(const CdtInput &in, const std::vector<std::vector<int>> &adj, std::size_t i, const Quantizer &q)
{
  constexpr double kCosKink50 = 0.6427876096865393; // cos(50 deg)
  if (adj[i].size() > 2)
  {
    return true;
  }
  if (adj[i].size() < 2)
  {
    return false;
  }
  const Vec2 u1 = worldDelta(in.nodes[static_cast<std::size_t>(adj[i][0])], in.nodes[i], q);
  const Vec2 u2 = worldDelta(in.nodes[i], in.nodes[static_cast<std::size_t>(adj[i][1])], q);
  const double l1 = std::hypot(u1.x, u1.y);
  const double l2 = std::hypot(u2.x, u2.y);
  return !(l1 > 1e-9 && l2 > 1e-9 && dot2(u1, u2) / (l1 * l2) > kCosKink50);
}

std::vector<char> markSmoothContourVertices(const CdtInput &in, const Quantizer &q)
{
  const std::size_t n = in.nodes.size();
  std::vector<std::vector<int>> adj(n);
  for (const ConstraintSegment &c : in.constraints)
  {
    if (c.wall || c.u < 0 || c.v < 0 || static_cast<std::size_t>(c.u) >= n || static_cast<std::size_t>(c.v) >= n)
    {
      continue;
    }
    adj[static_cast<std::size_t>(c.u)].push_back(c.v);
    adj[static_cast<std::size_t>(c.v)].push_back(c.u);
  }
  std::vector<char> smooth(n, 0);
  for (std::size_t i = 0; i < n; ++i)
  {
    // Every water original (contour vertex or sounding) carries a Dirichlet curvature row unless it is
    // a sharp source-contour break (>= 50 deg) or a junction of more than two constraint segments.
    if (in.depth[i] > 0.0 && !in.wallNode[i] && !isContourKink(in, adj, i, q))
    {
      smooth[i] = 1;
    }
  }
  return smooth;
}

struct SideGradAccum
{
  Vec2 shallow{};
  double shallowW = 0.0;
  Vec2 deep{};
  double deepW = 0.0;
};

double cornerAngle(const Vec2 &e1, const Vec2 &e2)
{
  const double l1 = std::hypot(e1.x, e1.y);
  const double l2 = std::hypot(e2.x, e2.y);
  if (l1 <= 1e-12 || l2 <= 1e-12)
  {
    return 0.0;
  }
  return std::acos(std::clamp(dot2(e1, e2) / (l1 * l2), -1.0, 1.0));
}

struct SlopeAccumCtx
{
  const TinField *tin = nullptr;
  const Quantizer *q = nullptr;
  const std::vector<char> *smoothHalo = nullptr;
  std::vector<SideGradAccum> *acc = nullptr;
};

void accumCornerSlope(const SlopeAccumCtx &ctx, const int verts[3], const Vec2 &grad, int k)
{
  const int c = verts[k];
  if (c < 0 || static_cast<std::size_t>(c) >= ctx.smoothHalo->size() || (*ctx.smoothHalo)[c] == 0)
  {
    return;
  }
  const int v1 = verts[(k + 1) % 3];
  const int v2 = verts[(k + 2) % 3];
  const TinField &tin = *ctx.tin;
  const double zc = tin.depth[static_cast<std::size_t>(c)];
  const double zOther = 0.5 * (tin.depth[static_cast<std::size_t>(v1)] + tin.depth[static_cast<std::size_t>(v2)]) - zc;
  const Point &pc = tin.ct.mesh.vertices[static_cast<std::size_t>(c)];
  const double ang = cornerAngle(worldDelta(pc, tin.ct.mesh.vertices[static_cast<std::size_t>(v1)], *ctx.q),
                                 worldDelta(pc, tin.ct.mesh.vertices[static_cast<std::size_t>(v2)], *ctx.q));
  if (std::abs(zOther) <= 1e-9)
  {
    return;
  }
  SideGradAccum &slot = (*ctx.acc)[static_cast<std::size_t>(c)];
  Vec2 &dst = zOther < -1e-9 ? slot.shallow : slot.deep;
  double &dstW = zOther < -1e-9 ? slot.shallowW : slot.deepW;
  dst.x += ang * grad.x;
  dst.y += ang * grad.y;
  dstW += ang;
}

void accumFaceSlope(const SlopeAccumCtx &ctx, const Triangle &t, const Vec2 &grad)
{
  const int verts[3] = {t.a, t.b, t.c};
  for (int k = 0; k < 3; ++k)
  {
    accumCornerSlope(ctx, verts, grad, k);
  }
}

// Magnitude rule of the Fritsch-Carlson target: mode 0 (default) takes the steeper side; 1-4 are #232
// lab sensitivity alternatives (harmonic, shallow, arithmetic, geometric mean of the two side speeds).
double slopeMagnitude(double sm, double sp, int mode)
{
  switch (mode)
  {
  case 1:
    return 2.0 * sm * sp / (sm + sp);
  case 2:
    return std::min(sm, sp);
  case 3:
    return 0.5 * (sm + sp);
  case 4:
    return std::sqrt(sm * sp);
  default:
    return std::max(sm, sp);
  }
}

// Fritsch & Carlson (1980) monotone contour-normal slope target: combine the two bracketing-side
// gradients by direction, taking the mode-selected side magnitude (default: steeper side; the harmonic
// mean under-predicts a steep coastal side when the deep rung is far away or held out).
ContourSlopeTarget fritschCarlsonTarget(const SideGradAccum &s, int mode)
{
  if (s.shallowW <= 1e-12 || s.deepW <= 1e-12)
  {
    return {};
  }
  const Vec2 gs{s.shallow.x / s.shallowW, s.shallow.y / s.shallowW};
  const Vec2 gd{s.deep.x / s.deepW, s.deep.y / s.deepW};
  const double sm = std::hypot(gs.x, gs.y);
  const double sp = std::hypot(gd.x, gd.y);
  if (sm <= 1e-9 || sp <= 1e-9 || dot2(gs, gd) <= 0.0)
  {
    return {};
  }
  const double sFc = slopeMagnitude(sm, sp, mode);
  const Vec2 dir{gs.x / sm + gd.x / sp, gs.y / sm + gd.y / sp};
  const double dirLen = std::hypot(dir.x, dir.y);
  return dirLen > 1e-9 ? ContourSlopeTarget{true, sFc * dir.x / dirLen, sFc * dir.y / dirLen} : ContourSlopeTarget{};
}

std::vector<ContourSlopeTarget> buildSlopeTargets(const TinField &baseTin, const Quantizer &q,
                                                  const std::vector<char> &smoothHalo, int mode)
{
  const std::size_t n = smoothHalo.size();
  std::vector<SideGradAccum> acc(n);
  for (int f = 0; f < static_cast<int>(baseTin.ct.mesh.triangles.size()); ++f)
  {
    const Triangle &t = baseTin.ct.mesh.triangles[static_cast<std::size_t>(f)];
    if (baseTin.depth[static_cast<std::size_t>(t.a)] < 0.0 || baseTin.depth[static_cast<std::size_t>(t.b)] < 0.0 ||
        baseTin.depth[static_cast<std::size_t>(t.c)] < 0.0)
    {
      continue;
    }
    const FaceSlope fs = faceSlope(baseTin, f);
    const Vec2 grad{fs.dzdx * q.scaleX(), fs.dzdy * q.scaleY()};
    const SlopeAccumCtx ctx{&baseTin, &q, &smoothHalo, &acc};
    accumFaceSlope(ctx, t, grad);
  }
  std::vector<ContourSlopeTarget> out(n);
  for (std::size_t i = 0; i < n; ++i)
  {
    if (smoothHalo[i] != 0)
    {
      out[i] = fritschCarlsonTarget(acc[i], mode);
    }
  }
  return out;
}

std::vector<std::vector<int>> buildBaseRings(const Triangulation &mesh)
{
  std::vector<std::vector<int>> ring(mesh.vertices.size());
  for (const Triangle &t : mesh.triangles)
  {
    const int v[3] = {t.a, t.b, t.c};
    for (int k = 0; k < 3; ++k)
    {
      ring[static_cast<std::size_t>(v[k])].push_back(v[(k + 1) % 3]);
      ring[static_cast<std::size_t>(v[k])].push_back(v[(k + 2) % 3]);
    }
  }
  for (std::vector<int> &r : ring)
  {
    std::sort(r.begin(), r.end());
    r.erase(std::unique(r.begin(), r.end()), r.end());
  }
  return ring;
}

int bracketRungPair(const std::vector<double> &levels, double z)
{
  for (std::size_t k = 0; k + 1 < levels.size(); ++k)
  {
    if (z >= levels[k] - 1e-6 && z <= levels[k + 1] + 1e-6)
    {
      return static_cast<int>(k);
    }
  }
  return -1;
}

struct FlatPatchQuery
{
  const TinField *baseTin = nullptr;
  const Quantizer *q = nullptr;
  const std::vector<int> *ring = nullptr;
  int pin = -1;
  double widthM = 0.0;
  double gapM = 0.0;
};

double measureFlatPatch(const FlatPatchQuery &query)
{
  const TinField &baseTin = *query.baseTin;
  const int pin = query.pin;
  const Point &pp = baseTin.ct.mesh.vertices[static_cast<std::size_t>(pin)];
  const double zp = baseTin.depth[static_cast<std::size_t>(pin)];
  double minDist = std::numeric_limits<double>::infinity();
  double relief = 0.0;
  for (const int nb : *query.ring)
  {
    const Point &pn = baseTin.ct.mesh.vertices[static_cast<std::size_t>(nb)];
    const double d =
        strip_detail::worldLen(*query.q, static_cast<double>(pn.x - pp.x), static_cast<double>(pn.y - pp.y));
    if (d > 1e-6)
    {
      minDist = std::min(minDist, d);
      relief = std::max(relief,
                        std::abs(baseTin.depth[static_cast<std::size_t>(nb)] - zp) * query.widthM / (query.gapM * d));
    }
  }
  // Stricter than the #204 probe threshold 1.0: marginal patches near a shelf break keep the full
  // operator, while genuinely flat sounding plateaus still attenuate (measured #216 GR4 bend).
  return (std::isfinite(minDist) && relief < 0.6) ? minDist : 0.0;
}

struct StripWidthCtx
{
  const TinField *baseTin = nullptr;
  const Quantizer *q = nullptr;
  const std::vector<double> *levels = nullptr;
  std::vector<double> *width = nullptr;
};

void accumEdgeStripWidth(const StripWidthCtx &ctx, std::size_t u, std::size_t v)
{
  const TinField &baseTin = *ctx.baseTin;
  if (baseTin.depth[u] < 0.0 || baseTin.depth[v] < 0.0)
  {
    return;
  }
  const double dz = std::abs(baseTin.depth[u] - baseTin.depth[v]);
  if (dz <= 1e-6)
  {
    return;
  }
  const Point &pu = baseTin.ct.mesh.vertices[u];
  const Point &pv = baseTin.ct.mesh.vertices[v];
  const double d = strip_detail::worldLen(*ctx.q, static_cast<double>(pu.x - pv.x), static_cast<double>(pu.y - pv.y));
  const int rp = bracketRungPair(*ctx.levels, 0.5 * (baseTin.depth[u] + baseTin.depth[v]));
  const double gap =
      rp >= 0 ? ((*ctx.levels)[static_cast<std::size_t>(rp + 1)] - (*ctx.levels)[static_cast<std::size_t>(rp)]) : dz;
  const double wEst = d * (gap / dz);
  (*ctx.width)[u] = std::min((*ctx.width)[u], wEst);
  (*ctx.width)[v] = std::min((*ctx.width)[v], wEst);
}

std::vector<double> buildOrigStripWidths(const TinField &baseTin, const Quantizer &q, const std::vector<double> &levels)
{
  const std::size_t n = baseTin.ct.mesh.vertices.size();
  std::vector<double> width(n, std::numeric_limits<double>::infinity());
  const StripWidthCtx ctx{&baseTin, &q, &levels, &width};
  for (const Triangle &t : baseTin.ct.mesh.triangles)
  {
    accumEdgeStripWidth(ctx, static_cast<std::size_t>(t.a), static_cast<std::size_t>(t.b));
    accumEdgeStripWidth(ctx, static_cast<std::size_t>(t.b), static_cast<std::size_t>(t.c));
    accumEdgeStripWidth(ctx, static_cast<std::size_t>(t.c), static_cast<std::size_t>(t.a));
  }
  for (double &w : width)
  {
    if (!std::isfinite(w))
    {
      w = 0.0;
    }
  }
  return width;
}

struct SoundingRungs
{
  int shallow = -1;
  int deep = -1;
};

// Rung pair measuring the strip through `depth`: the rungs immediately below and above it, widened to
// the next rung out on both sides when the depth IS a rung (mirrors #204 tension_surface.cpp).
SoundingRungs soundingRungsAt(const std::vector<double> &levels, double depth)
{
  const int above = static_cast<int>(std::upper_bound(levels.begin(), levels.end(), depth) - levels.begin());
  if (above <= 0 || above >= static_cast<int>(levels.size()))
  {
    return {};
  }
  if (levels[static_cast<std::size_t>(above - 1)] == depth && above - 2 >= 0)
  {
    return SoundingRungs{above - 2, above};
  }
  return SoundingRungs{above - 1, above};
}

std::map<strip_detail::GridKey, int> baseNodeAt(const Triangulation &mesh)
{
  std::map<strip_detail::GridKey, int> nodeAt;
  for (std::size_t i = 0; i < mesh.vertices.size(); ++i)
  {
    nodeAt[{mesh.vertices[i].x, mesh.vertices[i].y}] = static_cast<int>(i);
  }
  return nodeAt;
}

struct FlatSoundingsCtx
{
  const TinField *baseTin = nullptr;
  const Quantizer *q = nullptr;
  const std::vector<double> *levels = nullptr;
  const LevelLines *ll = nullptr;
  const std::vector<std::vector<int>> *rings = nullptr;
  const std::map<strip_detail::GridKey, int> *nodeAt = nullptr;
};

struct FlatPinPrep
{
  int node = -1;
  double widthM = 0.0;
  double gapM = 0.0;
};

bool prepareFlatSounding(const FlatSoundingsCtx &ctx, const Sounding &snd, FlatPinPrep &prep)
{
  if (snd.role != SoundingRole::Cartographic)
  {
    return false;
  }
  const auto it = ctx.nodeAt->find({snd.pos.x, snd.pos.y});
  if (it == ctx.nodeAt->end())
  {
    return false;
  }
  const SoundingRungs rungs = soundingRungsAt(*ctx.levels, snd.depth);
  if (rungs.shallow < 0)
  {
    return false;
  }
  prep.node = it->second;
  prep.gapM =
      (*ctx.levels)[static_cast<std::size_t>(rungs.deep)] - (*ctx.levels)[static_cast<std::size_t>(rungs.shallow)];
  const Point &pinPos = ctx.baseTin->ct.mesh.vertices[static_cast<std::size_t>(prep.node)];
  prep.widthM = strip_detail::stripWidthM(*ctx.ll, rungs.shallow, rungs.deep, pinPos, *ctx.q);
  return prep.widthM > 0.0 && prep.gapM > 0.0;
}

void appendFlatSounding(const FlatSoundingsCtx &ctx, const Sounding &snd, std::vector<FlatSoundingPin> &out)
{
  FlatPinPrep prep;
  if (!prepareFlatSounding(ctx, snd, prep))
  {
    return;
  }
  const FlatPatchQuery query{ctx.baseTin, ctx.q,       &(*ctx.rings)[static_cast<std::size_t>(prep.node)],
                             prep.node,   prep.widthM, prep.gapM};
  const double radiusM = measureFlatPatch(query);
  if (radiusM > 0.0)
  {
    out.push_back(FlatSoundingPin{snd.pos.x, snd.pos.y, radiusM, prep.node});
  }
}

std::vector<FlatSoundingPin> buildFlatSoundings(const TinField &baseTin, const SparseChart &chart, const Quantizer &q,
                                                const std::vector<double> &levels, const LevelLines &ll)
{
  if (levels.size() < 2 || chart.soundings.empty())
  {
    return {};
  }
  const std::vector<std::vector<int>> rings = buildBaseRings(baseTin.ct.mesh);
  const std::map<strip_detail::GridKey, int> nodeAt = baseNodeAt(baseTin.ct.mesh);
  const FlatSoundingsCtx ctx{&baseTin, &q, &levels, &ll, &rings, &nodeAt};
  std::vector<FlatSoundingPin> out;
  for (const Sounding &snd : chart.soundings)
  {
    appendFlatSounding(ctx, snd, out);
  }
  return out;
}

// --- Step 1: O(1) Adaptive cascadic Schwarz ball B(seed) -----------------------------------------

bool isFreeBracketed(int v, int origN, const std::vector<NodeBracket> &brackets)
{
  const std::size_t idx = static_cast<std::size_t>(v);
  return v >= origN && idx < brackets.size() && brackets[idx].ok;
}

double seedBallRadiusM(const QpRelaxInputs &in, const LocalRelaxParams &params, int seed, const Point &centre)
{
  double radiusM = params.radiusM;
  if (in.chartCtx == nullptr || in.chartCtx->levelLines.levels.empty())
  {
    return radiusM;
  }
  const int pair = rungPairAt(in.chartCtx->levelLines, in.mesh->depth(seed));
  if (pair < 0)
  {
    return radiusM;
  }
  const double wStrip = strip_detail::stripWidthM(in.chartCtx->levelLines, pair, pair + 1, centre, *in.quant);
  const double hMed = in.chartCtx->medianEdgeM > 0.0 ? in.chartCtx->medianEdgeM : 100.0;
  if (wStrip > 0.0)
  {
    radiusM = std::clamp(0.3 * wStrip, kTensionFieldMinFactor * hMed, kTensionFieldMaxFactor * hMed);
  }
  return radiusM;
}

std::vector<int> gatherLayerCandidates(const LiveCdt &mesh, const std::vector<int> &frontier,
                                       const std::vector<int> &seen)
{
  std::vector<int> cand;
  for (const int u : frontier)
  {
    for (const int nb : mesh.ringVertices(u))
    {
      if (!std::binary_search(seen.begin(), seen.end(), nb))
      {
        cand.push_back(nb);
      }
    }
  }
  std::sort(cand.begin(), cand.end());
  cand.erase(std::unique(cand.begin(), cand.end()), cand.end());
  return cand;
}

struct BallWalk
{
  const QpRelaxInputs *in = nullptr;
  const Point *centre = nullptr;
  const LocalRelaxParams *params = nullptr;
  double radiusM = 0.0;
  int hop = 0;
};

bool ballAllowsVertex(const BallWalk &walk, int v)
{
  if (walk.hop < walk.params->kHops)
  {
    return true;
  }
  const Point &pn = walk.in->mesh->vertex(v);
  const double dist = strip_detail::worldLen(*walk.in->quant, static_cast<double>(pn.x - walk.centre->x),
                                             static_cast<double>(pn.y - walk.centre->y));
  return dist <= walk.radiusM;
}

std::vector<int> ballNextLayer(const BallWalk &walk, const std::vector<int> &cand)
{
  std::vector<int> nextAll;
  for (const int nb : cand)
  {
    if (ballAllowsVertex(walk, nb))
    {
      nextAll.push_back(nb);
    }
  }
  return nextAll;
}

void appendBallLayer(std::vector<int> &interior, std::vector<int> &frontier, const std::vector<int> &nextAll,
                     const QpRelaxInputs &in, int cap)
{
  std::vector<int> next;
  for (const int nb : nextAll)
  {
    if (isFreeBracketed(nb, in.originalNodeCount, *in.brackets))
    {
      next.push_back(nb);
    }
  }
  frontier.clear();
  for (const int v : next)
  {
    if (static_cast<int>(interior.size()) >= cap)
    {
      break;
    }
    interior.push_back(v);
    frontier.push_back(v);
  }
  // Originals and unbracketed free vertices still carry traversal so the ball spans constrained contours.
  for (const int v : nextAll)
  {
    if (!std::binary_search(next.begin(), next.end(), v))
    {
      frontier.push_back(v);
    }
  }
}

struct BallGrow
{
  const QpRelaxInputs *in = nullptr;
  const LocalRelaxParams *params = nullptr;
  const Point *centre = nullptr;
  double radiusM = 0.0;
  int cap = 0;
};

bool growBallHop(const BallGrow &grow, int hop, std::vector<int> &interior, std::vector<int> &frontier,
                 std::vector<int> &seen)
{
  const std::vector<int> cand = gatherLayerCandidates(*grow.in->mesh, frontier, seen);
  const BallWalk walk{grow.in, grow.centre, grow.params, grow.radiusM, hop};
  const std::vector<int> nextAll = ballNextLayer(walk, cand);
  if (nextAll.empty())
  {
    return false;
  }
  seen.insert(seen.end(), nextAll.begin(), nextAll.end());
  std::sort(seen.begin(), seen.end());
  appendBallLayer(interior, frontier, nextAll, *grow.in, grow.cap);
  return true;
}

std::vector<int> collectCascadicInterior(const QpRelaxInputs &in, int seed, const LocalRelaxParams &params,
                                         LocalRelaxStats &stats)
{
  if (seed < in.originalNodeCount || seed >= in.mesh->vertexCount())
  {
    return {};
  }
  if (!isFreeBracketed(seed, in.originalNodeCount, *in.brackets))
  {
    ++stats.noBracket;
    return {};
  }
  const int cap = std::max(1, params.maxFreeNodes);
  const Point centre = in.mesh->vertex(seed);
  const double radiusM = seedBallRadiusM(in, params, seed, centre);
  const BallGrow grow{&in, &params, &centre, radiusM, cap};
  std::vector<int> interior{seed};
  std::vector<int> frontier{seed};
  std::vector<int> seen{seed}; // sorted visited vertices (traversal passes through originals too)
  for (int hop = 0; static_cast<int>(interior.size()) < cap && !frontier.empty(); ++hop)
  {
    if (!growBallHop(grow, hop, interior, frontier, seen))
    {
      break;
    }
  }
  std::sort(interior.begin(), interior.end());
  return interior;
}

std::vector<int> collectHalo1(const LiveCdt &mesh, const std::vector<int> &interior)
{
  std::vector<int> halo;
  for (const int v : interior)
  {
    for (const int nb : mesh.ringVertices(v))
    {
      if (!containsSorted(interior, nb))
      {
        halo.push_back(nb);
      }
    }
  }
  std::sort(halo.begin(), halo.end());
  halo.erase(std::unique(halo.begin(), halo.end()), halo.end());
  return halo;
}

bool isSmoothHaloVertex(int v, int origN, const LocalRelaxChartContext *ctx)
{
  if (v >= origN)
  {
    return true;
  }
  if (ctx == nullptr || v < 0 || static_cast<std::size_t>(v) >= ctx->smoothHaloOriginal.size())
  {
    return false;
  }
  return ctx->smoothHaloOriginal[static_cast<std::size_t>(v)] != 0;
}

// --- Step 2: O(1) Local submesh & symmetric non-negative cotangent stiffness L -------------------

struct LocalEdge
{
  int a = -1; // local vertex index in localVerts
  int b = -1; // local vertex index in localVerts
  double w = 0.0;
};

struct CotanRow
{
  int vGlobal = -1;
  int vLocal = -1;
  int uSlot = -1; // slot in I, or -1 if halo vertex
  double wsum = 0.0;
  double alpha = 0.0;
  std::vector<std::pair<int, double>> ring;         // (localIdx, w)
  std::vector<std::pair<int, double>> unknownTerms; // (uSlot, L_{v, u})
};

struct LocalSubmesh
{
  std::vector<int> localVerts; // sorted global vertex ids in V_loc = I u Gamma_1 u Gamma_2
  std::vector<double> mass;    // per localVerts index
  std::vector<LocalEdge> edges;
  double medianArea = 1.0;
};

bool faceWaterValid(const LiveCdt &mesh, const Triangle &t)
{
  return mesh.edgeBlendsThrough(t.a, t.b) && mesh.edgeBlendsThrough(t.b, t.c) && mesh.edgeBlendsThrough(t.c, t.a);
}

void mergeHalfEdges(std::vector<std::pair<EdgeKey, double>> &raw, std::vector<LocalEdge> &out)
{
  std::sort(raw.begin(), raw.end(),
            [](const auto &a, const auto &b) { return a.first != b.first ? a.first < b.first : a.second < b.second; });
  for (std::size_t i = 0; i < raw.size();)
  {
    const EdgeKey key = raw[i].first;
    double sum = 0.0;
    int faces = 0;
    while (i < raw.size() && raw[i].first == key)
    {
      sum += raw[i].second;
      ++faces;
      ++i;
    }
    // Bobenko & Springborn (2007): clamp negative cotangents ONLY on one-sided boundary/wall edges;
    // two-sided interior edges keep exact cotangent sum for exact linear precision on constrained contours.
    const double w = faces == 1 ? std::max(sum, 0.0) : sum;
    if (std::abs(w) > 1e-15)
    {
      out.push_back(LocalEdge{key.first, key.second, w});
    }
  }
}

struct SubmeshBuild
{
  const LiveCdt *mesh = nullptr;
  const Quantizer *q = nullptr;
  const std::vector<int> *localVerts = nullptr;
  std::vector<double> *mass = nullptr;
  std::vector<std::pair<EdgeKey, double>> *rawEdges = nullptr;
  std::vector<double> *areas = nullptr;
};

std::array<double, 3> triangleHalfCots(const Vec2 &ab, const Vec2 &ac, const Vec2 &bc, double area2)
{
  const double cotA = 0.5 * dot2(ab, ac) / area2;
  const double cotB = 0.5 * dot2(Vec2{-ab.x, -ab.y}, bc) / area2;
  const double cotC = 0.5 * dot2(Vec2{-ac.x, -ac.y}, Vec2{-bc.x, -bc.y}) / area2;
  return {cotA, cotB, cotC};
}

void addTriToSubmesh(const SubmeshBuild &ctx, const Triangle &t)
{
  const Point &pa = ctx.mesh->vertex(t.a);
  const Point &pb = ctx.mesh->vertex(t.b);
  const Point &pc = ctx.mesh->vertex(t.c);
  const Vec2 ab = worldDelta(pa, pb, *ctx.q);
  const Vec2 ac = worldDelta(pa, pc, *ctx.q);
  const Vec2 bc = worldDelta(pb, pc, *ctx.q);
  const double area2 = std::abs(cross2(ab, ac));
  if (area2 <= 1e-18)
  {
    return;
  }
  const int la = findSorted(*ctx.localVerts, t.a);
  const int lb = findSorted(*ctx.localVerts, t.b);
  const int lc = findSorted(*ctx.localVerts, t.c);
  const double area = 0.5 * area2;
  ctx.areas->push_back(area);
  (*ctx.mass)[static_cast<std::size_t>(la)] += area / 3.0;
  (*ctx.mass)[static_cast<std::size_t>(lb)] += area / 3.0;
  (*ctx.mass)[static_cast<std::size_t>(lc)] += area / 3.0;
  const std::array<double, 3> cot = triangleHalfCots(ab, ac, bc, area2);
  ctx.rawEdges->push_back({std::minmax(lb, lc), cot[0]});
  ctx.rawEdges->push_back({std::minmax(la, lc), cot[1]});
  ctx.rawEdges->push_back({std::minmax(la, lb), cot[2]});
}

std::vector<int> collectRowFaces(const LiveCdt &mesh, const std::vector<int> &rowVerts)
{
  std::vector<int> faceIds;
  faceIds.reserve(rowVerts.size() * 6);
  for (const int u : rowVerts)
  {
    const std::vector<int> inc = mesh.incidentFaces(u);
    faceIds.insert(faceIds.end(), inc.begin(), inc.end());
  }
  std::sort(faceIds.begin(), faceIds.end());
  faceIds.erase(std::unique(faceIds.begin(), faceIds.end()), faceIds.end());
  return faceIds;
}

void appendWaterFaces(const LiveCdt &mesh, const std::vector<int> &faceIds, std::vector<Triangle> &validTris,
                      std::vector<int> &localVerts)
{
  for (const int f : faceIds)
  {
    const Triangle t = mesh.face(f);
    if (!faceWaterValid(mesh, t))
    {
      continue;
    }
    validTris.push_back(t);
    localVerts.push_back(t.a);
    localVerts.push_back(t.b);
    localVerts.push_back(t.c);
  }
  std::sort(localVerts.begin(), localVerts.end());
  localVerts.erase(std::unique(localVerts.begin(), localVerts.end()), localVerts.end());
}

void finalizeSubmesh(const LiveCdt &mesh, const Quantizer &q, const std::vector<Triangle> &validTris, LocalSubmesh &sub)
{
  sub.mass.assign(sub.localVerts.size(), 0.0);
  std::vector<std::pair<EdgeKey, double>> rawEdges;
  rawEdges.reserve(validTris.size() * 3);
  std::vector<double> areas;
  areas.reserve(validTris.size());
  const SubmeshBuild ctx{&mesh, &q, &sub.localVerts, &sub.mass, &rawEdges, &areas};
  for (const Triangle &t : validTris)
  {
    addTriToSubmesh(ctx, t);
  }
  mergeHalfEdges(rawEdges, sub.edges);
  if (!areas.empty())
  {
    std::sort(areas.begin(), areas.end());
    sub.medianArea = std::max(areas[areas.size() / 2], 1e-9);
  }
}

LocalSubmesh assembleLocalSubmesh(const LiveCdt &mesh, const Quantizer &q, const std::vector<int> &rowVerts)
{
  const std::vector<int> faceIds = collectRowFaces(mesh, rowVerts);
  LocalSubmesh sub;
  std::vector<Triangle> validTris;
  validTris.reserve(faceIds.size());
  sub.localVerts.reserve(faceIds.size());
  appendWaterFaces(mesh, faceIds, validTris, sub.localVerts);
  finalizeSubmesh(mesh, q, validTris, sub);
  return sub;
}

bool cotanRowLinearPrecise(const LiveCdt &mesh, const Quantizer &q, const std::vector<int> &localVerts,
                           const CotanRow &row)
{
  const Point &c = mesh.vertex(row.vGlobal);
  double mx = 0.0;
  double my = 0.0;
  double maxLen = 0.0;
  for (const auto &nb : row.ring)
  {
    const Vec2 d = worldDelta(c, mesh.vertex(localVerts[static_cast<std::size_t>(nb.first)]), q);
    mx += nb.second * d.x;
    my += nb.second * d.y;
    maxLen = std::max(maxLen, std::hypot(d.x, d.y));
  }
  return row.wsum > 0.0 && std::max(std::abs(mx), std::abs(my)) <= 1e-8 * row.wsum * std::max(maxLen, 1.0);
}

// --- Step 3: Spatially varying tension length L_t(v) + flat-sounding attenuation -----------------

double fallbackBaseLt(const LocalRelaxChartContext *ctx, const LocalRelaxParams &params)
{
  const double hMed = (ctx != nullptr && ctx->medianEdgeM > 0.0) ? ctx->medianEdgeM : 100.0;
  return kDefaultTensionScale * hMed;
}

double averagedNeighbourBaseLt(const LiveCdt &mesh, int v, const LocalRelaxParams &params,
                               const LocalRelaxChartContext *ctx)
{
  double sum = 0.0;
  int count = 0;
  for (const int nb : mesh.ringVertices(v))
  {
    const std::size_t nIdx = static_cast<std::size_t>(nb);
    if (nIdx < ctx->cachedBaseLt.size() && ctx->cachedBaseLt[nIdx] > 0.0)
    {
      sum += ctx->cachedBaseLt[nIdx];
      ++count;
    }
    else if (nIdx < ctx->origStripWidthM.size() && ctx->origStripWidthM[nIdx] > 0.0)
    {
      sum += params.tensionFieldC * ctx->origStripWidthM[nIdx];
      ++count;
    }
  }
  return count > 0 ? (sum / static_cast<double>(count)) : -1.0;
}

double computeBaseLt(const LiveCdt &mesh, int v, const LocalRelaxParams &params, LocalRelaxChartContext *ctx)
{
  const double fallback = fallbackBaseLt(ctx, params);
  if (ctx == nullptr)
  {
    return fallback;
  }
  const std::size_t idx = static_cast<std::size_t>(v);
  if (idx < ctx->origStripWidthM.size())
  {
    const double w = ctx->origStripWidthM[idx];
    return w > 0.0 ? params.tensionFieldC * w : fallback;
  }
  const double avg = averagedNeighbourBaseLt(mesh, v, params, ctx);
  return avg > 0.0 ? avg : fallback;
}

double flatSoundingAtten(const Quantizer &q, const Point &pv, const LocalRelaxChartContext *ctx)
{
  if (ctx == nullptr || ctx->flatSoundings.empty())
  {
    return 1.0;
  }
  double atten = 1.0;
  for (const FlatSoundingPin &pin : ctx->flatSoundings)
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

struct LtLookup
{
  const LiveCdt *mesh = nullptr;
  const Quantizer *q = nullptr;
  const LocalRelaxParams *params = nullptr;
  LocalRelaxChartContext *ctx = nullptr;
};

void ensureLtCache(LtLookup &lookup, std::size_t idx)
{
  if (lookup.ctx == nullptr || idx < lookup.ctx->cachedLt.size())
  {
    return;
  }
  const std::size_t n = static_cast<std::size_t>(lookup.mesh->vertexCount());
  lookup.ctx->cachedBaseLt.resize(n, -1.0);
  lookup.ctx->cachedLt.resize(n, -1.0);
}

double vertexLtCached(LtLookup &lookup, int v, double hLocal)
{
  const double baseFloor = kTensionFieldMinFactor * hLocal;
  const double baseCap = kTensionFieldMaxFactor * hLocal;
  if (lookup.ctx == nullptr)
  {
    return std::clamp(kDefaultTensionScale * hLocal, baseFloor, baseCap);
  }
  const std::size_t idx = static_cast<std::size_t>(v);
  ensureLtCache(lookup, idx);
  if (lookup.ctx->cachedBaseLt[idx] < 0.0)
  {
    lookup.ctx->cachedBaseLt[idx] = computeBaseLt(*lookup.mesh, v, *lookup.params, lookup.ctx);
    lookup.ctx->cachedLt[idx] = flatSoundingAtten(*lookup.q, lookup.mesh->vertex(v), lookup.ctx);
  }
  const double baseLt = std::clamp(lookup.ctx->cachedBaseLt[idx], baseFloor, baseCap);
  return baseLt * lookup.ctx->cachedLt[idx];
}

// --- Step 4 & 5: Variational QP assembly & PDAS + Jacobi-PCG solver ------------------------------

struct QpProblem
{
  const QpRelaxInputs *in = nullptr;
  const LocalRelaxParams *params = nullptr;
  LocalRelaxStats *stats = nullptr;
  std::vector<int> interior;   // global vertex ids in I (sorted)
  std::vector<int> localVerts; // global vertex ids in V_loc (sorted)
  std::vector<int> intToLocal; // slot i in I -> index in localVerts
  std::vector<int> localToInt; // index in localVerts -> slot in I, or -1
  std::vector<double> zLoc;    // depths indexed by localVerts (size ~250, O(1)!)
  std::vector<CotanRow> rows;
  std::vector<double> slopeDiag;
  std::vector<double> slopeRhs;
  std::vector<double> diag;
  std::vector<char> active; // 0 = F, 1 = A_-, 2 = A_+
  int unknowns = 0;
};

using LocalAdj = std::vector<std::vector<std::pair<int, double>>>;

LocalAdj buildLocalAdjacency(const std::vector<LocalEdge> &edges, std::size_t nLoc)
{
  LocalAdj adj(nLoc);
  for (const LocalEdge &e : edges)
  {
    adj[static_cast<std::size_t>(e.a)].push_back({e.b, e.w});
    adj[static_cast<std::size_t>(e.b)].push_back({e.a, e.w});
  }
  return adj;
}

struct RowBuilder
{
  const QpProblem *p = nullptr;
  const LocalSubmesh *sub = nullptr;
  const LocalAdj *adj = nullptr;
};

void attachUnknownTerms(QpProblem &p, CotanRow &row)
{
  if (row.uSlot >= 0)
  {
    row.unknownTerms.push_back({row.uSlot, row.wsum});
  }
  for (const auto &nb : row.ring)
  {
    const int s = p.localToInt[static_cast<std::size_t>(nb.first)];
    if (s >= 0)
    {
      row.unknownTerms.push_back({s, -nb.second});
    }
  }
}

bool makeCotanRow(const RowBuilder &rb, int u, double minMass, CotanRow &row)
{
  const QpProblem &p = *rb.p;
  const LocalSubmesh &sub = *rb.sub;
  const int lu = findSorted(sub.localVerts, u);
  if (lu < 0 || (*rb.adj)[static_cast<std::size_t>(lu)].empty())
  {
    return false;
  }
  row.vGlobal = u;
  row.vLocal = lu;
  row.uSlot = p.localToInt[static_cast<std::size_t>(lu)];
  row.ring = (*rb.adj)[static_cast<std::size_t>(lu)];
  for (const auto &nb : row.ring)
  {
    row.wsum += nb.second;
  }
  if (row.uSlot < 0 && !cotanRowLinearPrecise(*p.in->mesh, *p.in->quant, sub.localVerts, row))
  {
    return false;
  }
  const double m = std::max(sub.mass[static_cast<std::size_t>(lu)], minMass);
  const double hLocal = std::max(std::sqrt(sub.medianArea * 2.309401076758503), 1.0);
  LtLookup lookup{p.in->mesh, p.in->quant, p.params, p.in->chartCtx};
  const double lt = vertexLtCached(lookup, u, hLocal);
  row.alpha = (lt * lt) / m;
  return true;
}

void buildCotanRows(QpProblem &p, const LocalSubmesh &sub, const std::vector<int> &rowVerts)
{
  const LocalAdj adj = buildLocalAdjacency(sub.edges, sub.localVerts.size());
  const double minMass = kMinAreaRatio * sub.medianArea;
  const RowBuilder rb{&p, &sub, &adj};
  p.rows.reserve(rowVerts.size());
  for (const int u : rowVerts)
  {
    CotanRow row;
    if (!makeCotanRow(rb, u, minMass, row))
    {
      continue;
    }
    attachUnknownTerms(p, row);
    p.rows.push_back(std::move(row));
  }
}

// One contour-to-free edge of the QP slope penalty, for the #227 corridor cap on its target.
struct SlopeEdge
{
  const QpProblem *p = nullptr;
  int cGlobal = -1;  // contour endpoint, global index
  int cLocal = -1;   // contour endpoint, local index
  int jLocal = -1;   // free neighbour, local index (zLoc is indexed by local index)
  double d2 = 0.0;   // squared world length of the offset to the neighbour
  double proj = 0.0; // target depth change toward the neighbour, uncapped
};

// #227: the target plane's depth change toward the neighbour is capped by the fed strip's corridor
// (3x its secant x the offset length, which is at least the cross-strip component). sl > 0 = the
// neighbour is on the deep side by the CURRENT local depths; the wrong-way direction clamps to zero.
// A missing secant on the fed side (a ladder end) falls back to the other side.
double cappedProjection(const SlopeEdge &s)
{
  const LocalRelaxChartContext &ctx = *s.p->in->chartCtx;
  const double kNone = std::numeric_limits<double>::infinity();
  if (!s.p->params->slopeCorridorCap || static_cast<std::size_t>(s.cGlobal) >= ctx.slopeCap.size() || s.d2 <= 1e-12)
  {
    return s.proj;
  }
  const std::array<double, 2> &cap = ctx.slopeCap[static_cast<std::size_t>(s.cGlobal)];
  const double sl = s.p->zLoc[static_cast<std::size_t>(s.jLocal)] - s.p->zLoc[static_cast<std::size_t>(s.cLocal)];
  const std::size_t side = sl > 0.0 ? 1 : 0;
  const double secant = cap[side] == kNone ? cap[side == 0 ? 1 : 0] : cap[side];
  const double bound = secant * std::sqrt(s.d2);
  return sl > 0.0 ? std::clamp(s.proj, 0.0, bound) : std::clamp(s.proj, -bound, 0.0);
}

// Endpoints of a QP edge from a contour vertex c to a free interior neighbour j (local and global
// indices; jSlot is the interior slot of j). ok is false for any other edge.
struct SlopeEdgeEnds
{
  int cGlobal = -1;
  int cLocal = -1;
  int jGlobal = -1;
  int jSlot = -1;
  bool ok = false;
};

SlopeEdgeEnds slopeEdgeEnds(const QpProblem &p, const LocalSubmesh &sub, const LocalEdge &e)
{
  const int sa = p.localToInt[static_cast<std::size_t>(e.a)];
  const int sb = p.localToInt[static_cast<std::size_t>(e.b)];
  const int cLocal = (sa < 0 && sb >= 0) ? e.a : ((sb < 0 && sa >= 0) ? e.b : -1);
  const int ga = sub.localVerts[static_cast<std::size_t>(e.a)];
  const int gb = sub.localVerts[static_cast<std::size_t>(e.b)];
  SlopeEdgeEnds out;
  out.cLocal = cLocal;
  out.cGlobal = cLocal == e.a ? ga : gb;
  out.jGlobal = cLocal == e.a ? gb : ga;
  out.jSlot = cLocal == e.a ? sb : sa;
  out.ok = cLocal >= 0 && out.cGlobal >= 0 && out.cGlobal < p.in->originalNodeCount;
  return out;
}

bool addSlopeEdgePenalty(QpProblem &p, const LocalSubmesh &sub, const ContourSlopeTarget &tg, const LocalEdge &e,
                         double hLoc)
{
  const SlopeEdgeEnds ends = slopeEdgeEnds(p, sub, e);
  if (!ends.ok || !(e.w > 0.0))
  {
    return false;
  }
  const Vec2 d = worldDelta(p.in->mesh->vertex(ends.cGlobal), p.in->mesh->vertex(ends.jGlobal), *p.in->quant);
  LtLookup lookup{p.in->mesh, p.in->quant, p.params, p.in->chartCtx};
  const double ltC = vertexLtCached(lookup, ends.cGlobal, hLoc);
  const double d2 = std::max(d.x * d.x + d.y * d.y, 1e-12);
  const double gamma = p.params->slopeWeight * e.w * (ltC * ltC) / d2;
  const SlopeEdge edge{&p, ends.cGlobal, ends.cLocal, ends.cLocal == e.a ? e.b : e.a, d2, tg.gx * d.x + tg.gy * d.y};
  p.slopeDiag[static_cast<std::size_t>(ends.jSlot)] += gamma;
  p.slopeRhs[static_cast<std::size_t>(ends.jSlot)] +=
      gamma * (p.zLoc[static_cast<std::size_t>(ends.cLocal)] + cappedProjection(edge));
  return true;
}

int contourEndpointLocal(const QpProblem &p, const LocalEdge &e)
{
  const int sa = p.localToInt[static_cast<std::size_t>(e.a)];
  const int sb = p.localToInt[static_cast<std::size_t>(e.b)];
  if (sa < 0 && sb >= 0)
  {
    return e.a;
  }
  return (sb < 0 && sa >= 0) ? e.b : -1;
}

void buildSlopePenalties(QpProblem &p, const LocalSubmesh &sub)
{
  p.slopeDiag.assign(static_cast<std::size_t>(p.unknowns), 0.0);
  p.slopeRhs.assign(static_cast<std::size_t>(p.unknowns), 0.0);
  if (!(p.params->slopeWeight > 0.0) || p.in->chartCtx == nullptr || p.in->chartCtx->slopeTarget.empty())
  {
    return;
  }
  const auto &targets = p.in->chartCtx->slopeTarget;
  const double hLoc = std::max(std::sqrt(sub.medianArea * 2.309401076758503), 1.0);
  for (const LocalEdge &e : sub.edges)
  {
    const int cLocal = contourEndpointLocal(p, e);
    if (cLocal < 0)
    {
      continue;
    }
    const int cGlobal = sub.localVerts[static_cast<std::size_t>(cLocal)];
    if (cGlobal < 0 || cGlobal >= p.in->originalNodeCount || static_cast<std::size_t>(cGlobal) >= targets.size() ||
        !targets[static_cast<std::size_t>(cGlobal)].valid)
    {
      continue;
    }
    addSlopeEdgePenalty(p, sub, targets[static_cast<std::size_t>(cGlobal)], e, hLoc);
  }
}

void buildQpDiag(QpProblem &p)
{
  p.diag.assign(static_cast<std::size_t>(p.unknowns), 0.0);
  for (const CotanRow &row : p.rows)
  {
    for (const auto &term : row.unknownTerms)
    {
      p.diag[static_cast<std::size_t>(term.first)] += row.alpha * term.second * term.second;
    }
    if (row.uSlot >= 0)
    {
      p.diag[static_cast<std::size_t>(row.uSlot)] += row.wsum;
    }
  }
  for (int i = 0; i < p.unknowns; ++i)
  {
    const std::size_t idx = static_cast<std::size_t>(i);
    p.diag[idx] += p.slopeDiag[idx];
    p.diag[idx] = p.diag[idx] > 1e-18 ? p.diag[idx] : 1.0;
  }
  p.active.assign(static_cast<std::size_t>(p.unknowns), 0);
}

void evalRowResiduals(const QpProblem &p, std::vector<double> &rowRes)
{
  rowRes.resize(p.rows.size());
  for (std::size_t k = 0; k < p.rows.size(); ++k)
  {
    const CotanRow &row = p.rows[k];
    double acc = row.wsum * p.zLoc[static_cast<std::size_t>(row.vLocal)];
    for (const auto &nb : row.ring)
    {
      acc -= nb.second * p.zLoc[static_cast<std::size_t>(nb.first)];
    }
    rowRes[k] = acc;
  }
}

void assembleRowGradient(const QpProblem &p, const std::vector<double> &rowRes, std::vector<double> &g)
{
  g.assign(static_cast<std::size_t>(p.unknowns), 0.0);
  for (std::size_t k = 0; k < p.rows.size(); ++k)
  {
    const CotanRow &row = p.rows[k];
    const double scaled = row.alpha * rowRes[k];
    for (const auto &term : row.unknownTerms)
    {
      g[static_cast<std::size_t>(term.first)] += scaled * term.second;
    }
    if (row.uSlot >= 0)
    {
      g[static_cast<std::size_t>(row.uSlot)] += rowRes[k];
    }
  }
}

void addSlopeGradient(const QpProblem &p, std::vector<double> &g)
{
  for (int i = 0; i < p.unknowns; ++i)
  {
    const std::size_t idx = static_cast<std::size_t>(i);
    g[idx] += p.slopeDiag[idx] * p.zLoc[static_cast<std::size_t>(p.intToLocal[idx])] - p.slopeRhs[idx];
  }
}

void computeGradient(const QpProblem &p, std::vector<double> &g, std::vector<double> &rowRes)
{
  evalRowResiduals(p, rowRes);
  assembleRowGradient(p, rowRes, g);
  addSlopeGradient(p, g);
}

void applyRowsToScratch(const QpProblem &p, const std::vector<double> &v, std::vector<double> &rowScratch)
{
  rowScratch.assign(p.rows.size(), 0.0);
  for (std::size_t k = 0; k < p.rows.size(); ++k)
  {
    double acc = 0.0;
    for (const auto &term : p.rows[k].unknownTerms)
    {
      acc += term.second * v[static_cast<std::size_t>(term.first)];
    }
    rowScratch[k] = acc;
  }
}

void scatterQFromScratch(const QpProblem &p, const std::vector<double> &rowScratch, std::vector<double> &out)
{
  out.assign(static_cast<std::size_t>(p.unknowns), 0.0);
  for (std::size_t k = 0; k < p.rows.size(); ++k)
  {
    const CotanRow &row = p.rows[k];
    const double scaled = row.alpha * rowScratch[k];
    for (const auto &term : row.unknownTerms)
    {
      out[static_cast<std::size_t>(term.first)] += scaled * term.second;
    }
    if (row.uSlot >= 0)
    {
      out[static_cast<std::size_t>(row.uSlot)] += rowScratch[k];
    }
  }
}

void addSlopeQ(const QpProblem &p, const std::vector<double> &v, std::vector<double> &out)
{
  for (int i = 0; i < p.unknowns; ++i)
  {
    const std::size_t idx = static_cast<std::size_t>(i);
    out[idx] += p.slopeDiag[idx] * v[idx];
  }
}

void applyQ(const QpProblem &p, const std::vector<double> &v, std::vector<double> &out, std::vector<double> &rowScratch)
{
  applyRowsToScratch(p, v, rowScratch);
  scatterQFromScratch(p, rowScratch, out);
  addSlopeQ(p, v, out);
}

double dotVec(const std::vector<double> &a, const std::vector<double> &b)
{
  double s = 0.0;
  for (std::size_t i = 0; i < a.size(); ++i)
  {
    s += a[i] * b[i];
  }
  return s;
}

struct FreeCgState
{
  std::vector<double> r;
  std::vector<double> pre;
  std::vector<double> dir;
  std::vector<double> ap;
  std::vector<double> scratch;
  double rz = 0.0;
};

void preconditionFree(const QpProblem &p, const std::vector<double> &r, std::vector<double> &pre)
{
  const std::size_t n = static_cast<std::size_t>(p.unknowns);
  pre.resize(n);
  for (std::size_t i = 0; i < n; ++i)
  {
    pre[i] = p.active[i] == 0 ? r[i] / p.diag[i] : 0.0;
  }
}

bool advanceCgState(FreeCgState &st, double alpha, double rhsNorm, std::vector<double> &delta)
{
  const std::size_t n = delta.size();
  for (std::size_t i = 0; i < n; ++i)
  {
    delta[i] += alpha * st.dir[i];
    st.r[i] -= alpha * st.ap[i];
  }
  return std::sqrt(dotVec(st.r, st.r)) <= kCgRelTol * rhsNorm;
}

void nextCgDirection(const QpProblem &p, FreeCgState &st)
{
  preconditionFree(p, st.r, st.pre);
  const double rzNew = dotVec(st.r, st.pre);
  const double beta = st.rz > 0.0 ? rzNew / st.rz : 0.0;
  st.rz = rzNew;
  for (std::size_t i = 0; i < st.dir.size(); ++i)
  {
    st.dir[i] = st.pre[i] + beta * st.dir[i];
  }
}

int freeCgStep(const QpProblem &p, FreeCgState &st, double rhsNorm, std::vector<double> &delta)
{
  const std::size_t n = static_cast<std::size_t>(p.unknowns);
  applyQ(p, st.dir, st.ap, st.scratch);
  for (std::size_t i = 0; i < n; ++i)
  {
    st.ap[i] = p.active[i] == 0 ? st.ap[i] : 0.0;
  }
  const double denom = dotVec(st.dir, st.ap);
  if (!(denom > 0.0))
  {
    return -1;
  }
  if (advanceCgState(st, st.rz / denom, rhsNorm, delta))
  {
    return 1;
  }
  nextCgDirection(p, st);
  return 0;
}

int solvePcgFree(const QpProblem &p, const std::vector<double> &rhs, int maxIters, std::vector<double> &delta)
{
  const std::size_t n = static_cast<std::size_t>(p.unknowns);
  delta.assign(n, 0.0);
  const double rhsNorm = std::sqrt(dotVec(rhs, rhs));
  if (maxIters <= 0 || !(rhsNorm > 1e-15))
  {
    return 0;
  }
  FreeCgState st;
  st.r = rhs;
  preconditionFree(p, st.r, st.pre);
  st.dir = st.pre;
  st.ap.assign(n, 0.0);
  st.rz = dotVec(st.r, st.pre);
  for (int it = 0; it < maxIters; ++it)
  {
    const int rc = freeCgStep(p, st, rhsNorm, delta);
    if (rc > 0)
    {
      return it + 1;
    }
    if (rc < 0)
    {
      return it;
    }
  }
  return maxIters;
}

bool updatePdasActiveSets(QpProblem &p, const std::vector<double> &lambda)
{
  bool changed = false;
  for (int i = 0; i < p.unknowns; ++i)
  {
    const std::size_t idx = static_cast<std::size_t>(i);
    const int v = p.interior[idx];
    const int lv = p.intToLocal[idx];
    const NodeBracket &b = (*p.in->brackets)[static_cast<std::size_t>(v)];
    const double cand = p.zLoc[static_cast<std::size_t>(lv)] - lambda[idx] / p.diag[idx];
    const char nextState = cand < b.lo ? 1 : (cand > b.hi ? 2 : 0);
    if (nextState != p.active[idx])
    {
      p.active[idx] = nextState;
      changed = true;
    }
    if (nextState == 1)
    {
      p.zLoc[static_cast<std::size_t>(lv)] = b.lo;
    }
    else if (nextState == 2)
    {
      p.zLoc[static_cast<std::size_t>(lv)] = b.hi;
    }
  }
  return changed;
}

void safetyClampAndCount(QpProblem &p)
{
  for (int i = 0; i < p.unknowns; ++i)
  {
    const std::size_t idx = static_cast<std::size_t>(i);
    const NodeBracket &b = (*p.in->brackets)[static_cast<std::size_t>(p.interior[idx])];
    double &zv = p.zLoc[static_cast<std::size_t>(p.intToLocal[idx])];
    if (zv < b.lo)
    {
      zv = b.lo;
      p.active[idx] = 1;
    }
    else if (zv > b.hi)
    {
      zv = b.hi;
      p.active[idx] = 2;
    }
    if (p.active[idx] != 0)
    {
      ++p.stats->clamped;
      ++(p.active[idx] == 1 ? p.stats->clampedLo : p.stats->clampedHi);
    }
  }
}

void writeQpBack(QpProblem &p, std::vector<double> &lambda, std::vector<double> &rowRes)
{
  safetyClampAndCount(p);
  computeGradient(p, lambda, rowRes);
  double worstKkt = 0.0;
  for (int i = 0; i < p.unknowns; ++i)
  {
    const std::size_t idx = static_cast<std::size_t>(i);
    const double viol = p.active[idx] == 0
                            ? std::abs(lambda[idx])
                            : (p.active[idx] == 1 ? std::max(0.0, -lambda[idx]) : std::max(0.0, lambda[idx]));
    worstKkt = std::max(worstKkt, viol);
  }
  p.stats->maxKktViolation = std::max(p.stats->maxKktViolation, worstKkt);
  for (int i = 0; i < p.unknowns; ++i)
  {
    const int v = p.interior[static_cast<std::size_t>(i)];
    ++p.stats->relaxedNodes;
    const double before = p.in->mesh->depth(v);
    const double settled = p.zLoc[static_cast<std::size_t>(p.intToLocal[static_cast<std::size_t>(i)])];
    if (settled == before || !p.in->mesh->setDepth(v, settled))
    {
      continue;
    }
    ++p.stats->written;
    p.stats->maxShiftM = std::max(p.stats->maxShiftM, std::abs(settled - before));
  }
}

void prepareFreeRhs(const QpProblem &p, const std::vector<double> &g, std::vector<double> &rhs)
{
  for (int i = 0; i < p.unknowns; ++i)
  {
    const std::size_t idx = static_cast<std::size_t>(i);
    rhs[idx] = p.active[idx] == 0 ? -g[idx] : 0.0;
  }
}

void applyFreeDelta(QpProblem &p, const std::vector<double> &delta)
{
  for (int i = 0; i < p.unknowns; ++i)
  {
    const std::size_t idx = static_cast<std::size_t>(i);
    if (p.active[idx] == 0)
    {
      p.zLoc[static_cast<std::size_t>(p.intToLocal[idx])] += delta[idx];
    }
  }
}

struct PdasScratch
{
  std::vector<double> g;
  std::vector<double> rowRes;
  std::vector<double> rhs;
  std::vector<double> delta;
};

bool pdasIteration(QpProblem &p, int maxCg, PdasScratch &s)
{
  ++p.stats->pdasIters;
  computeGradient(p, s.g, s.rowRes);
  prepareFreeRhs(p, s.g, s.rhs);
  p.stats->solverIters += solvePcgFree(p, s.rhs, maxCg, s.delta);
  applyFreeDelta(p, s.delta);
  computeGradient(p, s.g, s.rowRes);
  return !updatePdasActiveSets(p, s.g);
}

void runPdasLoop(QpProblem &p)
{
  const int maxCg = std::max(p.params->sweeps, kMinQpCgIters);
  const int maxPdas = std::max(1, p.params->maxPdasIters);
  PdasScratch s;
  s.rhs.assign(static_cast<std::size_t>(p.unknowns), 0.0);
  for (int iter = 0; iter < maxPdas; ++iter)
  {
    if (pdasIteration(p, maxCg, s))
    {
      break;
    }
  }
  writeQpBack(p, s.g, s.rowRes);
}

void initLocalDepths(QpProblem &p, const LocalSubmesh &sub)
{
  p.localVerts = sub.localVerts;
  p.zLoc.resize(p.localVerts.size());
  p.localToInt.assign(p.localVerts.size(), -1);
  p.intToLocal.assign(static_cast<std::size_t>(p.unknowns), -1);
  for (std::size_t l = 0; l < p.localVerts.size(); ++l)
  {
    p.zLoc[l] = p.in->mesh->depth(p.localVerts[l]);
  }
  for (int i = 0; i < p.unknowns; ++i)
  {
    const int v = p.interior[static_cast<std::size_t>(i)];
    const int lv = findSorted(p.localVerts, v);
    p.intToLocal[static_cast<std::size_t>(i)] = lv;
    if (lv >= 0)
    {
      p.localToInt[static_cast<std::size_t>(lv)] = i;
      const NodeBracket &b = (*p.in->brackets)[static_cast<std::size_t>(v)];
      p.zLoc[static_cast<std::size_t>(lv)] = std::clamp(p.zLoc[static_cast<std::size_t>(lv)], b.lo, b.hi);
    }
  }
}

std::vector<int> buildRowVerts(const QpRelaxInputs &in, const std::vector<int> &interior, const std::vector<int> &halo1)
{
  std::vector<int> rowVerts = interior;
  for (const int h : halo1)
  {
    if (isSmoothHaloVertex(h, in.originalNodeCount, in.chartCtx))
    {
      rowVerts.push_back(h);
    }
  }
  std::sort(rowVerts.begin(), rowVerts.end());
  return rowVerts;
}

bool depthsResolved(const QpProblem &p)
{
  for (const int lv : p.intToLocal)
  {
    if (lv < 0)
    {
      return false;
    }
  }
  return true;
}

bool setupQpProblem(QpProblem &p, const QpRelaxInputs &in, int seed, const LocalRelaxParams &params,
                    LocalRelaxStats &stats)
{
  p.in = &in;
  p.params = &params;
  p.stats = &stats;
  p.interior = collectCascadicInterior(in, seed, params, stats);
  if (p.interior.empty())
  {
    return false;
  }
  p.unknowns = static_cast<int>(p.interior.size());
  const std::vector<int> halo1 = collectHalo1(*in.mesh, p.interior);
  stats.calls = 1;
  stats.ballMax = p.unknowns + static_cast<int>(halo1.size());
  const std::vector<int> rowVerts = buildRowVerts(in, p.interior, halo1);
  const LocalSubmesh sub = assembleLocalSubmesh(*in.mesh, *in.quant, rowVerts);
  initLocalDepths(p, sub);
  if (!depthsResolved(p))
  {
    return false;
  }
  buildCotanRows(p, sub, rowVerts);
  buildSlopePenalties(p, sub);
  buildQpDiag(p);
  return !p.rows.empty();
}

} // namespace

// #227 corridor caps: per vertex on a ladder rung, 3x the strip secant (rung gap / strip width) to each
// adjacent rung, [shallow side, deep side], in metres per metre. Infinity at a ladder end, without rung
// geometry or off the ladder. The QP works in real depths, so no power-space conversion is needed.
std::vector<std::array<double, 2>> buildSlopeCorridorCaps(const CdtInput &in, const Quantizer &quant,
                                                          const LevelLines &ll)
{
  const double kNone = std::numeric_limits<double>::infinity();
  std::vector<std::array<double, 2>> cap(in.nodes.size(), {kNone, kNone});
  const int rungs = static_cast<int>(ll.levels.size());
  for (std::size_t i = 0; i < cap.size(); ++i)
  {
    const int k = strip_detail::findLevelIndex(ll.levels, in.depth[i]);
    if (k < 0)
    {
      continue;
    }
    const std::array<double, 2> p{static_cast<double>(in.nodes[i].x), static_cast<double>(in.nodes[i].y)};
    for (int side = 0; side < 2; ++side)
    {
      const int kk = k + (side == 0 ? -1 : 1);
      double w = 0.0;
      if (kk >= 0 && kk < rungs && rungDistanceM(ll, kk, p, quant, w))
      {
        cap[i][static_cast<std::size_t>(side)] =
            3.0 * std::abs(ll.levels[static_cast<std::size_t>(kk)] - in.depth[i]) / w;
      }
    }
  }
  return cap;
}

LocalRelaxChartContext buildLocalRelaxChartContext(const CdtInput &in, const TinField &baseTin,
                                                   const SparseChart &chart, const Quantizer &quant,
                                                   const LocalRelaxContextSpec &spec)
{
  const std::vector<double> &levels = *spec.levels;
  LL_PROFILE_SCOPE("local_relax_qp.build_chart_ctx");
  LocalRelaxChartContext ctx;
  ctx.baseTin = baseTin;
  const double medLink = strip_detail::medianLinkM(scaleInput(chart, in), quant);
  ctx.medianEdgeM = medLink > 0.0 ? medLink : 100.0;
  ctx.levelLines = buildLevelLines(chart);
  ctx.smoothHaloOriginal = markSmoothContourVertices(in, quant);
  ctx.slopeTarget = buildSlopeTargets(baseTin, quant, ctx.smoothHaloOriginal, spec.slopeTargetMode);
  ctx.slopeCap = buildSlopeCorridorCaps(in, quant, ctx.levelLines);
  ctx.origStripWidthM = buildOrigStripWidths(baseTin, quant, levels);
  // #204 flat-sounding test uses the chart's own local bracket width at each sounding position.
  const std::vector<double> &ctxLevels = ctx.levelLines.levels.empty() ? levels : ctx.levelLines.levels;
  ctx.flatSoundings = buildFlatSoundings(baseTin, chart, quant, ctxLevels, ctx.levelLines);
  for (const FlatSoundingPin &pin : ctx.flatSoundings)
  {
    if (pin.node >= 0 && static_cast<std::size_t>(pin.node) < ctx.smoothHaloOriginal.size())
    {
      ctx.smoothHaloOriginal[static_cast<std::size_t>(pin.node)] = 0;
    }
  }
  return ctx;
}

LocalRelaxStats relaxBiharmonicQp(const QpRelaxInputs &in, int seed, const LocalRelaxParams &params)
{
  LL_PROFILE_SCOPE("local_relax_qp.relax");
  LocalRelaxStats stats;
  if (params.sweeps <= 0 || in.mesh == nullptr || in.quant == nullptr || in.brackets == nullptr)
  {
    return stats;
  }
  QpProblem p;
  if (!setupQpProblem(p, in, seed, params, stats))
  {
    return stats;
  }
  runPdasLoop(p);
  return stats;
}

} // namespace leadline
