#include "validate/kink_audit.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <map>
#include <optional>
#include <utility>

#include "contour_generalize.h"
#include "geomorph/feature_support.h"
#include "interpolate/strip_common.h"

namespace leadline
{

namespace
{

constexpr double kPi = 3.14159265358979323846;
constexpr double kFlatGrad = 1e-9;     // gradient magnitude (m/m) treated as exactly flat
constexpr double kCornerMinDeg = 45.0; // source direction change that counts as a charted corner
constexpr double kAllowCapDeg = 90.0;  // the allowance never excuses more than a right-angle turn
constexpr double kTurnNoiseDeg = 2.0;  // source wobble below this is not a turn

struct Grad2
{
  double gx = 0.0;
  double gy = 0.0;
  double mag = 0.0;
};

// World-metre geometry of one edge: depth span, length, midpoint, gradient turn.
struct EdgeGeom
{
  double dzM = 0.0;
  double dM = 0.0;
  double mx = 0.0;
  double my = 0.0;
  double zMid = 0.0; // mid-edge depth: the charted strip the edge lives in
  double phiDeg = 0.0;
  double phi = 0.0;
};

std::vector<Segment> contourSegments(const SparseChart &chart)
{
  std::vector<Segment> segs;
  for (const Contour &c : chart.contours)
  {
    for (const Segment &sg : c.segments)
    {
      segs.push_back(sg);
    }
  }
  return segs;
}

// Signed turn at polyline vertex p1 (radians).
double turnSigned(const Point &p0, const Point &p1, const Point &p2)
{
  const double a1 = std::atan2(static_cast<double>(p1.y - p0.y), static_cast<double>(p1.x - p0.x));
  const double a2 = std::atan2(static_cast<double>(p2.y - p1.y), static_cast<double>(p2.x - p1.x));
  double d = a2 - a1;
  if (d > kPi)
  {
    d -= 2.0 * kPi;
  }
  if (d < -kPi)
  {
    d += 2.0 * kPi;
  }
  return d;
}

// Map of canonical vertex pair -> {faceA, faceB, useCount} for edges NOT in the constrained set
// (the chart's own break-lines carry no kink tension; hull/boundary edges fall out via useCount).
using FreeEdges = std::map<std::pair<int, int>, std::array<int, 3>>;

std::map<std::pair<int, int>, int> constrainedPairs(const TinField &tin)
{
  std::map<std::pair<int, int>, int> out;
  for (const ConstraintSegment &c : tin.ct.constrained)
  {
    out.emplace(std::make_pair(std::min(c.u, c.v), std::max(c.u, c.v)), 1);
  }
  return out;
}

void collectFaceEdges(const TinField &tin, std::size_t f, const std::map<std::pair<int, int>, int> &constrained,
                      FreeEdges &out)
{
  const Triangle &t = tin.ct.mesh.triangles[f];
  for (const auto &ab : {std::make_pair(t.a, t.b), std::make_pair(t.b, t.c), std::make_pair(t.c, t.a)})
  {
    const auto key = std::make_pair(std::min(ab.first, ab.second), std::max(ab.first, ab.second));
    if (constrained.count(key) > 0)
    {
      continue;
    }
    auto &slot = out[key];
    if (slot[2] < 2)
    {
      slot[slot[2]] = static_cast<int>(f);
    }
    ++slot[2];
  }
}

FreeEdges freeEdges(const TinField &tin)
{
  FreeEdges out;
  const std::map<std::pair<int, int>, int> constrained = constrainedPairs(tin);
  for (std::size_t f = 0; f < tin.ct.mesh.triangles.size(); ++f)
  {
    collectFaceEdges(tin, f, constrained, out);
  }
  return out;
}

// Plan depth gradient (per world metre) of one triangle, per-axis quantizer honoured.
Grad2 faceGrad(const TinField &tin, const Quantizer &quant, int f)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(f)];
  const Point &a = tin.ct.mesh.vertices[static_cast<std::size_t>(t.a)];
  const Point &b = tin.ct.mesh.vertices[static_cast<std::size_t>(t.b)];
  const Point &c = tin.ct.mesh.vertices[static_cast<std::size_t>(t.c)];
  const double ux = quant.toWorldX(b.x) - quant.toWorldX(a.x);
  const double uy = quant.toWorldY(b.y) - quant.toWorldY(a.y);
  const double vx = quant.toWorldX(c.x) - quant.toWorldX(a.x);
  const double vy = quant.toWorldY(c.y) - quant.toWorldY(a.y);
  const double du = tin.depth[static_cast<std::size_t>(t.b)] - tin.depth[static_cast<std::size_t>(t.a)];
  const double dv = tin.depth[static_cast<std::size_t>(t.c)] - tin.depth[static_cast<std::size_t>(t.a)];
  const double det = ux * vy - uy * vx;
  if (det == 0.0)
  {
    return Grad2{};
  }
  const double gx = (du * vy - dv * uy) / det;
  const double gy = (ux * dv - vx * du) / det;
  return Grad2{gx, gy, std::hypot(gx, gy)};
}

