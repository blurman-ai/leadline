#include "interpolate/strip_refine.h"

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

#include "dcel.h"
#include "geomorph/contour_correspondence.h"
#include "geomorph/flat_correct.h"
#include "interpolate/depare_index.h"
#include "interpolate/hormann_profile.h"
#include "interpolate/refine.h"
#include "interpolate/sounding_field.h"
#include "interpolate/strip_common.h"
#include "quantizer.h"

namespace leadline
{

namespace
{

using Key = strip_detail::GridKey;
using strip_detail::findLevelIndex;
using strip_detail::medianLinkM;
using strip_detail::nodeKeySet;
using strip_detail::worldCellKey;
using strip_detail::worldLen;

// z clearance kept from the bracket ends so extracted isobaths never touch a source rung.
constexpr double kBracketEps = 1e-6;
// Derived thresholds (world metres). kSpanLinkFactor is the #145 curvy calibration floor (153 m
// links, 500 m strips -> 38 m span); kSpanWidthFactor ties the span test to the LOCAL strip width —
// without it, dense-harbour ENC cells (links of a few metres) carpeted whole straits with tens of
// thousands of Steiner points (#150 root cause 2). kSpacingWidthFactor sets insertion density; the
// old 0.4 x link CAP is gone — it was the carpet driver. kSpacingLinkFloor remains only so a
// narrow pocket with no honest width still admits points at the link scale.
constexpr double kSpanLinkFactor = 0.25;
constexpr double kSpanWidthFactor = 0.10;
constexpr double kSpacingWidthFactor = 0.15;
constexpr double kSpacingLinkFloor = 0.4;
// Sounding-guard contradiction threshold, as a fraction of the bracket: a nearer sounding disagreeing
// with the prior by more than a quarter of the rung gap vetoes the insertion (guard mode).
constexpr double kGuardTheta = 0.25;
// Sounding-field correction cap, as a fraction of the bracket: the Wendland field may move a
// candidate's height by at most this share of (L2 - L1) — deepening is bounded the same way, so a
// charted shoal cannot drag the corrected prior into an over-depth spike (measured 2026-12-01:
// uncapped field GR5QQK01 max_over 21.0 -> 35.2 m).
constexpr double kFieldCapTheta = 0.25;
// Auto minimum spanning-strip slope: |L2-L1| / width below this = the isobath position is
// slope-amplified and P1 bridging is already as good as any prior (measured 2026-12-01: separates
// trench_80's 2-4% winning strips from JP44MONC's 0.26% flat strait).
constexpr double kMinStripSlope = 0.01;

// Bucket grid over node coordinates for world-metre minimum-spacing queries. Bucketed in world
// coordinates (per-axis scale), keyed by a std::map so the answer never depends on iteration order.
class SpacingGrid
{
public:
  SpacingGrid(const std::vector<Point> &nodes, const Quantizer &quant, double cellM)
      : quant_(quant), cell_(cellM > 0.0 ? cellM : 1.0)
  {
    for (const Point &p : nodes)
    {
      add(p);
    }
  }

  void add(const Point &p) { cells_[worldCellKey(quant_, p, cell_)].push_back(p); }

  // Drop accepted candidates (autoRegime undo keeps the query state consistent with the input).
  void reset(const std::vector<Point> &nodes)
  {
    cells_.clear();
    for (const Point &p : nodes)
    {
      add(p);
    }
  }

