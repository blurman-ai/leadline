#include "interpolate/insert_generators.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>
#include <utility>
#include <vector>

#include "interpolate/depare_index.h"
#include "interpolate/hormann_profile.h"
#include "interpolate/sample.h"
#include "interpolate/strip_common.h"
#include "predicates.h"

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

// One strip's sounding-calibrated power-law profile (Dean 1991, u^p, with Shepard IDW local p).
struct PowerSample
{
  double wx = 0.0;
  double wy = 0.0;
  double logP = 0.0;
};

struct StripPowerCal
{
  double medianLogP = 0.0;
  std::vector<PowerSample> samples;
};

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
          PowerSample{q.toWorldX(s.pos.x), q.toWorldY(s.pos.y), std::log(p)});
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
  LevelLines ll; // chart ladder: stitched lines + per-rung R-trees
  Quantizer quant;
  SchedulerParams params;
  double linkM;       // median contour link (world m)
  double sndSpacingM; // median cartographic sounding spacing (world m)
  strip_detail::SoundingGrid soundings;
  std::optional<DepareIndex> depare;
  std::vector<StripPowerCal> powerCal;
  EvidenceStats stats;

  State(const SparseChart &chart, const CdtInput &in, const SchedulerParams &p)
      : ll(buildLevelLines(chart)), quant(chart.scaleX, chart.scaleY, chart.originX, chart.originY), params(p),
        linkM(medianLinkM(in, quant)), sndSpacingM(medianSoundingSpacingM(chart.soundings, quant)),
        soundings(chart.soundings, quant, std::max(1.0, std::max(linkM, 0.25 * sndSpacingM))),
        depare(
            [&]() -> std::optional<DepareIndex>
            {
              const std::vector<DeparePolygon> filtered = filterRedundantDepare(chart);
              return filtered.empty() ? std::nullopt : std::optional<DepareIndex>(DepareIndex(filtered, quant, 100.0));
            }()),
        powerCal(p.profileSpanning ? buildPowerCal(chart, ll, quant) : std::vector<StripPowerCal>{})
  {
  }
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

// Need of one face: its integer centroid, strictly inside. i1 < 0 = no bracketing pair.
std::optional<Need> measureNeed(const ChartEvidence::State &s, const P1Triangle &tri, int i1, int i2)
{
  const Point p = centroid(tri);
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
  need.ratio = oversizeRatio(need.meanEdgeM, need.widthM, s.linkM, s.params);
  return need;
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
  cand.targetM = localTargetM(need.widthM, s.linkM, s.params);
  cand.spacingM = localSpacingM(need.widthM, s.linkM, s.params);
  return cand;
}

// Local power exponent p(x,y) by Shepard IDW over strip calibration soundings, regularized to the strip median.
double localPowerAt(const StripPowerCal &cal, double wx, double wy, double widthM)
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

// Apply calibrated 2D strip-profile height to a spanning coarse face inside [l1, l2].
void applyProfileSpanHeight(ChartEvidence::State &s, int i1, const P1Triangle &tri, const Need &need,
                            InsertCandidate &cand)
{
  const double l1 = s.ll.levels[static_cast<std::size_t>(i1)];
  const double l2 = s.ll.levels[static_cast<std::size_t>(i1 + 1)];
  if (std::min({tri.za, tri.zb, tri.zc}) < l1 || std::max({tri.za, tri.zb, tri.zc}) > l2)
  {
    return;
  }
  const double u = worldStripU(s.ll, i1, i1 + 1, cand.point.p, s.quant);
  const double eps = kBracketEps * (l2 - l1);
  double lo = l1 + eps;
  double hi = l2 - eps;
  if (u <= 0.0 || u >= 1.0 || !clampStripDepare(s, cand.point.p, lo, hi))
  {
    return;
  }
  const double pLoc = localPowerAt(s.powerCal[static_cast<std::size_t>(i1)], s.quant.toWorldX(cand.point.p.x),
                                   s.quant.toWorldY(cand.point.p.y), need.widthM);
  const double zProf = l1 + (l2 - l1) * std::pow(u, pLoc);
  const double alpha = soundingBlendAlpha(s, cand.point.p, need.widthM);
  const double zP1 = cand.point.z;
  cand.bracketLo = l1;
  cand.bracketHi = l2;
  cand.point.z = std::clamp((1.0 - alpha) * zP1 + alpha * zProf, lo, hi);
  cand.benefitM = isobathDefectM2(cand.point.z - zP1, need.widthM, need.gapM, need.meanEdgeM);
}

// CoarseFace: a non-flat face coarser than its local target. Height = barycentric P1 of the live face,
// so the candidate carries no height evidence of its own and its benefit is 0 (the split is coplanar;
// the Lawson flips it triggers still re-triangulate the ring — measured, see the task file). Only faces
// whose P1 read falls between two charted rungs, with a width there, qualify: deeper than the last
// contour or shallower than the first there is no charted local scale, hence no measurable need.
Proposal proposeCoarse(ChartEvidence::State &s, const LiveCdt &tin, int face)
{
  const P1Triangle tri = tin.faceP1(face);
  const Point p = centroid(tri);
  if ((tri.za == tri.zb && tri.zb == tri.zc) ||
      triMeanEdgeM(tri.a, tri.b, tri.c, s.quant) <= s.params.targetLinkFactor * s.linkM)
  {
    return Proposal{};
  }
  const int i1 = rungPairAt(s.ll, baryDepth(tri, p));
  const std::optional<Need> need = i1 >= 0 ? measureNeed(s, tri, i1, i1 + 1) : std::nullopt;
  if (!need.has_value() || need->widthM <= 0.0 || need->ratio <= 1.0)
  {
    return Proposal{};
  }
  InsertCandidate cand = startCandidate(s, tin, face, *need);
  cand.bracketLo = std::min({tri.za, tri.zb, tri.zc});
  cand.bracketHi = std::max({tri.za, tri.zb, tri.zc});
  cand.point.z = std::clamp(baryDepth(tri, cand.point.p), cand.bracketLo, cand.bracketHi);
  if (s.params.profileSpanning && static_cast<std::size_t>(i1) < s.powerCal.size())
  {
    applyProfileSpanHeight(s, i1, tri, *need, cand);
  }
  return proposalOf(cand);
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

} // namespace

ChartEvidence::ChartEvidence(const SparseChart &chart, const CdtInput &in, const SchedulerParams &params)
    : state_(std::make_shared<State>(chart, in, params))
{
}

std::vector<EvidenceSource> ChartEvidence::sources() const
{
  const std::shared_ptr<State> &state = state_;
  const auto coarse = [state](const LiveCdt &tin, int face) { return proposeCoarse(*state, tin, face); };
  const auto ear = [state](const LiveCdt &tin, int face) { return proposeEar(*state, tin, face); };
  return {EvidenceSource{InsertKind::CoarseFace, coarse}, EvidenceSource{InsertKind::FlatEar, ear}};
}

EvidenceStats ChartEvidence::stats() const { return state_->stats; }

} // namespace leadline