// The chart's own contour vertex spacing scale (strip_common's segment-median over contour links).
double medianContourLinkM(const SparseChart &chart, const Quantizer &quant)
{
  return strip_detail::medianSegmentLenM(contourSegments(chart), quant);
}

// Charted sharp corners (>= kCornerMinDeg) from STITCHED source polylines, world metres.
std::vector<std::array<double, 2>> sourceCorners(const SparseChart &chart, const Quantizer &quant)
{
  std::vector<std::array<double, 2>> out;
  for (const std::vector<Point> &poly : stitchSegments(contourSegments(chart)))
  {
    for (std::size_t i = 1; i + 1 < poly.size(); ++i)
    {
      const double t = std::fabs(turnSigned(poly[i - 1], poly[i], poly[i + 1])) * 180.0 / kPi;
      if (t > kCornerMinDeg)
      {
        out.push_back({quant.toWorldX(poly[i].x), quant.toWorldY(poly[i].y)});
      }
    }
  }
  return out;
}

double nearestCornerM(const std::vector<std::array<double, 2>> &corners, double wx, double wy)
{
  double best = -1.0;
  for (const auto &c : corners)
  {
    const double d = std::hypot(c[0] - wx, c[1] - wy);
    if (best < 0.0 || d < best)
    {
      best = d;
    }
  }
  return best;
}

// phi and its angle for one edge: exactly parallel gradients give phi == 0 (no eps^2 bias — the
// flat guard below already keeps the division safe; the plane unit test guards this).
EdgeGeom edgeGeom(const TinField &tin, const Quantizer &quant, const std::pair<int, int> &key,
                  const std::array<int, 3> &faces)
{
  const int u = key.first;
  const int v = key.second;
  EdgeGeom g;
  const Point &pu = tin.ct.mesh.vertices[static_cast<std::size_t>(u)];
  const Point &pv = tin.ct.mesh.vertices[static_cast<std::size_t>(v)];
  const double zU = tin.depth[static_cast<std::size_t>(u)];
  const double zV = tin.depth[static_cast<std::size_t>(v)];
  g.dzM = std::fabs(zU - zV);
  g.zMid = 0.5 * (zU + zV);
  g.dM = std::hypot(quant.toWorldX(pu.x) - quant.toWorldX(pv.x), quant.toWorldY(pu.y) - quant.toWorldY(pv.y));
  g.mx = 0.5 * (quant.toWorldX(pu.x) + quant.toWorldX(pv.x));
  g.my = 0.5 * (quant.toWorldY(pu.y) + quant.toWorldY(pv.y));
  const Grad2 ga = faceGrad(tin, quant, faces[0]);
  const Grad2 gb = faceGrad(tin, quant, faces[1]);
  if (ga.mag < kFlatGrad || gb.mag < kFlatGrad || g.dM <= 0.0 || g.dzM <= 0.0)
  {
    return EdgeGeom{}; // a flat side is smooth by construction; flat-face eyes watch plateaus
  }
  const double dot = ga.gx * gb.gx + ga.gy * gb.gy;
  const double cosT = std::clamp(dot / (ga.mag * gb.mag), -1.0, 1.0);
  g.phiDeg = std::acos(cosT) * 180.0 / kPi;
  g.phi = 1.0 - dot / (ga.mag * gb.mag);
  return g;
}

