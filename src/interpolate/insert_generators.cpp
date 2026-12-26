#include "interpolate/insert_generators.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "chart_ops.h"
#include "geomorph/contour_graph.h"
#include "geomorph/segment_index.h"
#include "interpolate/closed_contour_guide.h"
#include "interpolate/depare_index.h"
#include "interpolate/hormann_profile.h"
#include "interpolate/sample.h"
#include "interpolate/source_spacing.h"
#include "interpolate/strip_common.h"
#include "predicates.h"
#include "tin_face.h"

namespace leadline
{

using strip_detail::Bracket;
using strip_detail::findLevelIndex;
using strip_detail::flatBracket;
using strip_detail::kBracketEps;
using strip_detail::medianLinkM;
using strip_detail::medianSoundingSpacingM;
using strip_detail::stripWidthM;
using strip_detail::triMeanEdgeM;

// World-metre normalized cross-strip coordinate u = d(i1) / (d(i1) + d(i2)), or -1 if unavailable.
double worldStripU(const LevelLines &ll, int i1, int i2, const Point &p, const Quantizer &q)
{
  std::array<double, 2> q1{};
  std::array<double, 2> q2{};
  const std::array<double, 2> pg{static_cast<double>(p.x), static_cast<double>(p.y)};
  if (!ll.nearestOnRung(i1, pg, q1) || !ll.nearestOnRung(i2, pg, q2))
  {
    return -1.0;
  }
  const double d1 = strip_detail::worldLen(q, pg[0] - q1[0], pg[1] - q1[1]);
  const double d2 = strip_detail::worldLen(q, pg[0] - q2[0], pg[1] - q2[1]);
  return d1 + d2 > 0.0 ? d1 / (d1 + d2) : -1.0;
}

double medianLogPower(const std::vector<PowerSample> &samples)
{
  if (samples.size() < 5)
  {
    return 0.0;
  }
  std::vector<double> vals;
  vals.reserve(samples.size());
  for (const PowerSample &sp : samples)
  {
    vals.push_back(sp.logP);
  }
  std::nth_element(vals.begin(), vals.begin() + static_cast<std::ptrdiff_t>(vals.size() / 2), vals.end());
  return std::clamp(vals[vals.size() / 2], std::log(0.35), std::log(2.5));
}

std::vector<StripPowerCal> buildPowerCal(const SparseChart &chart, const LevelLines &ll, const Quantizer &q)
{
  const std::size_t nStrips = ll.levels.size() > 1 ? ll.levels.size() - 1 : 0;
  std::vector<StripPowerCal> out(nStrips);
  for (const Sounding &s : chart.soundings)
  {
    const int i1 = s.role == SoundingRole::Cartographic ? rungPairAt(ll, s.depth) : -1;
    if (i1 < 0 || static_cast<std::size_t>(i1) >= nStrips)
    {
      continue;
    }
    const double l1 = ll.levels[static_cast<std::size_t>(i1)];
    const double l2 = ll.levels[static_cast<std::size_t>(i1 + 1)];
    const double t = l2 > l1 ? (s.depth - l1) / (l2 - l1) : -1.0;
    const double u = worldStripU(ll, i1, i1 + 1, s.pos, q);
    if (u > 0.05 && u < 0.95 && t > 0.05 && t < 0.95)
    {
      const double p = std::clamp(std::log(t) / std::log(u), 0.25, 3.0);
      out[static_cast<std::size_t>(i1)].samples.push_back(
          PowerSample{q.toWorldX(s.pos.x), q.toWorldY(s.pos.y), std::log(p), u, t});
    }
  }
  for (StripPowerCal &cal : out)
  {
    cal.medianLogP = medianLogPower(cal.samples);
  }
  return out;
}

// Chart-side context every proposal reads. Built once per run.
struct ChartEvidence::State
{
  const SparseChart &chart;
  LevelLines ll; // chart ladder: stitched lines + per-rung R-trees
  Quantizer quant;
  SchedulerParams params;
  double linkM;                                 // median contour link (world m)
  double sndSpacingM;                           // median cartographic sounding spacing (world m)
  std::shared_ptr<const SourceSpacing> spacing; // #231 --sched-local-scale: local source spacing, else null
  strip_detail::SoundingGrid soundings;
  std::optional<DepareIndex> depare;
  std::vector<StripPowerCal> powerCal;
  EvidenceStats stats;
  bool pocketScanned = false;
  std::vector<ClosedPocketSeed> pockets;

  State(const SparseChart &chart_, const CdtInput &in, const SchedulerParams &p)
      : chart(chart_), ll(buildLevelLines(chart_)), quant(chart_.scaleX, chart_.scaleY, chart_.originX, chart_.originY),
        params(p), linkM(medianLinkM(scaleInput(chart_, in), quant)),
        sndSpacingM(medianSoundingSpacingM(chart.soundings, quant)),
        soundings(chart.soundings, quant, std::max(1.0, std::max(linkM, 0.25 * sndSpacingM))),
        depare(
            [&]() -> std::optional<DepareIndex>
            {
              const std::vector<DeparePolygon> filtered = filterRedundantDepare(chart);
              return filtered.empty() ? std::nullopt : std::optional<DepareIndex>(DepareIndex(filtered, quant, 100.0));
            }()),
        powerCal(p.profileSpanning ? buildPowerCal(chart, ll, quant) : std::vector<StripPowerCal>{})
  {
    if (p.localSourceScale)
    {
      spacing = buildSourceSpacing(chart_);
    }
  }