  [[nodiscard]] bool tooClose(const Point &p, double minSpacingM) const
  {
    if (minSpacingM <= 0.0)
    {
      return false;
    }
    const Key base = worldCellKey(quant_, p, cell_);
    const std::int64_t r = static_cast<std::int64_t>(std::ceil(minSpacingM / cell_));
    const auto cellBusy = [this, &p, minSpacingM](const Key &k)
    {
      const auto it = cells_.find(k);
      return it != cells_.end() &&
             std::any_of(it->second.begin(), it->second.end(), [this, &p, minSpacingM](const Point &q)
                         { return worldLen(quant_, p.x - q.x, p.y - q.y) < minSpacingM; });
    };
    for (std::int64_t dy = -r; dy <= r; ++dy)
    {
      for (std::int64_t dx = -r; dx <= r; ++dx)
      {
        if (cellBusy({base.first + dx, base.second + dy}))
        {
          return true;
        }
      }
    }
    return false;
  }

private:
  const Quantizer &quant_;
  double cell_;
  std::map<Key, std::vector<Point>> cells_;
};

// Which strip a face belongs to. Flat ear pocket: all three corners at one exact rung depth (polarity
// resolved separately). Spanning strip face: ALL corner depths (contour rungs AND interior soundings)
// lie inside one adjacent rung pair [levels[i], levels[i+1]] — the face is a coarse P1 chord across
// that strip. Faces reaching past both rungs are outside the bracket and stay untouched.
struct FaceStrip
{
  bool usable = false;
  bool flat = false;
  int rung = -1;
  int i1 = -1;
  int i2 = -1;
  double l1 = 0.0;
  double l2 = 0.0;
};

// A face with all three corner depths equal: an ear pocket only if the depth is a ladder rung.
FaceStrip flatRung(FaceStrip out, const std::vector<double> &levels, double depth)
{
  out.rung = findLevelIndex(levels, depth);
  out.usable = out.rung >= 0;
  out.flat = out.usable;
  return out;
}

FaceStrip classifyFace(const TinField &tin, int f, const std::vector<double> &levels)
{
  FaceStrip out;
  const std::array<double, 3> d = faceDepths(tin, f);
  const double dmin = std::min({d[0], d[1], d[2]});
  const double dmax = std::max({d[0], d[1], d[2]});
  if (dmin == dmax)
  {
    return flatRung(out, levels, dmin);
  }
  for (std::size_t i = 0; i + 1 < levels.size(); ++i)
  {
    if (levels[i] <= dmin && dmax <= levels[i + 1])
    {
      out.usable = true;
      out.i1 = static_cast<int>(i);
      out.i2 = static_cast<int>(i) + 1;
      out.l1 = levels[i];
      out.l2 = levels[i + 1];
      return out;
    }
  }
  return out;
}

// Strip bracket of a face; ok=false -> skip the face. widthM = local strip width at the face
// (world metres) — reused for the span test, spacing and budget-priority coarseness.
struct Bracket
{
  bool ok = false;
  int i1 = -1;
  int i2 = -1;
  double l1 = 0.0;
  double l2 = 0.0;
  double widthM = 0.0;
};

// Depth evidence across the pocket's FREE edges: does any neighbour corner sit strictly deeper or
// shallower? Constrained/wall edges bound the pocket — no morphological neighbour behind them.
struct PocketEvidence
{
  bool deeper = false;
  bool shallower = false;
};

PocketEvidence pocketEvidence(const TinField &tin, const Dcel &dcel, int f, double level)
{
  PocketEvidence out;
  for (int k = 0; k < 3; ++k)
  {
    const HalfEdge &he = dcel.halfEdges[static_cast<std::size_t>(3 * f + k)];
    if (he.twin < 0 || he.constrained || he.wall)
    {
      continue;
    }
    const std::array<double, 3> nd = faceDepths(tin, he.twin / 3);
    for (int c = 0; c < 3; ++c)
    {
      out.deeper = out.deeper || nd[static_cast<std::size_t>(c)] > level;
      out.shallower = out.shallower || nd[static_cast<std::size_t>(c)] < level;
    }
  }
  return out;
}

// Polarity of a flat pocket (which neighbour rung its interior transitions toward): read from the
// depths across the pocket's FREE edges. Mixed evidence (both deeper and shallower neighbours) or a
// missing neighbour rung (open past the charted ladder) refuses the bracket: closed single-rung
// pockets stay untouched.
Bracket flatBracket(const TinField &tin, const Dcel &dcel, int f, const LevelLines &ll, int rung)
{
  Bracket out;
  const double level = ll.levels[static_cast<std::size_t>(rung)];
  const PocketEvidence ev = pocketEvidence(tin, dcel, f, level);
  if (ev.deeper == ev.shallower)
  {
    return out;
  }
  const int target = ev.deeper ? rung + 1 : rung - 1;
  if (target < 0 || target >= static_cast<int>(ll.levels.size()))
  {
    return out;
  }
  out.ok = true;
  out.i1 = std::min(rung, target);
  out.i2 = std::max(rung, target);
  out.l1 = ll.levels[static_cast<std::size_t>(out.i1)];
  out.l2 = ll.levels[static_cast<std::size_t>(out.i2)];
  return out;
}

// Mean edge length of a face in world metres (grid mean edge is not a length on an anisotropic grid).
double faceMeanEdgeM(const TinField &tin, int f, const Quantizer &quant)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(f)];
  const Point &a = tin.ct.mesh.vertices[static_cast<std::size_t>(t.a)];
  const Point &b = tin.ct.mesh.vertices[static_cast<std::size_t>(t.b)];
  const Point &c = tin.ct.mesh.vertices[static_cast<std::size_t>(t.c)];
  return (worldLen(quant, a.x - b.x, a.y - b.y) + worldLen(quant, b.x - c.x, b.y - c.y) +
          worldLen(quant, c.x - a.x, c.y - a.y)) /
         3.0;
}

