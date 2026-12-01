#include "interpolate/strip_refine.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <set>
#include <utility>
#include <vector>

#include "dcel.h"
#include "geomorph/contour_correspondence.h"
#include "geomorph/flat_correct.h"
#include "interpolate/hormann_profile.h"
#include "interpolate/refine.h"
#include "quantizer.h"

namespace leadline
{

namespace
{

using Key = std::pair<std::int64_t, std::int64_t>;

// z clearance kept from the bracket ends so extracted isobaths never touch a source rung.
constexpr double kBracketEps = 1e-6;
// Derived thresholds (world metres) as multiples of the median contour link / local strip width,
// calibrated on the #145 curvy scene (median link 153 m, strip ~500 m: span 38 m / spacing 61 m)
// and sanity-checked on the two-rung real fixture (median link 5.5 m).
constexpr double kSpanLinkFactor = 0.25;
constexpr double kSpacingWidthFactor = 0.15;
constexpr double kSpacingLinkCap = 0.4;

// World-metre length of a grid displacement (per-axis Quantizer: grid units are not metres, 133).
double worldLen(const Quantizer &quant, double dxGrid, double dyGrid)
{
  return std::hypot(dxGrid / quant.scaleX(), dyGrid / quant.scaleY());
}

// Median world length of contour links (non-wall constraints) — the chart's own vertex spacing scale.
double medianLinkM(const CdtInput &in, const Quantizer &quant)
{
  std::vector<double> len;
  for (const ConstraintSegment &c : in.constraints)
  {
    if (c.wall)
    {
      continue;
    }
    const Point &a = in.nodes[static_cast<std::size_t>(c.u)];
    const Point &b = in.nodes[static_cast<std::size_t>(c.v)];
    len.push_back(worldLen(quant, a.x - b.x, a.y - b.y));
  }
  if (len.empty())
  {
    return 0.0;
  }
  std::sort(len.begin(), len.end());
  return len[len.size() / 2];
}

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

  void add(const Point &p) { cells_[cellKey(p)].push_back(p); }

  [[nodiscard]] bool tooClose(const Point &p, double minSpacingM) const
  {
    if (minSpacingM <= 0.0)
    {
      return false;
    }
    const Key base = cellKey(p);
    const std::int64_t r = static_cast<std::int64_t>(std::ceil(minSpacingM / cell_));
    for (std::int64_t dy = -r; dy <= r; ++dy)
    {
      for (std::int64_t dx = -r; dx <= r; ++dx)
      {
        const auto it = cells_.find({base.first + dx, base.second + dy});
        if (it == cells_.end())
        {
          continue;
        }
        for (const Point &q : it->second)
        {
          if (worldLen(quant_, p.x - q.x, p.y - q.y) < minSpacingM)
          {
            return true;
          }
        }
      }
    }
    return false;
  }

private:
  using Key = std::pair<std::int64_t, std::int64_t>;

  [[nodiscard]] Key cellKey(const Point &p) const
  {
    const double wx = static_cast<double>(p.x) / quant_.scaleX();
    const double wy = static_cast<double>(p.y) / quant_.scaleY();
    return {static_cast<std::int64_t>(std::floor(wx / cell_)), static_cast<std::int64_t>(std::floor(wy / cell_))};
  }

  const Quantizer &quant_;
  double cell_;
  std::map<Key, std::vector<Point>> cells_;
};

// Ladder index by exact level match (chart contour depths carry the exact level doubles, as in
// hormann_profile's levelIndex). -1 when the depth is a sounding / wall stub / non-ladder value.
int rungIndex(const std::vector<double> &levels, double depth)
{
  for (std::size_t i = 0; i < levels.size(); ++i)
  {
    if (levels[i] == depth)
    {
      return static_cast<int>(i);
    }
  }
  return -1;
}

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
  out.rung = rungIndex(levels, depth);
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

// Strip bracket of a face; ok=false -> skip the face.
struct Bracket
{
  bool ok = false;
  int i1 = -1;
  int i2 = -1;
  double l1 = 0.0;
  double l2 = 0.0;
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
  if (!nearestPointOnLines(ll.byLevel[static_cast<std::size_t>(i1)], pd, q1) ||
      !nearestPointOnLines(ll.byLevel[static_cast<std::size_t>(i2)], pd, q2))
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
    return flatBracket(cur, dcel, f, *ctx.ll, fs.rung);
  }
  const double spanLimit = ctx.params->maxSpanM > 0.0 ? ctx.params->maxSpanM : ctx.linkM * kSpanLinkFactor;
  if (faceMeanEdgeM(cur, f, *ctx.quant) <= spanLimit)
  {
    return Bracket{};
  }
  Bracket out;
  out.ok = true;
  out.i1 = fs.i1;
  out.i2 = fs.i2;
  out.l1 = fs.l1;
  out.l2 = fs.l2;
  return out;
}