double allowedPhi(const TurnField &turns, const EdgeGeom &g, double allowA, double allowR)
{
  if (allowA <= 0.0 || turns.empty())
  {
    return g.phi;
  }
  // Deriving the radius per turn vertex (#199) means the search cap follows the chart, not a constant.
  const double capM = allowR > 0.0 ? allowR : std::max(1.0, 3.0 * turns.maxRadiusM());
  const double allowDeg =
      std::min(kAllowCapDeg, allowA * turns.sumWithinStrip(g.mx, g.my, turns.stripForDepth(g.zMid), capM, allowR));
  const double rad = allowDeg * kPi / 180.0;
  return std::max(0.0, g.phi - 0.5 * rad * rad);
}

// The per-level cards plus their accumulation buffers (levels are the chart's own ladder).
struct CardSet
{
  std::vector<double> levels;
  std::vector<KinkLevelCard> cards;
  std::vector<double> turnSums;
};

void finalizeCards(const CardSet &cs, KinkAuditResult &res)
{
  res.cards = cs.cards; // the accumulation happened in cs; res.cards was empty until here
  for (std::size_t i = 0; i < res.cards.size(); ++i)
  {
    res.cards[i].meanTurnDeg =
        res.cards[i].crossed > 0 ? cs.turnSums[i] / static_cast<double>(res.cards[i].crossed) : 0.0;
  }
}

CardSet initCards(const SparseChart &chart)
{
  CardSet cs;
  cs.levels = chartLevelsUnique(chart);
  cs.cards.resize(cs.levels.size());
  cs.turnSums.assign(cs.levels.size(), 0.0);
  for (std::size_t i = 0; i < cs.levels.size(); ++i)
  {
    cs.cards[i].level = cs.levels[i];
  }
  return cs;
}

// One crossing of an edge by a level isobath: half-open span (a vertex sitting exactly ON the
// level counts), mid-edge marker for the stitched-turn population.
void bumpCard(KinkLevelCard &card, double phiDeg, bool unjust, double tCross, double &turnSum)
{
  ++card.crossed;
  turnSum += phiDeg;
  card.maxTurnDeg = std::max(card.maxTurnDeg, phiDeg);
  card.k30 += phiDeg > 30.0 ? 1 : 0;
  card.k45 += phiDeg > 45.0 ? 1 : 0;
  card.u30 += (phiDeg > 30.0 && unjust) ? 1 : 0;
  card.u45 += (phiDeg > 45.0 && unjust) ? 1 : 0;
  card.u45m += (phiDeg > 45.0 && unjust && tCross >= 0.2 && tCross <= 0.8) ? 1 : 0;
}

void bumpCards(double zlo, double zhi, double phiDeg, bool unjust, CardSet &cs)
{
  for (std::size_t ci = 0; ci < cs.levels.size(); ++ci)
  {
    if (cs.levels[ci] < zlo || cs.levels[ci] >= zhi)
    {
      continue; // the isobath never crosses this edge
    }
    bumpCard(cs.cards[ci], phiDeg, unjust, (cs.levels[ci] - zlo) / (zhi - zlo), cs.turnSums[ci]);
  }
}

void keepWorst(std::vector<KinkEdgeStat> &worst, std::size_t worstMax, const KinkEdgeStat &stat)
{
  if (worst.size() < worstMax)
  {
    worst.push_back(stat);
    return;
  }
  std::size_t bi = 0;
  for (std::size_t i = 1; i < worst.size(); ++i)
  {
    if (worst[i].tau < worst[bi].tau)
    {
      bi = i;
    }
  }
  if (worst[bi].tau < stat.tau)
  {
    worst[bi] = stat;
  }
}

} // namespace