// Local strip width (world m): distance between the nearest points on the two bracketing rungs.
double stripWidthM(const LevelLines &ll, int i1, int i2, const Point &p, const Quantizer &quant)
{
  const std::array<double, 2> pd{static_cast<double>(p.x), static_cast<double>(p.y)};
  std::array<double, 2> q1{};
  std::array<double, 2> q2{};
  if (!ll.nearestOnRung(i1, pd, q1) || !ll.nearestOnRung(i2, pd, q2))
  {
    return 0.0;
  }
  return worldLen(quant, q2[0] - q1[0], q2[1] - q1[1]);
}

// Everything the per-face walk reads/writes, bundled so helpers stay within the argument budget.
struct RefineCtx
{
  const LevelLines *ll = nullptr;
  const Quantizer *quant = nullptr;
  const StripRefineParams *params = nullptr;
  CdtInput *io = nullptr;
  std::set<Key> *taken = nullptr;
  SpacingGrid *grid = nullptr;
  StripRefineStats *stats = nullptr;
  double linkM = 0.0;
  const strip_detail::SoundingGrid *soundings = nullptr;
  double sndSpacingM = 0.0;
  bool sndFreeActive = false;           // presence veto enforced this pass (autoRegime-decided)
  const SoundingField *field = nullptr; // active sounding-residual correction (Idea A) or null
  const DepareIndex *depare = nullptr;  // active DEPARE bracket clamp or null
};

// Bracket of face f's strip: flat pocket polarity, or the span face's corner rungs (only faces whose
// mean edge exceeds the span threshold are coarse enough to subdivide).
Bracket faceBracket(const TinField &cur, const Dcel &dcel, int f, RefineCtx &ctx)
{
  const FaceStrip fs = classifyFace(cur, f, ctx.ll->levels);
  if (!fs.usable)
  {
    return Bracket{};
  }
  if (fs.flat)
  {
    Bracket out = flatBracket(cur, dcel, f, *ctx.ll, fs.rung);
    if (ctx.params->flatEarsShallowOnly && out.ok && out.i2 > fs.rung)
    {
      return Bracket{}; // deepening polarity: vetoed in the shallow-ears regime
    }
    return out;
  }
  if (ctx.params->flatEarsOnly && !ctx.params->spanning)
  {
    return Bracket{}; // production default: leave spanning chords to P1 (sounding-blind prior)
  }
  Bracket out;
  out.i1 = fs.i1;
  out.i2 = fs.i2;
  out.l1 = fs.l1;
  out.l2 = fs.l2;
  out.widthM = stripWidthM(*ctx.ll, fs.i1, fs.i2, faceCentroid(cur, f), *ctx.quant);
  out.ok = true;
  return out;
}