// One insertion candidate: face centroid (integer grid), height from the strip distance profile.
struct Candidate
{
  bool usable = false;
  Point p;
  double z = 0.0;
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
  const double raw = ctx.params->useC1 ? hs.c1 : hs.lin;
  if (raw < b.l1 || raw > b.l2)
  {
    ++ctx.stats->bracketViolations;
  }
  const double eps = kBracketEps * (b.l2 - b.l1);
  return std::clamp(raw, b.l1 + eps, b.l2 - eps);
}

Candidate faceCandidate(const TinField &cur, const Dcel &dcel, int f, RefineCtx &ctx)
{
  Candidate out;
  const Bracket b = faceBracket(cur, dcel, f, ctx);
  if (!b.ok)
  {
    return out;
  }
  const Point p = faceCentroid(cur, f);
  if (!strictlyInsideFace(cur, f, p))
  {
    ++ctx.stats->rejected;
    return out;
  }
  const double z = profileZ(ctx, b, p);
  if (!std::isfinite(z))
  {
    ++ctx.stats->rejected;
    return out;
  }
  out.usable = true;
  out.p = p;
  out.z = z;
  out.i1 = b.i1;
  out.i2 = b.i2;
  return out;
}

// Derived minimum spacing: a fraction of the LOCAL strip width, capped at the contour link scale so
// small bend pockets still admit a point.
double localSpacingM(RefineCtx &ctx, const Candidate &c)
{
  if (ctx.params->minSpacingM > 0.0)
  {
    return ctx.params->minSpacingM;
  }
  const double width = stripWidthM(*ctx.ll, c.i1, c.i2, c.p, *ctx.quant);
  return std::min(kSpacingWidthFactor * width, kSpacingLinkCap * ctx.linkM);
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

// One pass over the current mesh in face-index order; returns how many vertices were accepted.
int collectPass(const TinField &cur, const Dcel &dcel, RefineCtx &ctx)
{
  int added = 0;
  const int nf = static_cast<int>(cur.ct.mesh.triangles.size());
  for (int f = 0; f < nf; ++f)
  {
    const Candidate c = faceCandidate(cur, dcel, f, ctx);
    if (c.usable && acceptCandidate(ctx, c))
    {
      ++added;
    }
  }
  return added;
}

std::set<Key> existingNodeKeys(const std::vector<Point> &nodes)
{
  std::set<Key> taken;
  for (const Point &v : nodes)
  {
    taken.insert({v.x, v.y});
  }
  return taken;
}

} // namespace

StripRefineResult stripRefine(const TinField &tin, const CdtInput &in, const SparseChart &chart,
                              const StripRefineParams &params)
{
  StripRefineResult res;
  res.input = in;
  res.originalNodeCount = static_cast<int>(in.nodes.size());
  res.stats.flatBefore = flatFaceCount(tin);
  const Quantizer quant(chart.scaleX, chart.scaleY, chart.originX, chart.originY);
  const LevelLines ll = buildLevelLines(chart);
  const double linkM = medianLinkM(in, quant);
  SpacingGrid grid(in.nodes, quant, std::max(linkM, 1.0));
  std::set<Key> taken = existingNodeKeys(in.nodes);
  RefineCtx ctx{&ll, &quant, &params, &res.input, &taken, &grid, &res.stats, linkM};
  TinField cur = tin;
  const int passes = std::max(1, params.maxPasses);
  for (int pass = 0; pass < passes; ++pass)
  {
    const Dcel dcel = buildDcel(cur.ct);
    if (collectPass(cur, dcel, ctx) == 0)
    {
      break;
    }
    const ConstrainedTriangulation ct = delaunayConstrained(ctx.io->nodes, ctx.io->constraints);
    cur = buildTinField(ct, ctx.io->depth);
    ++res.stats.passes;
  }
  res.tin = std::move(cur);
  res.stats.flatAfter = flatFaceCount(res.tin);
  return res;
}

} // namespace leadline