  // The link scale at p: the source chart's local spacing under --sched-local-scale, else the global link.
  [[nodiscard]] double linkAt(const Point &p) const { return spacing ? spacing->atM(p) : linkM; }
};

namespace
{

// The live face as the metric sees it: identity, local chart scale and resolution score.
struct Need
{
  Point p;
  double widthM = 0.0; // between the bracketing rungs, 0.0 when they give no width here
  double gapM = 0.0;   // depth gap of the bracketing rungs
  double meanEdgeM = 0.0;
  double ratio = 0.0; // resolution score
};

Proposal refusedAt(const Point &p, RejectReason reason)
{
  Proposal out;
  out.refusedAt = p;
  out.refusal = reason;
  return out;
}

Proposal proposalOf(const InsertCandidate &cand)
{
  Proposal out;
  out.candidate = cand;
  return out;
}

// Need of one face at an explicit interior point. i1 < 0 = no bracketing pair.
std::optional<Need> measureNeedAt(const ChartEvidence::State &s, const P1Triangle &tri, int i1, int i2, const Point &p)
{
  if (!strictlyInsideTriangle(tri.a, tri.b, tri.c, p))
  {
    return std::nullopt;
  }
  Need need;
  need.p = p;
  if (i1 >= 0)
  {
    need.widthM = stripWidthM(s.ll, i1, i2, p, s.quant);
    need.gapM = s.ll.levels[static_cast<std::size_t>(i2)] - s.ll.levels[static_cast<std::size_t>(i1)];
  }
  need.meanEdgeM = triMeanEdgeM(tri.a, tri.b, tri.c, s.quant);
  need.ratio = oversizeRatio(need.meanEdgeM, need.widthM, s.linkAt(p), s.params);
  return need;
}

// Need of one face: its integer centroid, strictly inside. i1 < 0 = no bracketing pair.
std::optional<Need> measureNeed(const ChartEvidence::State &s, const P1Triangle &tri, int i1, int i2)
{
  return measureNeedAt(s, tri, i1, i2, centroid(tri));
}

// Candidate shell both sources fill: owner identity, metric payload and spacing. Height is the source's.
InsertCandidate startCandidate(const ChartEvidence::State &s, const LiveCdt &tin, int face, const Need &need)
{
  InsertCandidate cand;
  cand.kind = InsertKind::CoarseFace;
  cand.owner = face;
  cand.ownerVersion = tin.version(face);
  cand.point.p = need.p;
  cand.priority = need.ratio;
  cand.meanEdgeM = need.meanEdgeM;
  cand.targetM = localTargetM(need.widthM, s.linkAt(need.p), s.params);
  cand.spacingM = localSpacingM(need.widthM, s.linkAt(need.p), s.params);
  if (s.sndSpacingM > 0.0)
  {
    // In an open rung bracket the contour-to-contour width is regional, not the width of the local
    // sounding-bearing feature. The charted sounding scatter is the finer available resolution scale there.
    cand.spacingM = std::min(cand.spacingM, s.params.spacingLinkFactor * s.sndSpacingM);
  }
  return cand;
}

// Local power exponent p(x,y) by Shepard IDW over strip calibration soundings, regularized to the strip median.
double localPowerAtImpl(const StripPowerCal &cal, double wx, double wy, double widthM)
{
  const double rad = std::max(2.0 * widthM, 2000.0);
  double wSum = 1.0;
  double lpSum = cal.medianLogP;
  for (const PowerSample &sp : cal.samples)
  {
    const double d = std::hypot(wx - sp.wx, wy - sp.wy);
    if (d < rad)
    {
      const double t = 1.0 - d / rad;
      const double w = t * t;
      wSum += w;
      lpSum += w * sp.logP;
    }
  }
  return std::clamp(std::exp(lpSum / wSum), 0.35, 2.5);
}

struct WarpControl
{
  double u = 0.0;
  double r = 0.0;
  double distM = 0.0;
  std::size_t index = 0;
};

struct WarpSelection
{
  std::vector<WarpControl> controls;
  int conflicts = 0;
};

bool controlsConflict(const WarpControl &a, const WarpControl &b)
{
  constexpr double eps = 1e-9;
  if (std::abs(a.u - b.u) <= eps)
  {
    return std::abs(a.r - b.r) > eps;
  }
  return (a.u < b.u && a.r > b.r + eps) || (a.u > b.u && a.r < b.r - eps);
}

bool conflictsWithAccepted(const std::vector<WarpControl> &accepted, const WarpControl &c)
{
  for (const WarpControl &a : accepted)
  {
    if (controlsConflict(a, c))
    {
      return true;
    }
  }
  return false;
}

// Nearest-first consistent subset: local evidence defines the slope-line profile; a farther control that
// cannot be monotone with already accepted nearer controls belongs to another local line/morphology.
WarpSelection selectWarpControls(const StripPowerCal &cal, const StripPowerQuery &query, double power, double radiusM)
{
  std::vector<WarpControl> ordered;
  for (std::size_t i = 0; i < cal.samples.size(); ++i)
  {
    const PowerSample &sp = cal.samples[i];
    const double d = std::hypot(query.wx - sp.wx, query.wy - sp.wy);
    if (d <= radiusM)
    {
      ordered.push_back(WarpControl{sp.u, std::pow(sp.t, 1.0 / power), d, i});
    }
  }
  std::sort(ordered.begin(), ordered.end(), [](const WarpControl &a, const WarpControl &b)
            { return a.distM != b.distM ? a.distM < b.distM : a.index < b.index; });
  WarpSelection out;
  for (const WarpControl &c : ordered)
  {
    if (conflictsWithAccepted(out.controls, c))
    {
      ++out.conflicts;
    }
    else
    {
      out.controls.push_back(c);
    }
  }
  std::sort(out.controls.begin(), out.controls.end(),
            [](const WarpControl &a, const WarpControl &b) { return a.u != b.u ? a.u < b.u : a.index < b.index; });
  return out;
}

double warpCoordinateAt(const std::vector<WarpControl> &controls, double u)
{
  double pu = 0.0;
  double pr = 0.0;
  for (const WarpControl &c : controls)
  {
    if (u <= c.u)
    {
      const double a = c.u - pu > 1e-12 ? (u - pu) / (c.u - pu) : 0.0;
      return pr + a * (c.r - pr);
    }
    pu = c.u;
    pr = c.r;
  }
  const double a = 1.0 - pu > 1e-12 ? (u - pu) / (1.0 - pu) : 1.0;
  return pr + a * (1.0 - pr);
}

// Weight of the strip profile relative to P1: 0 near charted soundings (so soundings stay undisturbed),
// ramping smoothly to 1 in sounding-sparse spans where P1 has no interior evidence.
double soundingBlendAlpha(const ChartEvidence::State &s, const Point &p, double widthM)
{
  if (s.soundings.empty())
  {
    return 1.0;
  }
  const double rLo = std::max(0.25 * widthM, 200.0);
  const double rHi = std::max(0.75 * widthM, 500.0);
  const double dSnd = s.soundings.nearestWithinM(p, rHi);
  if (dSnd >= rHi)
  {
    return 1.0;
  }
  return dSnd <= rLo ? 0.0 : (dSnd - rLo) / (rHi - rLo);
}

// Tighten [lo, hi] by the containing DEPARE range; returns false when DEPARE is strictly disjoint
// (the point lies on the other side of a bounding contour, so this strip's profile must not apply).
bool clampStripDepare(const ChartEvidence::State &s, const Point &p, double &lo, double &hi)
{
  const std::optional<DepareRange> area = s.depare.has_value() ? s.depare->containing(p) : std::nullopt;
  if (!area.has_value())
  {
    return true;
  }
  if (area->zmin >= hi || area->zmax <= lo)
  {
    return false;
  }
  lo = std::max(lo, area->zmin);
  hi = std::min(hi, area->zmax);
  return lo < hi;
}

struct CoarseFaceCtx
{
  ChartEvidence::State &s;
  const LiveCdt &tin;
  int face = -1;
  const P1Triangle &tri;
  int rung = -1;
};

struct SpanHeight
{
  double z = 0.0;
  bool warped = false;
};

// Calibrated 2D strip-profile height of one spanning coarse face at p, clamped inside [l1, l2]. The
// face must span its rung pair; nullopt leaves the caller on the barycentric P1 height.
std::optional<SpanHeight> spanProfileHeight(const CoarseFaceCtx &c, const Need &need, const Point &p, double zP1)
{
  const ChartEvidence::State &s = c.s;
  if (!s.params.profileSpanning || static_cast<std::size_t>(c.rung) >= s.powerCal.size())
  {
    return std::nullopt;
  }
  const double l1 = s.ll.levels[static_cast<std::size_t>(c.rung)];
  const double l2 = s.ll.levels[static_cast<std::size_t>(c.rung + 1)];
  if (std::min({c.tri.za, c.tri.zb, c.tri.zc}) < l1 || std::max({c.tri.za, c.tri.zb, c.tri.zc}) > l2)
  {
    return std::nullopt;
  }
  const double u = worldStripU(s.ll, c.rung, c.rung + 1, p, s.quant);
  const double eps = kBracketEps * (l2 - l1);
  double lo = l1 + eps;
  double hi = l2 - eps;
  if (u <= 0.0 || u >= 1.0 || !clampStripDepare(s, p, lo, hi))
  {
    return std::nullopt;
  }
  const StripPowerQuery q{s.quant.toWorldX(p.x), s.quant.toWorldY(p.y), u, need.widthM, s.sndSpacingM, l1, l2};
  const StripWarpResult profile = stripPowerWarpAt(s.powerCal[static_cast<std::size_t>(c.rung)], q, s.params);
  const double alpha = soundingBlendAlpha(s, p, need.widthM);
  return SpanHeight{std::clamp((1.0 - alpha) * zP1 + alpha * profile.z, lo, hi), profile.warped};
}

void applyProfileSpanHeight(const CoarseFaceCtx &c, const Need &need, InsertCandidate &cand)
{
  const double zP1 = cand.point.z;
  const std::optional<SpanHeight> span = spanProfileHeight(c, need, cand.point.p, zP1);
  if (!span.has_value())
  {
    return;
  }
  cand.bracketLo = c.s.ll.levels[static_cast<std::size_t>(c.rung)];
  cand.bracketHi = c.s.ll.levels[static_cast<std::size_t>(c.rung + 1)];
  cand.point.z = span->z;
  cand.stripProfileHeight = cand.point.z != zP1;
  cand.stripWarpedHeight = span->warped && cand.stripProfileHeight;
  cand.benefitM = isobathDefectM2(cand.point.z - zP1, need.widthM, need.gapM, need.meanEdgeM);
}

InsertCandidate finishCoarse(const CoarseFaceCtx &c, const Need &need)
{
  InsertCandidate cand = startCandidate(c.s, c.tin, c.face, need);
  cand.bracketLo = std::min({c.tri.za, c.tri.zb, c.tri.zc});
  cand.bracketHi = std::max({c.tri.za, c.tri.zb, c.tri.zc});
  cand.point.z = std::clamp(baryDepth(c.tri, cand.point.p), cand.bracketLo, cand.bracketHi);
  applyProfileSpanHeight(c, need, cand);
  return cand;
}

// CoarseFace: a face coarser than its local target, including an oversized flat shelf face whose flatness
// may be an artifact of missing degrees of freedom. Base height is barycentric P1 of the live
// face. In the product allocation path `profileSpanning` replaces it with the sounding-calibrated Dean
// strip-profile height inside the charted rung bracket and the candidate carries nonzero isobath-defect
// benefit; with the control disabled it remains coplanar and benefit 0. Only faces whose P1 read falls
// between two charted rungs, with a width there, qualify: deeper than the last contour or shallower than
// the first there is no charted local scale, hence no measurable need.
Proposal proposeCoarse(ChartEvidence::State &s, const LiveCdt &tin, int face)
{
  const P1Triangle tri = tin.faceP1(face);
  const Point p = centroid(tri);
  if (triMeanEdgeM(tri.a, tri.b, tri.c, s.quant) <= s.params.targetLinkFactor * s.linkAt(p))
  {
    return Proposal{};
  }
  const int i1 = rungPairAt(s.ll, baryDepth(tri, p));
  const std::optional<Need> need = i1 >= 0 ? measureNeed(s, tri, i1, i1 + 1) : std::nullopt;
  if (!need.has_value() || need->widthM <= 0.0 || need->ratio <= 1.0)
  {
    return Proposal{};
  }
  const CoarseFaceCtx ctx{s, tin, face, tri, i1};
  return proposalOf(finishCoarse(ctx, *need));
}

// One strip bracket as a profile query: raw Hormann height between its rungs — rational-Hermite C1
// where both outer rungs exist, linear eq. 2 elsewhere (the strip path's auto-C1 rule).
class StripProfile
{
public:
  StripProfile(const LevelLines &ll, const Bracket &b)
      : ll_(ll), l1_(b.l1), l2_(b.l2), c1_(b.i1 > 0 && b.i2 + 1 < static_cast<int>(ll.levels.size()))
  {
  }