// One insertion candidate: face centroid (integer grid), height from the strip distance profile.
// coarse = faceMeanEdge / span limit — the budget spends points on the COARSEST chords first.
struct Candidate
{
  Point p;
  double z = 0.0;
  double widthM = 0.0;
  double coarse = 0.0;
  int face = -1;
  int i1 = -1;
  int i2 = -1;
};

// Profile height clamped strictly inside the bracket; raw out-of-bracket samples are counted before
// the safety clamp (the invariant target stays 0). NaN when the profile has no honest sample there.
double profileZ(RefineCtx &ctx, const Bracket &b, const Point &p)
{
  const HormannSample hs = hormannAt(*ctx.ll, {static_cast<double>(p.x), static_cast<double>(p.y)}, b.l1, b.l2);
  if (!hs.ok)
  {
    return std::numeric_limits<double>::quiet_NaN();
  }
  // Use Hormann C1 (eq. 4/5) on interior strips where both outer rungs carry true cross-slope
  // curvature; stay linear on boundary / 2-rung strips where eq. 5 degenerates to one-sided slopes.
  const bool hasOuter = b.i1 > 0 && b.i2 + 1 < static_cast<int>(ctx.ll->levels.size());
  const double raw = hormannPrior(hs, ctx.params->useC1 || hasOuter, ctx.params->forceLin);
  if (raw < b.l1 || raw > b.l2)
  {
    ++ctx.stats->bracketViolations;
  }
  const double eps = kBracketEps * (b.l2 - b.l1);
  return std::clamp(raw, b.l1 + eps, b.l2 - eps);
}

// #150 root cause 1 remedies. guardVeto = the CONTRADICTION probe (also the autoRegime statistic):
// veto the candidate when a charted sounding within max(0.5 x width, median sounding spacing)
// disagrees with the Hormann prior there by > kGuardTheta x bracket. Runs BEFORE the slope/span
// acceptance gates so the autoRegime rate sees every spanning candidate. In the dense regime the
// stricter presence veto (any sounding within the strip width) replaces it. residualBlend = soft
// correction: z += IDW(sounding_z - hormann_z(at the sounding)) within max(0.75 x width, 2 x spacing),
// re-clamped into the bracket. Deterministic (fixed ring order).
// Prior height the profile would claim at q (the guard's reference); NaN off-ladder.
double priorAt(RefineCtx &ctx, const Bracket &b, const Point &q)
{
  const HormannSample hs = hormannAt(*ctx.ll, {static_cast<double>(q.x), static_cast<double>(q.y)}, b.l1, b.l2);
  if (!hs.ok)
  {
    return std::numeric_limits<double>::quiet_NaN();
  }
  const bool hasOuter = b.i1 > 0 && b.i2 + 1 < static_cast<int>(ctx.ll->levels.size());
  return hormannPrior(hs, ctx.params->useC1 || hasOuter, ctx.params->forceLin);
}

// Stricter presence veto: any charted sounding near the candidate -> it owns the surface.
bool presenceVeto(RefineCtx &ctx, const Bracket &b, const Point &p)
{
  std::vector<strip_detail::SoundingEntry> near;
  ctx.stats->sndFreeTotal += 1;
  ctx.soundings->collectWithin(p, std::max(b.widthM, 2.0 * ctx.sndSpacingM), near);
  if (!near.empty())
  {
    ++ctx.stats->guardSkipped;
    ++ctx.stats->sndFreeVeto;
    return true;
  }
  return false;
}