int TurnField::rungOfLevel(double level) const
{
  const std::vector<IsoLevelSegments> &ladder = breaks_.contours();
  for (std::size_t i = 0; i < ladder.size(); ++i)
  {
    if (std::fabs(ladder[i].level - level) <= 1e-9)
    {
      return static_cast<int>(i);
    }
  }
  return -1;
}

void TurnField::build(const SparseChart &chart, const Quantizer &quant, double cellM)
{
  cell_ = cellM > 0.0 ? cellM : 1.0;
  breaks_.build(isoLevelSegmentsFromChart(chart, quant));
  fallbackR_ = std::max(1.0, 2.0 * medianContourLinkM(chart, quant));
  maxRadius_ = 0.0;
  for (const Contour &c : chart.contours)
  {
    const int rung = rungOfLevel(c.level);
    for (const std::vector<Point> &poly : stitchSegments(c.segments))
    {
      appendPolylineTurns(poly, quant, rung);
    }
  }
}

// Is bucket key `k` inside the +-r cell box around `base`?
bool inBucketBox(const std::pair<std::int64_t, std::int64_t> &k, const std::pair<std::int64_t, std::int64_t> &base,
                 std::int64_t r)
{
  return k.first >= base.first - r && k.first <= base.first + r && k.second >= base.second - r &&
         k.second <= base.second + r;
}

void TurnField::pushTurn(const WorldPoint2 &at, double turnDeg, int rung)
{
  wx_.push_back(at.x);
  wy_.push_back(at.y);
  deg_.push_back(turnDeg);
  rung_.push_back(rung);
  double shallow = 0.0;
  double deep = 0.0;
  if (rung >= 0)
  {
    const auto r = static_cast<std::size_t>(rung);
    shallow = breaks_.reachM(r, r > 0 ? r - 1 : r, at); // reachM returns 0 for a rung reaching itself
    deep = breaks_.reachM(r, r + 1, at);
  }
  reachShallow_.push_back(shallow > 0.0 ? shallow : fallbackR_);
  reachDeep_.push_back(deep > 0.0 ? deep : fallbackR_);
  const double maxReach = std::max({reachShallow_.back(), reachDeep_.back(), fallbackR_});
  reachMax_.push_back(maxReach);
  maxRadius_ = std::max(maxRadius_, maxReach);
  buckets_.emplace_back(1, deg_.size() - 1);
  keys_.emplace_back(static_cast<std::int64_t>(std::floor(at.x / cell_)),
                     static_cast<std::int64_t>(std::floor(at.y / cell_)));
}

void TurnField::appendPolylineTurns(const std::vector<Point> &poly, const Quantizer &quant, int rung)
{
  for (std::size_t i = 1; i + 1 < poly.size(); ++i)
  {
    const double t = std::fabs(turnSigned(poly[i - 1], poly[i], poly[i + 1])) * 180.0 / kPi;
    if (t <= kTurnNoiseDeg)
    {
      continue;
    }
    pushTurn(WorldPoint2{quant.toWorldX(poly[i].x), quant.toWorldY(poly[i].y)}, t, rung);
  }
}

bool TurnField::vertexRadius(std::size_t idx, const IsoStrip &strip, double overrideR, double &radiusM) const
{
  if (overrideR > 0.0)
  {
    radiusM = overrideR;
    return true;
  }
  const int rung = rung_[idx];
  if (!strip.valid() || rung < 0)
  {
    radiusM = std::max(reachMax_[idx], 1e-9); // no strip at hand: the vertex's own larger reach
    return true;
  }
  const auto r = static_cast<std::size_t>(rung);
  if (r == strip.shallow)
  {
    radiusM = std::max(reachDeep_[idx], 1e-9);
    return true;
  }
  if (r == strip.deep)
  {
    radiusM = std::max(reachShallow_[idx], 1e-9);
    return true;
  }
  return false; // a source turn of another depth band is not evidence for this strip
}