  [[nodiscard]] double l1() const { return l1_; }
  [[nodiscard]] double l2() const { return l2_; }

  // NaN when the profile has no honest sample at p.
  [[nodiscard]] double rawAt(const Point &p) const
  {
    const HormannSample hs = hormannAt(ll_, {static_cast<double>(p.x), static_cast<double>(p.y)}, l1_, l2_);
    return hs.ok ? hormannPrior(hs, c1_, false) : std::numeric_limits<double>::quiet_NaN();
  }

private:
  const LevelLines &ll_;
  double l1_;
  double l2_;
  bool c1_;
};

// #150 contradiction guard: a charted sounding within max(0.5 x width, median sounding spacing) of p
// disagrees with the strip prior there by more than theta x bracket. Inserting the prior anyway is
// what stamps confetti bullseyes around SOUNDG, so the need is refused.
bool contradicts(const ChartEvidence::State &s, const Bracket &b, const StripProfile &profile, const Point &p)
{
  if (s.params.soundingGuardTheta >= 1.0 || s.soundings.empty() || b.widthM <= 0.0)
  {
    return false;
  }
  std::vector<strip_detail::SoundingEntry> near;
  s.soundings.collectWithin(p, std::max(0.5 * b.widthM, s.sndSpacingM), near);
  const double gap = profile.l2() - profile.l1();
  for (const strip_detail::SoundingEntry &e : near)
  {
    const double prior = profile.rawAt(e.pos);
    if (std::isfinite(prior) && std::abs(e.depth - prior) > s.params.soundingGuardTheta * gap)
    {
      return true;
    }
  }
  return false;
}

// DEPARE only ever tightens: intersect [lo, hi] with the containing area's [DRVAL1, DRVAL2]. A
// DISJOINT area is contradictory chart data and leaves the bracket alone (counted, not applied).
void tightenWithDepare(ChartEvidence::State &s, const Point &p, double &lo, double &hi)
{
  const std::optional<DepareRange> area = s.depare.has_value() ? s.depare->containing(p) : std::nullopt;
  if (!area.has_value())
  {
    return;
  }
  if (area->zmin > hi || area->zmax < lo)
  {
    ++s.stats.depareDisjoint;
    return;
  }
  lo = std::max(lo, area->zmin);
  hi = std::min(hi, area->zmax);
}

// Raw profile sample clamped strictly inside the strip bracket, then into [lo, hi]. Samples outside
// the bracket are counted before the safety clamp (the invariant target stays 0), so is a DEPARE clamp.
double clampedProfile(ChartEvidence::State &s, const StripProfile &profile, double raw, double lo, double hi)
{
  if (raw < profile.l1() || raw > profile.l2())
  {
    ++s.stats.bracketViolations;
  }
  const double eps = kBracketEps * (profile.l2() - profile.l1());
  const double z = std::clamp(raw, profile.l1() + eps, profile.l2() - eps);
  if (z < lo || z > hi)
  {
    ++s.stats.depareClamped;
    return std::clamp(z, lo, hi);
  }
  return z;
}

// Height evidence of a flat ear on `rungLevel`: the strip profile clamped strictly inside its
// bracket. A height that collapses back onto the ear's own rung is no evidence: refuse it.
RejectReason earHeight(ChartEvidence::State &s, const Bracket &b, double rungLevel, InsertCandidate &cand)
{
  const StripProfile profile(s.ll, b);
  const double raw = profile.rawAt(cand.point.p);
  if (std::isnan(raw))
  {
    return RejectReason::NoHeight;
  }
  double lo = b.l1;
  double hi = b.l2;
  tightenWithDepare(s, cand.point.p, lo, hi);
  const double z = clampedProfile(s, profile, raw, lo, hi);
  if (std::abs(z - rungLevel) <= 2.0 * kBracketEps * (b.l2 - b.l1))
  {
    return RejectReason::Bracket;
  }
  if (contradicts(s, b, profile, cand.point.p))
  {
    return RejectReason::SoundingGuard;
  }
  cand.point.z = z;
  cand.bracketLo = lo;
  cand.bracketHi = hi;
  return RejectReason::None;
}

// Polarity bracket of a flat pocket at `rung`: deeper-or-shallower evidence across its free edges.
Bracket earBracket(const LiveCdt &tin, int face, const std::vector<double> &levels, int rung)
{
  const double level = levels[static_cast<std::size_t>(rung)];
  strip_detail::PocketEvidence ev;
  for (int k = 0; k < 3; ++k)
  {
    const int apex = tin.edgeFree(face, k) ? tin.apexAcross(face, k) : -1;
    if (apex >= 0)
    {
      ev.deeper = ev.deeper || tin.depth(apex) > level;
      ev.shallower = ev.shallower || tin.depth(apex) < level;
    }
  }
  return flatBracket(rung, ev, levels);
}

// Rung of a flat face whose depth is a ladder level, -1 when the face is not flat or off the ladder.
int flatRung(const ChartEvidence::State &s, const LiveCdt &tin, int face)
{
  const P1Triangle tri = tin.faceP1(face);
  if (tri.za != tri.zb || tri.zb != tri.zc)
  {
    return -1;
  }
  return findLevelIndex(s.ll.levels, tri.za);
}

// The ear's candidate: height from the strip profile, benefit from the isobath defect it removes.
Proposal earCandidate(ChartEvidence::State &s, const LiveCdt &tin, int face, const Need &need, const Bracket &b)
{
  const double level = tin.faceP1(face).za;
  InsertCandidate cand = startCandidate(s, tin, face, need);
  cand.kind = InsertKind::FlatEar;
  Bracket measured = b;
  measured.widthM = need.widthM;
  const RejectReason refusal = earHeight(s, measured, level, cand);
  if (refusal != RejectReason::None)
  {
    return refusedAt(cand.point.p, refusal);
  }
  cand.benefitM = isobathDefectM2(cand.point.z - level, need.widthM, need.gapM, need.meanEdgeM);
  return proposalOf(cand);
}

// FlatEar: a flat face on a ladder rung whose pocket opens toward a neighbouring rung. Height = strip
// profile of that rung pair, so the surface bends into the bend instead of bridging flat across it.
// The benefit is the isobath-error area the bending removes; no size gate, as in the strip path.
Proposal proposeEar(ChartEvidence::State &s, const LiveCdt &tin, int face)
{
  const int rung = flatRung(s, tin, face);
  if (rung < 0)
  {
    return Proposal{};
  }
  const Bracket b = earBracket(tin, face, s.ll.levels, rung);
  if (!b.ok)
  {
    return Proposal{};
  }
  const std::optional<Need> need = measureNeed(s, tin.faceP1(face), b.i1, b.i2);
  if (!need.has_value())
  {
    return Proposal{};
  }
  if (need->widthM <= 0.0)
  {
    return refusedAt(need->p, RejectReason::NoScale); // a need the chart gives no local scale to score
  }
  return earCandidate(s, tin, face, *need, b);
}

bool onSegmentExact(Point a, Point b, Point p)
{
  if (orient2d(a, b, p) != 0)
  {
    return false;
  }
  return p.x >= std::min(a.x, b.x) && p.x <= std::max(a.x, b.x) && p.y >= std::min(a.y, b.y) &&
         p.y <= std::max(a.y, b.y);
}

// Exact even-odd containment for one integer closed ring; boundary itself is outside for seed selection.
bool pointInRingExact(const std::vector<Point> &ring, Point p)
{
  bool inside = false;
  for (std::size_t i = 0, j = ring.size() - 1; i < ring.size(); j = i++)
  {
    const Point a = ring[i];
    const Point b = ring[j];
    if (onSegmentExact(a, b, p))
    {
      return false;
    }
    if ((a.y > p.y) == (b.y > p.y))
    {
      continue;
    }
    const __int128 den = static_cast<__int128>(b.y) - a.y;
    const __int128 lhs = (static_cast<__int128>(p.x) - a.x) * den;
    const __int128 rhs = (static_cast<__int128>(p.y) - a.y) * (static_cast<__int128>(b.x) - a.x);
    if ((den > 0 && lhs < rhs) || (den < 0 && lhs > rhs))
    {
      inside = !inside;
    }
  }
  return inside;
}

std::vector<Segment> segmentsOfRing(const std::vector<Point> &ring)
{
  std::vector<Segment> out;
  for (std::size_t i = 0; i < ring.size(); ++i)
  {
    out.push_back(Segment{ring[i], ring[(i + 1) % ring.size()]});
  }
  return out;
}

double distanceToRingM(const SegmentIndex &index, const Quantizer &q, Point p)
{
  std::array<double, 2> near{};
  if (!index.nearest({static_cast<double>(p.x), static_cast<double>(p.y)}, near))
  {
    return 0.0;
  }
  return strip_detail::worldLen(q, static_cast<double>(p.x) - near[0], static_cast<double>(p.y) - near[1]);
}

struct InteriorPoint
{
  Point p;
  int face = -1;
  double distM = 0.0;
  double meanEdgeM = 0.0;
};

std::optional<InteriorPoint> ringCentroidPoint(const LiveCdt &tin, const std::vector<Point> &ring,
                                               const SegmentIndex &index, const Quantizer &q)
{
  long double x = 0.0;
  long double y = 0.0;
  for (const Point &p : ring)
  {
    x += static_cast<long double>(p.x);
    y += static_cast<long double>(p.y);
  }
  const Point c{static_cast<std::int64_t>(std::llround(x / static_cast<long double>(ring.size()))),
                static_cast<std::int64_t>(std::llround(y / static_cast<long double>(ring.size())))};
  if (!pointInRingExact(ring, c))
  {
    return std::nullopt;
  }
  for (int face = 0; face < tin.faceCount(); ++face)
  {
    const P1Triangle tri = tin.faceP1(face);
    if (strictlyInsideTriangle(tri.a, tri.b, tri.c, c))
    {
      return InteriorPoint{c, face, distanceToRingM(index, q, c), triMeanEdgeM(tri.a, tri.b, tri.c, q)};
    }
  }
  return std::nullopt;
}

std::vector<InteriorPoint> interiorFacePoints(const LiveCdt &tin, const std::vector<Point> &ring,
                                              const SegmentIndex &index, const Quantizer &q)
{
  std::vector<InteriorPoint> out;
  for (int face = 0; face < tin.faceCount(); ++face)
  {
    const P1Triangle tri = tin.faceP1(face);
    const Point p = centroid(tri);
    if (strictlyInsideTriangle(tri.a, tri.b, tri.c, p) && pointInRingExact(ring, p))
    {
      out.push_back(InteriorPoint{p, face, distanceToRingM(index, q, p), triMeanEdgeM(tri.a, tri.b, tri.c, q)});
    }
  }
  return out;
}

std::vector<InteriorPoint> selectSeedPoints(std::vector<InteriorPoint> points, double spacingM, const Quantizer &q)
{
  std::sort(points.begin(), points.end(), [](const InteriorPoint &a, const InteriorPoint &b)
            { return a.distM != b.distM ? a.distM > b.distM : a.face < b.face; });
  std::vector<InteriorPoint> out;
  for (const InteriorPoint &p : points)
  {
    bool spaced = true;
    for (const InteriorPoint &t : out)
    {
      spaced = spaced && strip_detail::worldLen(q, p.p.x - t.p.x, p.p.y - t.p.y) >= spacingM;
    }
    if (spaced)
    {
      out.push_back(p);
    }
    if (out.size() >= 7)
    {
      break;
    }
  }
  return out;
}

double pocketGapM(const std::vector<double> &levels, double level, bool deeper)
{
  if (levels.size() < 2)
  {
    return 0.0;
  }
  std::vector<double> gaps;
  for (std::size_t i = 1; i < levels.size(); ++i)
  {
    gaps.push_back(levels[i] - levels[i - 1]);
  }
  std::sort(gaps.begin(), gaps.end());
  const int rung = findLevelIndex(levels, level);
  const int target = rung >= 0 ? rung + (deeper ? 1 : -1) : -1;
  return target >= 0 && target < static_cast<int>(levels.size())
             ? std::abs(levels[static_cast<std::size_t>(target)] - level)
             : gaps[gaps.size() / 2];
}

ClosedPocketSeed makePocketSeed(const ClosedContourRingDiagnostic &ring, const InteriorPoint &p, double maxDistM,
                                double widthM, double gapM)
{
  ClosedPocketSeed out;
  out.lineIndex = ring.lineIndex;
  out.level = ring.level;
  out.deeper = ring.medianExteriorSlope < 0.0;
  out.exteriorSlope = ring.medianExteriorSlope;
  out.point = p.p;
  out.distanceToRingM = p.distM;
  out.widthM = widthM;
  out.gapM = gapM;
  const double raw = closedContourContinuationDepth(ring.level, ring.medianExteriorSlope, p.distM, maxDistM);
  const double eps = std::max(1e-5, kBracketEps * gapM);
  out.bracketLo = out.deeper ? ring.level : ring.level - gapM;
  out.bracketHi = out.deeper ? ring.level + gapM : ring.level;
  out.z = out.deeper ? std::clamp(raw, out.bracketLo + eps, out.bracketHi - eps)
                     : std::clamp(raw, out.bracketLo + eps, out.bracketHi - eps);
  return out;
}

SegmentIndex ringIndex(const std::vector<Segment> &boundary)
{
  std::vector<std::pair<Point, Point>> pairs;
  for (const Segment &seg : boundary)
  {
    pairs.push_back({seg.a, seg.b});
  }
  SegmentIndex index;
  index.build(pairs);
  return index;
}

void appendPocketSeeds(ChartEvidence::State &s, const ClosedContourRingDiagnostic &ring,
                       std::vector<InteriorPoint> points, double maxDistM)
{
  const double widthM = 2.0 * maxDistM;
  const double spacingM = localSpacingM(widthM, s.linkM, s.params);
  const double gapM = pocketGapM(s.ll.levels, ring.level, ring.medianExteriorSlope < 0.0);
  if (gapM <= 0.0)
  {
    return;
  }
  for (const InteriorPoint &p : selectSeedPoints(std::move(points), spacingM, s.quant))
  {
    s.pockets.push_back(makePocketSeed(ring, p, maxDistM, widthM, gapM));
  }
}

void scanPocketRing(ChartEvidence::State &s, const LiveCdt &tin, const ClosedContourRingDiagnostic &ring,
                    const ContourLine &line)
{
  ++s.stats.closedPocketRings;
  const SegmentIndex index = ringIndex(segmentsOfRing(line.pts));
  std::vector<InteriorPoint> points = interiorFacePoints(tin, line.pts, index, s.quant);
  const std::optional<InteriorPoint> centre = ringCentroidPoint(tin, line.pts, index, s.quant);
  if (centre.has_value())
  {
    points.push_back(*centre);
  }
  double maxDistM = 0.0;
  for (const InteriorPoint &p : points)
  {
    maxDistM = std::max(maxDistM, p.distM);
  }
  if (maxDistM > 1e-6)
  {
    appendPocketSeeds(s, ring, points, maxDistM);
  }
}

void ensurePocketSeeds(ChartEvidence::State &s, const LiveCdt &tin)
{
  if (s.pocketScanned)
  {
    return;
  }
  s.pocketScanned = true;
  const TinField snapshot = tin.snapshot();
  const CdtInput &input = tin.input();
  const ClosedContourDiagnostics diag = diagnoseClosedContourGuidance(
      ClosedContourScan{&snapshot, &s.chart, &s.quant, &input, static_cast<int>(input.nodes.size())});
  const ContourGraph graph = buildContourGraph(s.chart);
  for (const ClosedContourRingDiagnostic &ring : diag.rings)
  {
    if (ring.reject == ClosedContourReject::NoFreeNodes && ring.lineIndex >= 0 &&
        static_cast<std::size_t>(ring.lineIndex) < graph.lines.size())
    {
      scanPocketRing(s, tin, ring, graph.lines[static_cast<std::size_t>(ring.lineIndex)]);
    }
  }
  s.stats.closedPocketSeeds = static_cast<int>(s.pockets.size());
}

Proposal proposePocket(ChartEvidence::State &s, const LiveCdt &tin, int face)
{
  ensurePocketSeeds(s, tin);
  const P1Triangle tri = tin.faceP1(face);
  for (const ClosedPocketSeed &seed : s.pockets)
  {
    if (!strictlyInsideTriangle(tri.a, tri.b, tri.c, seed.point))
    {
      continue;
    }
    InsertCandidate cand;
    cand.kind = InsertKind::ClosedPocket;
    cand.owner = face;
    cand.ownerVersion = tin.version(face);
    cand.point = InsertPoint{seed.point, seed.z};
    cand.bracketLo = seed.bracketLo;
    cand.bracketHi = seed.bracketHi;
    cand.meanEdgeM = triMeanEdgeM(tri.a, tri.b, tri.c, s.quant);
    const double seedLinkM = s.linkAt(seed.point);
    cand.targetM = localTargetM(seed.widthM, seedLinkM, s.params);
    cand.priority = oversizeRatio(cand.meanEdgeM, seed.widthM, seedLinkM, s.params);
    cand.spacingM = localSpacingM(seed.widthM, seedLinkM, s.params);
    cand.benefitM = isobathDefectM2(seed.z - seed.level, seed.widthM, seed.gapM, cand.meanEdgeM);
    return proposalOf(cand);
  }
  return Proposal{};
}

CoarseDiagnostic diagnoseCoarse(const ChartEvidence::State &s, const LiveCdt &tin, int face,
                                FaceEvidenceDiagnostic &out)
{
  const P1Triangle tri = tin.faceP1(face);
  if (out.meanEdgeM <= s.params.targetLinkFactor * s.linkAt(out.centroid))
  {
    return CoarseDiagnostic::WithinLinkTarget;
  }
  const int i1 = rungPairAt(s.ll, baryDepth(tri, out.centroid));
  if (i1 < 0)
  {
    return CoarseDiagnostic::NoRungPair;
  }
  const std::optional<Need> need = measureNeed(s, tri, i1, i1 + 1);
  if (!need.has_value())
  {
    return CoarseDiagnostic::NeedMeasureFailed;
  }
  out.coarseWidthM = need->widthM;
  out.coarseRatio = need->ratio;
  if (need->widthM <= 0.0)
  {
    return CoarseDiagnostic::NoWidth;
  }
  return need->ratio <= 1.0 ? CoarseDiagnostic::NotOversized : CoarseDiagnostic::CandidatePath;
}

EarDiagnostic diagnoseEar(const ChartEvidence::State &s, const LiveCdt &tin, int face, FaceEvidenceDiagnostic &out)
{
  out.earRung = flatRung(s, tin, face);
  if (out.earRung < 0)
  {
    return EarDiagnostic::NotFlatRung;
  }
  const Bracket b = earBracket(tin, face, s.ll.levels, out.earRung);
  out.earPolarity = b.ok;
  if (!b.ok)
  {
    return EarDiagnostic::NoPolarity;
  }
  const std::optional<Need> need = measureNeed(s, tin.faceP1(face), b.i1, b.i2);
  if (!need.has_value())
  {
    return EarDiagnostic::NeedMeasureFailed;
  }
  out.earWidthM = need->widthM;
  out.earRatio = need->ratio;
  return need->widthM <= 0.0 ? EarDiagnostic::NoScale : EarDiagnostic::CandidatePath;
}

} // namespace

const char *coarseDiagnosticName(CoarseDiagnostic outcome)
{
  switch (outcome)
  {
  case CoarseDiagnostic::CandidatePath:
    return "candidate_path";
  case CoarseDiagnostic::WithinLinkTarget:
    return "within_link_target";
  case CoarseDiagnostic::NoRungPair:
    return "no_rung_pair";
  case CoarseDiagnostic::NeedMeasureFailed:
    return "measure_need_failed";
  case CoarseDiagnostic::NoWidth:
    return "no_width";
  case CoarseDiagnostic::NotOversized:
    return "not_oversized";
  }
  return "unknown";
}

const char *earDiagnosticName(EarDiagnostic outcome)
{
  switch (outcome)
  {
  case EarDiagnostic::CandidatePath:
    return "candidate_path";
  case EarDiagnostic::NotFlatRung:
    return "not_flat_rung";
  case EarDiagnostic::NoPolarity:
    return "no_polarity";
  case EarDiagnostic::NeedMeasureFailed:
    return "measure_need_failed";
  case EarDiagnostic::NoScale:
    return "no_scale";
  }
  return "unknown";
}

ChartEvidence::ChartEvidence(const SparseChart &chart, const CdtInput &in, const SchedulerParams &params)
    : state_(std::make_shared<State>(chart, in, params))
{
}

std::vector<EvidenceSource> ChartEvidence::sources() const
{
  const std::shared_ptr<State> &state = state_;
  const auto coarse = [state](const LiveCdt &tin, int face, const CandidateGate &)
  { return proposeCoarse(*state, tin, face); };
  const auto ear = [state](const LiveCdt &tin, int face, const CandidateGate &)
  { return proposeEar(*state, tin, face); };
  const auto pocket = [state](const LiveCdt &tin, int face, const CandidateGate &)
  { return proposePocket(*state, tin, face); };
  // Specific shape evidence owns a flat face before the generic resolution fallback: coarse insertion
  // may subdivide flat shelves, but it must not preempt an ear or a closed-pocket seed on the same face.
  return std::vector<EvidenceSource>{EvidenceSource{InsertKind::FlatEar, ear},
                                     EvidenceSource{InsertKind::ClosedPocket, pocket},
                                     EvidenceSource{InsertKind::CoarseFace, coarse}};
}

const EvidenceStats &ChartEvidence::stats() const { return state_->stats; }

const std::vector<ClosedPocketSeed> &ChartEvidence::closedPocketSeeds() const { return state_->pockets; }

FaceEvidenceDiagnostic ChartEvidence::diagnoseFace(const LiveCdt &tin, int face) const
{
  FaceEvidenceDiagnostic out;
  const P1Triangle tri = tin.faceP1(face);
  out.centroid = centroid(tri);
  out.depth = baryDepth(tri, out.centroid);
  out.meanEdgeM = triMeanEdgeM(tri.a, tri.b, tri.c, state_->quant);
  out.flat = tri.za == tri.zb && tri.zb == tri.zc;
  out.coarse = diagnoseCoarse(*state_, tin, face, out);
  out.ear = diagnoseEar(*state_, tin, face, out);
  return out;
}

StripWarpResult stripPowerWarpAt(const StripPowerCal &cal, const StripPowerQuery &query, const SchedulerParams &params)
{
  StripWarpResult out;
  out.power = localPowerAtImpl(cal, query.wx, query.wy, query.widthM);
  out.r = std::clamp(query.u, 0.0, 1.0);
  out.z = query.l1 + (query.l2 - query.l1) * std::pow(out.r, out.power);
  if (!params.profileWarp || query.widthM <= 0.0 || query.u <= 0.0 || query.u >= 1.0)
  {
    return out;
  }
  const double scaleM = std::max(query.widthM, 2.0 * query.sndSpacingM);
  const double radiusM = params.profileWarpRadiusFactor * scaleM;
  if (radiusM <= 0.0)
  {
    return out;
  }
  const WarpSelection selection = selectWarpControls(cal, query, out.power, radiusM);
  out.controls = static_cast<int>(selection.controls.size());
  out.conflicts = selection.conflicts;
  if (selection.controls.empty())
  {
    return out;
  }
  out.r = std::clamp(warpCoordinateAt(selection.controls, query.u), 0.0, 1.0);
  out.z = query.l1 + (query.l2 - query.l1) * std::pow(out.r, out.power);
  out.warped = std::abs(out.r - query.u) > 1e-12;
  return out;
}

// Public measurement/shared entry point; the implementation stays beside the scheduler's calibration code.
double localPowerAt(const StripPowerCal &cal, double wx, double wy, double widthM)
{
  return localPowerAtImpl(cal, wx, wy, widthM);
}

} // namespace leadline