// Contradiction veto: a nearby charted sounding disagreeing with the Hormann prior by more than
// kGuardTheta x bracket vetoes the insertion (the stamped prior is what confetti bullseyes are).
bool contradictionVeto(RefineCtx &ctx, const Bracket &b, const Point &p)
{
  std::vector<strip_detail::SoundingEntry> near;
  ctx.soundings->collectWithin(p, std::max(0.5 * b.widthM, ctx.sndSpacingM), near);
  for (const strip_detail::SoundingEntry &e : near)
  {
    const double zh = priorAt(ctx, b, e.pos);
    if (std::isfinite(zh) && std::abs(e.depth - zh) > kGuardTheta * (b.l2 - b.l1))
    {
      ++ctx.stats->guardSkipped;
      return true;
    }
  }
  return false;
}

bool guardVeto(RefineCtx &ctx, const Bracket &b, const Point &p)
{
  if (ctx.soundings == nullptr || ctx.soundings->empty() || !ctx.params->soundingGuard || b.widthM <= 0.0)
  {
    return false;
  }
  if (ctx.sndFreeActive)
  {
    return presenceVeto(ctx, b, p);
  }
  return contradictionVeto(ctx, b, p);
}

double residualBlend(RefineCtx &ctx, const Bracket &b, const Point &p, double z)
{
  if (ctx.soundings == nullptr || ctx.soundings->empty() || !ctx.params->residualPrior || b.widthM <= 0.0)
  {
    return z;
  }
  std::vector<strip_detail::SoundingEntry> near;
  ctx.soundings->collectWithin(p, std::max(0.75 * b.widthM, 2.0 * ctx.sndSpacingM), near);
  double acc = 0.0;
  double wsum = 0.0;
  for (const strip_detail::SoundingEntry &e : near)
  {
    const double zh = priorAt(ctx, b, e.pos);
    if (!std::isfinite(zh))
    {
      continue;
    }
    const double d = std::max(worldLen(*ctx.quant, p.x - e.pos.x, p.y - e.pos.y), 1e-6);
    const double resid = std::clamp(e.depth - zh, -(b.l2 - b.l1), b.l2 - b.l1);
    acc += resid / d;
    wsum += 1.0 / d;
  }
  if (wsum > 0.0)
  {
    z = std::clamp(z + acc / wsum, b.l1 + kBracketEps * (b.l2 - b.l1), b.l2 - kBracketEps * (b.l2 - b.l1));
  }
  return z;
}

// Acceptance gates for SPANNING candidates only (flat ears carry width 0 — the slope test would
// wrongly kill every bend-ear): flat-slope veto, then coarse-chord veto.
bool spanningGates(RefineCtx &ctx, const Bracket &b, const TinField &cur, int f)
{
  if (b.widthM <= 0.0)
  {
    return false;
  }
  const double slope = (b.l2 - b.l1) / b.widthM;
  const double minSlope = ctx.params->minStripSlope > 0.0 ? ctx.params->minStripSlope : kMinStripSlope;
  if (slope < minSlope)
  {
    return true; // too flat for geometry to control the isobath position — keep P1
  }
  const double spanLimit = ctx.params->maxSpanM > 0.0
                               ? ctx.params->maxSpanM
                               : std::max(ctx.linkM * kSpanLinkFactor, kSpanWidthFactor * b.widthM);
  return faceMeanEdgeM(cur, f, *ctx.quant) <= spanLimit;
}

// Idea A height correction: prior += Wendland field, capped at kFieldCapTheta x bracket, re-clamped
// strictly inside the strip bracket.
double applySoundingField(RefineCtx &ctx, const Bracket &b, const Point &p, double z)
{
  const double eps = kBracketEps * (b.l2 - b.l1);
  const double corrCap = kFieldCapTheta * (b.l2 - b.l1);
  const double corr = std::clamp(ctx.field->at(p), -corrCap, corrCap);
  ++ctx.stats->fieldApplied;
  ctx.stats->maxFieldCorr = std::max(ctx.stats->maxFieldCorr, std::abs(corr));
  return std::clamp(z + corr, b.l1 + eps, b.l2 - eps);
}