double TurnField::sumWithinStrip(double wx, double wy, const IsoStrip &strip, double capM, double overrideR) const
{
  double sum = 0.0;
  if (deg_.empty() || capM <= 0.0)
  {
    return sum;
  }
  const auto base = std::make_pair(static_cast<std::int64_t>(std::floor(wx / cell_)),
                                   static_cast<std::int64_t>(std::floor(wy / cell_)));
  const std::int64_t r = static_cast<std::int64_t>(std::ceil(capM / cell_));
  for (std::size_t b = 0; b < keys_.size(); ++b) // bucket count is small; deterministic scan
  {
    if (!inBucketBox(keys_[b], base, r))
    {
      continue;
    }
    sum += bucketSum(b, WorldPoint2{wx, wy}, strip, capM, overrideR);
  }
  return sum;
}

double TurnField::bucketSum(std::size_t bucket, const WorldPoint2 &q, const IsoStrip &strip, double capM,
                            double overrideR) const
{
  double sum = 0.0;
  for (const std::size_t idx : buckets_[bucket])
  {
    double radius = 0.0;
    if (!vertexRadius(idx, strip, overrideR, radius))
    {
      continue;
    }
    const double d = std::hypot(wx_[idx] - q.x, wy_[idx] - q.y);
    if (d <= capM)
    {
      sum += deg_[idx] * std::exp(-d / radius);
    }
  }
  return sum;
}

// Resolved audit context: params with allowR defaulted, the source-turn field (built only when an
// allowance is requested) and the charted sharp corners.
struct AuditCtx
{
  KinkAuditParams params;
  TurnField turns;
  std::vector<std::array<double, 2>> corners;
};

AuditCtx initCtx(const SparseChart &chart, const Quantizer &quant, const KinkAuditParams &params)
{
  AuditCtx cx;
  cx.params = params;
  if (cx.params.allowA > 0.0)
  {
    cx.turns.build(chart, quant, std::max(10.0, 0.5 * medianContourLinkM(chart, quant)));
  }
  cx.corners = sourceCorners(chart, quant);
  return cx;
}

// Tension stat of one free interior edge, or nothing when the edge is smooth / flat-sided /
// fully inside the source-turning allowance.
std::optional<KinkEdgeStat> edgeStat(const AuditCtx &cx, const TinField &tin, const Quantizer &quant,
                                     const std::pair<int, int> &key, const std::array<int, 3> &faces)
{
  const EdgeGeom g = edgeGeom(tin, quant, key, faces);
  if (g.dzM <= 0.0 || g.dM <= 0.0 || g.phi <= 0.0)
  {
    return std::nullopt;
  }
  const double phi = allowedPhi(cx.turns, g, cx.params.allowA, cx.params.allowR);
  if (phi <= 0.0)
  {
    return std::nullopt; // within the source's own turning allowance
  }
  const double cd = nearestCornerM(cx.corners, g.mx, g.my);
  return KinkEdgeStat{key.first, key.second, g.dzM * phi / g.dM, g.phiDeg, g.dzM, g.dM, cd};
}

KinkAuditResult kinkAudit(const TinField &tin, const Quantizer &quant, const SparseChart &chart,
                          const KinkAuditParams &params)
{
  const AuditCtx cx = initCtx(chart, quant, params);
  CardSet cs = initCards(chart);
  KinkAuditResult res;
  for (const auto &[key, faces] : freeEdges(tin))
  {
    if (faces[2] != 2)
    {
      continue; // boundary (one face) or non-manifold
    }
    const std::optional<KinkEdgeStat> st = edgeStat(cx, tin, quant, key, faces);
    if (!st.has_value())
    {
      continue;
    }
    ++res.kinked;
    res.energy += st->tau;
    res.maxTau = std::max(res.maxTau, st->tau);
    bumpCards(std::min(tin.depth[static_cast<std::size_t>(key.first)], tin.depth[static_cast<std::size_t>(key.second)]),
              std::max(tin.depth[static_cast<std::size_t>(key.first)], tin.depth[static_cast<std::size_t>(key.second)]),
              st->phiDeg, st->cornerM < 0.0 || st->cornerM > cx.params.cornerM, cs);
    keepWorst(res.worst, cx.params.worstMax, *st);
  }
  finalizeCards(cs, res);
  return res;
}

} // namespace leadline