// DEPARE bracket clamp: intersect the strip bracket with the containing area's [DRVAL1, DRVAL2];
// a DISJOINT area is contradictory chart data — the strip bracket stays authoritative (counted).
double applyDepareClamp(RefineCtx &ctx, const Bracket &b, const Point &p, double z)
{
  const std::optional<DepareRange> hit = ctx.depare->containing(p);
  if (!hit.has_value())
  {
    return z;
  }
  if (hit->zmin > b.l2 || hit->zmax < b.l1)
  {
    ++ctx.stats->depareDisjoint;
    return z;
  }
  const double dzMin = std::max(b.l1, hit->zmin);
  const double dzMax = std::min(b.l2, hit->zmax);
  if (z < dzMin || z > dzMax)
  {
    ++ctx.stats->depareClamped;
    return std::clamp(z, dzMin, dzMax);
  }
  return z;
}

std::optional<Candidate> faceCandidate(const TinField &cur, const Dcel &dcel, int f, RefineCtx &ctx)
{
  const Bracket b = faceBracket(cur, dcel, f, ctx);
  if (!b.ok)
  {
    return std::nullopt;
  }
  const Point p = faceCentroid(cur, f);
  // Idea A: the sounding field supersedes the contradiction guard (the corrected prior honours the
  // soundings the guard was vetoing against).
  if (!strictlyInsideFace(cur, f, p) || spanningGates(ctx, b, cur, f) || (ctx.field == nullptr && guardVeto(ctx, b, p)))
  {
    ++ctx.stats->rejected;
    return std::nullopt;
  }
  double z = profileZ(ctx, b, p);
  if (!std::isfinite(z))
  {
    ++ctx.stats->rejected;
    return std::nullopt;
  }
  if (ctx.field != nullptr && !ctx.field->empty())
  {
    z = applySoundingField(ctx, b, p, z);
  }
  if (ctx.depare != nullptr)
  {
    z = applyDepareClamp(ctx, b, p, z);
  }
  z = residualBlend(ctx, b, p, z);
  return Candidate{p, z, b.widthM, faceMeanEdgeM(cur, f, *ctx.quant), f, b.i1, b.i2};
}

// Derived minimum spacing: a fraction of the LOCAL strip width (the density knob); falls back to
// the link scale when the pocket has no honest width.
double localSpacingM(RefineCtx &ctx, const Candidate &c)
{
  if (ctx.params->minSpacingM > 0.0)
  {
    return ctx.params->minSpacingM;
  }
  return c.widthM > 0.0 ? kSpacingWidthFactor * c.widthM : kSpacingLinkFloor * ctx.linkM;
}

bool acceptCandidate(RefineCtx &ctx, const Candidate &c)
{
  const Key key{c.p.x, c.p.y};
  if (ctx.taken->count(key) != 0 || ctx.grid->tooClose(c.p, localSpacingM(ctx, c)))
  {
    ++ctx.stats->rejected;
    return false;
  }
  ctx.taken->insert(key);
  ctx.io->nodes.push_back(c.p);
  ctx.io->depth.push_back(c.z);
  ctx.io->wallNode.push_back(false);
  ctx.grid->add(c.p);
  ++ctx.stats->inserted;
  return true;
}

// One pass: collect every candidate, then accept COARSEST chords first (coarse desc, face index asc
// — deterministic) until the budget is spent. The budget is the hard guard that keeps 20k-50k-vertex
// ENC cells inside the wall-time veto even when the strip-width filter alone would still admit a lot.
int collectPass(const TinField &cur, const Dcel &dcel, RefineCtx &ctx)
{
  const int nf = static_cast<int>(cur.ct.mesh.triangles.size());
  std::vector<Candidate> cands;
  for (int f = 0; f < nf; ++f)
  {
    std::optional<Candidate> c = faceCandidate(cur, dcel, f, ctx);
    if (c.has_value())
    {
      cands.push_back(*c);
    }
  }
  std::sort(cands.begin(), cands.end(), [](const Candidate &a, const Candidate &b)
            { return a.coarse != b.coarse ? a.coarse > b.coarse : a.face < b.face; });
  const int budget = ctx.stats->budget;
  int added = 0;
  for (std::size_t k = 0; k < cands.size(); ++k)
  {
    if (ctx.stats->inserted >= budget)
    {
      ctx.stats->budgetCapped += static_cast<int>(cands.size() - k);
      break;
    }
    if (acceptCandidate(ctx, cands[k]))
    {
      ++added;
    }
  }
  return added;
}

TinField runRefinePasses(TinField cur, RefineCtx &ctx, int maxPasses)
{
  const int passes = std::max(1, maxPasses);
  for (int pass = 0; pass < passes; ++pass)
  {
    const Dcel dcel = buildDcel(cur.ct);
    if (collectPass(cur, dcel, ctx) == 0)
    {
      break;
    }
    const ConstrainedTriangulation ct = delaunayConstrained(ctx.io->nodes, ctx.io->constraints);
    cur = buildTinField(ct, ctx.io->depth);
    ++ctx.stats->passes;
  }
  return cur;
}

// Optional prior-correction machinery for one stripRefine run (built only when enabled).
struct RefineAux
{
  std::optional<SoundingField> field;
  std::optional<DepareIndex> depare;
};

RefineAux buildAux(const SparseChart &chart, const LevelLines &ll, const Quantizer &quant,
                   const StripRefineParams &params)
{
  RefineAux aux;
  if (params.soundingField)
  {
    aux.field.emplace(chart, ll, quant, SoundingFieldParams{params.soundingFieldSupportM});
  }
  if (params.depareClamp)
  {
    aux.depare.emplace(chart.depare, quant, 100.0);
  }
  return aux;
}

// Provenance + flat-face census before the passes run (startRefine) and the budget/bounds bookkeeping
// after them (finishRefine) — stripRefine stays an orchestration shell.
void startRefine(StripRefineResult &res, const CdtInput &in, const TinField &tin)
{
  res.input = in;
  res.originalNodeCount = static_cast<int>(in.nodes.size());
  res.stats.flatBefore = flatFaceCount(tin);
}

TinField finishRefine(StripRefineResult &res, TinField cur, RefineCtx &ctx, const StripRefineParams &params)
{
  res.stats.budget = params.insertBudget > 0 ? params.insertBudget : std::max(1024, res.originalNodeCount);
  cur = runRefinePasses(cur, ctx, params.maxPasses);
  res.stats.sndFreeActive = params.soundingFree;
  res.stats.flatAfter = flatFaceCount(cur);
  return cur;
}

} // namespace

StripRefineResult stripRefine(const TinField &tin, const CdtInput &in, const SparseChart &chart,
                              const StripRefineParams &params)
{
  StripRefineResult res;
  startRefine(res, in, tin);
  const Quantizer quant(chart.scaleX, chart.scaleY, chart.originX, chart.originY);
  const LevelLines ll = buildLevelLines(chart);
  const double linkM = medianLinkM(in, quant);
  SpacingGrid grid(in.nodes, quant, std::max(linkM, 1.0));
  std::set<Key> taken = nodeKeySet(in.nodes);
  const double sndSpacingM = strip_detail::medianSoundingSpacingM(chart.soundings, quant);
  const strip_detail::SoundingGrid soundings(chart.soundings, quant,
                                             std::max(1.0, std::max(linkM, 0.25 * sndSpacingM)));
  const RefineAux aux = buildAux(chart, ll, quant, params);
  RefineCtx ctx{&ll,
                &quant,
                &params,
                &res.input,
                &taken,
                &grid,
                &res.stats,
                linkM,
                &soundings,
                sndSpacingM,
                params.soundingFree,
                aux.field.has_value() ? &aux.field.value() : nullptr,
                aux.depare.has_value() ? &aux.depare.value() : nullptr};
  res.tin = finishRefine(res, tin, ctx, params);
  return res;
}

} // namespace leadline
