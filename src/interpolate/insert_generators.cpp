#include "interpolate/insert_generators.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <set>
#include <utility>
#include <vector>

#include "chart_ops.h"
#include "dcel.h"
#include "geomorph/contour_graph.h"
#include "geomorph/segment_index.h"
#include "geomorph/skeleton.h"
#include "grid.h"
#include "interpolate/closed_contour_guide.h"
#include "interpolate/depare_index.h"
#include "interpolate/hormann_profile.h"
#include "interpolate/sample.h"
#include "interpolate/source_spacing.h"
#include "interpolate/strip_common.h"
#include "land_mask.h"
#include "predicates.h"
#include "tin_build.h"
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
  std::vector<std::pair<Point, Point>> contourSegs; // all chart isobath segments, for the #228 source-distance field
  SegmentIndex contourIndex;
  strip_detail::SoundingGrid lawSoundings;                          // coarser sounding grid for the #228 distance query
  std::set<std::pair<std::int64_t, std::int64_t>> plateauSoundings; // exact-level / flat plateau sounding nodes
  std::map<std::pair<std::int64_t, std::int64_t>, double> plateauLevels;       // depth of each plateau sounding
  std::map<std::pair<std::int64_t, std::int64_t>, double> forcedPlateauLevels; // #232: plateau component soundings
  std::map<std::pair<std::int64_t, std::int64_t>, int> forcedPlateauNodeId;    // #232 mode 12: original node ids
  std::set<std::pair<std::int64_t, std::int64_t>> forcedPlateauDone;           // one forced vertex per sounding
  std::vector<char> pinnedOriginal;                                            // #232 mode 12: constraint endpoints
  std::map<std::pair<std::int64_t, std::int64_t>, double> forcedBaseTurn;      // #232 mode 12: chart TIN corner
  std::shared_ptr<LiveCdt> forcedBaseMesh;                                     // #232 mode 12: chart TIN snapshot
  std::vector<Point> skeletonPoints; // #228 law 6: medial-axis segment midpoints of the chart TIN
  std::optional<LandQuery> lawLand;  // #228 law 6: land veto for moved interior points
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
        lawSoundings(chart_.soundings, quant, std::max(1.0, std::max(linkM, sndSpacingM))),
        depare(
            [&]() -> std::optional<DepareIndex>
            {
              const std::vector<DeparePolygon> filtered = filterRedundantDepare(chart);
              return filtered.empty() ? std::nullopt : std::optional<DepareIndex>(DepareIndex(filtered, quant, 100.0));
            }()),
        powerCal(p.profileSpanning ? buildPowerCal(chart, ll, quant) : std::vector<StripPowerCal>{})
  {
    if (p.placementLaw == 12 || p.placementLaw == 13)
    {
      initForcedMode11(in);
    }
    if (p.localSourceScale)
    {
      spacing = buildSourceSpacing(chart_);
    }
    loadContourIndex(chart_, in);
    setupPlacementLaw(chart_, in, p);
  }

  void initForcedMode11(const CdtInput &in)
  {
    pinnedOriginal.assign(in.nodes.size(), 0);
    for (const ConstraintSegment &cs : in.constraints)
    {
      pinnedOriginal[static_cast<std::size_t>(cs.u)] = 1;
      pinnedOriginal[static_cast<std::size_t>(cs.v)] = 1;
    }
    forcedBaseMesh = std::make_shared<LiveCdt>(in);
  }

  void setupPlacementLaw(const SparseChart &chart_, const CdtInput &in, const SchedulerParams &p)
  {
    if (p.placementLaw == 6)
    {
      if (!chart_.land.empty())
      {
        lawLand.emplace(chart_.land);
      }
      buildSkeletonPoints(in);
    }
    if (p.placementLaw >= 4 && p.placementLaw <= 13)
      buildPlateauSoundings(chart_, in);
  }

  // #228 law 6: contour-skeleton (medial-axis) points of the charted TIN, one midpoint per chordal-axis
  // segment, kept only when strictly inside its container face. Sorted lexicographically for deterministic
  // spatial range queries. Chart geometry only (no inserted nodes, no per-chart constants).
  void buildSkeletonPoints(const CdtInput &in)
  {
    ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
    const TinField tin = buildTinField(std::move(ct), in.depth);
    const Dcel dcel = buildDcel(tin.ct);
    for (const AxisSegment &s : contourSkeleton(tin, dcel))
    {
      const Point m{(s.a.x + s.b.x) / 2, (s.a.y + s.b.y) / 2};
      if (s.face < 0 || s.face >= static_cast<int>(tin.ct.mesh.triangles.size()))
      {
        continue;
      }
      const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(s.face)];
      const Point &a = tin.ct.mesh.vertices[static_cast<std::size_t>(t.a)];
      const Point &b = tin.ct.mesh.vertices[static_cast<std::size_t>(t.b)];
      const Point &c = tin.ct.mesh.vertices[static_cast<std::size_t>(t.c)];
      if (strictlyInsideTriangle(a, b, c, m))
      {
        skeletonPoints.push_back(m);
      }
    }
    std::sort(skeletonPoints.begin(), skeletonPoints.end(),
              [](const Point &u, const Point &v) { return u.x != v.x ? u.x < v.x : u.y < v.y; });
    skeletonPoints.erase(std::unique(skeletonPoints.begin(), skeletonPoints.end()), skeletonPoints.end());
  }

  static std::vector<std::vector<int>> nodeRings(std::size_t count, const ConstrainedTriangulation &ct)
  {
    std::vector<std::vector<int>> ring(count);
    for (const Triangle &t : ct.mesh.triangles)
    {
      const int vs[3] = {t.a, t.b, t.c};
      for (int k = 0; k < 3; ++k)
      {
        const int u = vs[k];
        const int v = vs[(k + 1) % 3];
        ring[static_cast<std::size_t>(u)].push_back(v);
        ring[static_cast<std::size_t>(v)].push_back(u);
      }
    }
    return ring;
  }

  static std::vector<int> plateauComponent(const std::vector<std::vector<int>> &ring, const std::vector<char> &isSnd,
                                           const std::vector<double> &depth, int start, std::vector<bool> &seen)
  {
    std::vector<int> comp{start};
    seen[static_cast<std::size_t>(start)] = true;
    for (std::size_t i = 0; i < comp.size(); ++i)
    {
      const double z = depth[static_cast<std::size_t>(start)];
      for (const int w : ring[static_cast<std::size_t>(comp[i])])
      {
        const std::size_t wi = static_cast<std::size_t>(w);
        if (!isSnd[wi] || seen[wi] || depth[wi] != z)
        {
          continue;
        }
        seen[wi] = true;
        comp.push_back(w);
      }
    }
    return comp;
  }

  static bool plateauOneSided(const std::vector<int> &comp, const std::vector<std::vector<int>> &ring,
                              const std::vector<double> &depth)
  {
    const double z = depth[static_cast<std::size_t>(comp.front())];
    for (const int u : comp)
    {
      bool magnet = true;
      bool shallow = true;
      bool deep = true;
      for (const int w : ring[static_cast<std::size_t>(u)])
      {
        const double wz = depth[static_cast<std::size_t>(w)];
        if (wz == z)
        {
          continue;
        }
        magnet = false;
        shallow = shallow && wz < z;
        deep = deep && wz > z;
      }
      if (!magnet && (shallow || deep))
      {
        return true;
      }
    }
    return false;
  }

  static std::map<std::pair<std::int64_t, std::int64_t>, double> chartSoundingDepths(const SparseChart &chart)
  {
    std::map<std::pair<std::int64_t, std::int64_t>, double> out;
    for (const Sounding &s : chart.soundings)
    {
      if (s.role == SoundingRole::Cartographic)
      {
        out[{s.pos.x, s.pos.y}] = s.depth;
      }
    }
    return out;
  }

  static double plateauGap(double z, const std::vector<double> &levels)
  {
    for (std::size_t k = 0; k + 1 < levels.size(); ++k)
    {
      if (levels[k] < z && z < levels[k + 1])
      {
        return levels[k + 1] - levels[k];
      }
    }
    return 0.0;
  }

  static bool plateauFlat(const std::vector<int> &comp, const std::vector<std::vector<int>> &ring,
                          const std::vector<double> &depth, const std::vector<double> &levels)
  {
    const double z = depth[static_cast<std::size_t>(comp.front())];
    const double gap = plateauGap(z, levels);
    if (!(gap > 0.0))
    {
      return false;
    }
    for (const int u : comp)
    {
      double lo = std::numeric_limits<double>::infinity();
      double hi = -std::numeric_limits<double>::infinity();
      for (const int w : ring[static_cast<std::size_t>(u)])
      {
        const double wz = depth[static_cast<std::size_t>(w)];
        if (wz != z)
        {
          lo = std::min(lo, wz);
          hi = std::max(hi, wz);
        }
      }
      if (!(hi - lo <= 0.25 * gap))
      {
        return false;
      }
    }
    return true;
  }

  void recordPlateauComponent(const CdtInput &in, const std::vector<int> &comp, bool forced, double z)
  {
    for (const int u : comp)
    {
      const Point &p = in.nodes[static_cast<std::size_t>(u)];
      plateauSoundings.insert({p.x, p.y});
      plateauLevels[{p.x, p.y}] = z;
      if (forced)
      {
        forcedPlateauLevels[{p.x, p.y}] = z;
        forcedPlateauNodeId[{p.x, p.y}] = u;
      }
    }
  }

  void markPlateauComponents(const CdtInput &in,
                             const std::map<std::pair<std::int64_t, std::int64_t>, double> &sndDepth,
                             const std::vector<double> &levels)
  {
    const ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
    const std::vector<std::vector<int>> ring = nodeRings(in.nodes.size(), ct);
    std::vector<char> isSnd(in.nodes.size(), 0);
    for (std::size_t i = 0; i < in.nodes.size(); ++i)
    {
      const Point &p = in.nodes[i];
      isSnd[i] = sndDepth.count({p.x, p.y}) != 0 ? 1 : 0;
    }
    std::vector<bool> seen(in.nodes.size(), false);
    for (std::size_t i = 0; i < in.nodes.size(); ++i)
    {
      if (!isSnd[i] || seen[i])
      {
        continue;
      }
      const std::vector<int> comp = plateauComponent(ring, isSnd, in.depth, static_cast<int>(i), seen);
      if (comp.size() < 3 || !plateauOneSided(comp, ring, in.depth))
      {
        continue;
      }
      const double z = in.depth[static_cast<std::size_t>(comp.front())];
      const bool forced = plateauFlat(comp, ring, in.depth, levels) && findLevelIndex(levels, z) < 0;
      recordPlateauComponent(in, comp, forced, z);
    }
  }

  void buildPlateauSoundings(const SparseChart &chart_, const CdtInput &in)
  {
    const auto sndDepth = chartSoundingDepths(chart_);
    const std::vector<double> levels = strip_detail::ladderLevels(chart_);
    for (const auto &entry : sndDepth)
    {
      if (findLevelIndex(levels, entry.second) >= 0)
      {
        plateauSoundings.insert(entry.first);
        plateauLevels[entry.first] = entry.second;
      }
    }
    if (!sndDepth.empty())
    {
      markPlateauComponents(in, sndDepth, levels);
    }
  }

  void loadContourIndex(const SparseChart &chart_, const CdtInput &in)
  {
    for (const Contour &c : chart_.contours)
    {
      for (const Segment &seg : c.segments)
      {
        contourSegs.push_back({seg.a, seg.b});
      }
    }
    if (contourSegs.empty())
    {
      for (const ConstraintSegment &cs : in.constraints)
      {
        if (!cs.wall)
        {
          contourSegs.push_back({in.nodes[static_cast<std::size_t>(cs.u)], in.nodes[static_cast<std::size_t>(cs.v)]});
        }
      }
    }
    contourIndex.build(contourSegs);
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

// --- #228 experimental placement laws ---------------------------------------------------------------
//
// A law read from the chart's own quantities: target edge length grows from the local source spacing
// (contour link / local TIN spacing, capped by sounding spacing) outward from the nearest contour or
// sounding, up to half the local strip width. Law 1 measures triangles in an isotropic metric; law 2
// stretches the target along the nearest isobath tangent (small physical angles allowed, max angle
// bounded). Both rank faces by the worst size/shape violation in that metric and choose the interior
// grid point whose three children have the best metric angles. Law 3 chooses the point whose
// Bowyer-Watson cavity destroys the most thin circumcircles (#232); modes 4/5 keep the height ordering
// and use the same point laws inside faces selected by #161/#204.

constexpr double kLawPi = 3.14159265358979323846;
constexpr double kLawMinMetricAngleDeg = 20.0;
constexpr double kLawSliverAngleDeg = 30.0;

struct LawScale
{
  double h = 1.0;  // cross-strip target edge length (world m)
  double tx = 1.0; // nearest-isobath tangent unit vector in world coordinates
  double ty = 0.0;
  double dSource = 0.0;
  bool hasTangent = false;
};

void setNearestTangent(const ChartEvidence::State &s, std::size_t segId, LawScale &out)
{
  if (segId >= s.contourSegs.size())
  {
    return;
  }
  const auto &seg = s.contourSegs[segId];
  const double ax = s.quant.toWorldX(seg.first.x);
  const double ay = s.quant.toWorldY(seg.first.y);
  const double bx = s.quant.toWorldX(seg.second.x);
  const double by = s.quant.toWorldY(seg.second.y);
  const double len = std::hypot(bx - ax, by - ay);
  if (len > 0.0)
  {
    out.tx = (bx - ax) / len;
    out.ty = (by - ay) / len;
    out.hasTangent = true;
  }
}

double contourDistanceAt(const ChartEvidence::State &s, const Point &p, LawScale &out)
{
  std::array<double, 2> near{};
  std::size_t segId = 0;
  if (s.contourIndex.empty() ||
      !s.contourIndex.nearestWithId({static_cast<double>(p.x), static_cast<double>(p.y)}, near, segId))
  {
    return std::numeric_limits<double>::infinity();
  }
  setNearestTangent(s, segId, out);
  return strip_detail::worldLen(s.quant, static_cast<double>(p.x) - near[0], static_cast<double>(p.y) - near[1]);
}

double lawBaseSize(const ChartEvidence::State &s, const Point &p)
{
  double hBase = s.linkAt(p);
  if (!(hBase > 0.0))
  {
    hBase = 1.0;
  }
  if (s.sndSpacingM > 0.0)
  {
    hBase = std::min(hBase, s.sndSpacingM);
  }
  return hBase;
}

LawScale lawScaleAt(const ChartEvidence::State &s, const Point &p, double widthM)
{
  LawScale out;
  const double dContour = contourDistanceAt(s, p, out);
  const double hBase = lawBaseSize(s, p);
  const double cap = widthM > 0.0 ? std::max(hBase, 0.5 * widthM) : 2.0 * hBase;
  const double grade = std::max(0.0, s.params.placementGrade);
  const double dMax = grade > 0.0 ? std::max(0.0, (cap - hBase) / grade) : 0.0;
  double dSnd = std::numeric_limits<double>::infinity();
  if (dMax > 0.0 && !s.lawSoundings.empty())
  {
    dSnd = s.lawSoundings.nearestWithinM(p, dMax);
  }
  double d = std::min(dContour, dSnd);
  if (!std::isfinite(d) || d > dMax)
  {
    d = dMax;
  }
  out.dSource = d;
  out.h = std::min(cap, hBase + grade * d);
  return out;
}

// #228 mode 11: a chart-derived near-source test. Shape evidence is admitted only where the
// candidate lies within one source link of a charted isobath or within one median sounding spacing
// of a charted sounding; the central strip stays on the centroid. Both distances are read from the
// chart itself, with no per-chart constant.
bool nearSourceData(const ChartEvidence::State &s, const Point &p)
{
  LawScale scale;
  const double dContour = contourDistanceAt(s, p, scale);
  const double link = s.linkAt(p);
  if (link > 0.0 && dContour <= link)
  {
    return true;
  }
  return s.sndSpacingM > 0.0 && !s.lawSoundings.empty() &&
         s.lawSoundings.nearestWithinM(p, s.sndSpacingM) <= s.sndSpacingM;
}

struct LawFrame
{
  double x0 = 0.0;
  double y0 = 0.0;
  double tx = 1.0;
  double ty = 0.0;
  double hN = 1.0;
  double hT = 1.0;
};

std::array<double, 2> lawMetricPoint(const Point &p, const LawFrame &f, const Quantizer &q)
{
  const double dx = q.toWorldX(p.x) - f.x0;
  const double dy = q.toWorldY(p.y) - f.y0;
  return {(dx * f.tx + dy * f.ty) / f.hT, (-dx * f.ty + dy * f.tx) / f.hN};
}

struct LawShape
{
  double minAngle = 0.0;
  double maxAngle = 180.0;
  double maxEdge = 0.0;
};

double lawAngleDeg(double u, double v, double opp)
{
  const double den = 2.0 * u * v;
  if (!(den > 0.0))
  {
    return 0.0;
  }
  const double c = std::clamp((u * u + v * v - opp * opp) / den, -1.0, 1.0);
  return std::acos(c) * (180.0 / kLawPi);
}

LawShape lawShape(const Point &a, const Point &b, const Point &c, const LawFrame &f, const Quantizer &q)
{
  const std::array<double, 2> A = lawMetricPoint(a, f, q);
  const std::array<double, 2> B = lawMetricPoint(b, f, q);
  const std::array<double, 2> C = lawMetricPoint(c, f, q);
  const double ab = std::hypot(A[0] - B[0], A[1] - B[1]);
  const double bc = std::hypot(B[0] - C[0], B[1] - C[1]);
  const double ca = std::hypot(C[0] - A[0], C[1] - A[1]);
  LawShape out;
  out.maxEdge = std::max({ab, bc, ca});
  if (ab <= 0.0 || bc <= 0.0 || ca <= 0.0)
  {
    out.minAngle = 0.0;
    out.maxAngle = 180.0;
    return out;
  }
  const double a0 = lawAngleDeg(ab, ca, bc);
  const double a1 = lawAngleDeg(ab, bc, ca);
  const double a2 = lawAngleDeg(bc, ca, ab);
  out.minAngle = std::min({a0, a1, a2});
  out.maxAngle = std::max({a0, a1, a2});
  return out;
}

struct LawEval
{
  bool eligible = false;
  double rank = 0.0;
  double h = 0.0;
  double spacingM = 0.0;
  LawFrame frame;
};

LawEval evaluateLawFace(const ChartEvidence::State &s, const P1Triangle &tri, const Point &pRef, double widthM)
{
  LawEval out;
  const LawScale scale = lawScaleAt(s, pRef, widthM);
  const double aspect = s.params.placementLaw == 2 ? std::max(1.0, s.params.placementAspect) : 1.0;
  out.h = scale.h;
  out.frame =
      LawFrame{s.quant.toWorldX(pRef.x), s.quant.toWorldY(pRef.y), scale.tx, scale.ty, scale.h, aspect * scale.h};
  const LawShape shape = lawShape(tri.a, tri.b, tri.c, out.frame, s.quant);
  const double angleBound = std::max(60.0, s.params.placementAngleDeg);
  double angleBad = 1.0;
  if (shape.maxAngle > angleBound)
  {
    angleBad = std::max(angleBad, shape.maxAngle / angleBound);
  }
  if (shape.minAngle < kLawMinMetricAngleDeg)
  {
    angleBad = std::max(angleBad, kLawMinMetricAngleDeg / std::max(shape.minAngle, 1e-6));
  }
  const double sizeBad = shape.maxEdge;
  out.rank = std::max(sizeBad, angleBad);
  out.eligible = sizeBad > 1.0 + 1e-6 || angleBad > 1.0 + 1e-6;
  out.spacingM = localSpacingM(widthM, s.linkAt(pRef), s.params);
  if (s.sndSpacingM > 0.0)
  {
    out.spacingM = std::min(out.spacingM, s.params.spacingLinkFactor * s.sndSpacingM);
  }
  return out;
}

struct LawGeom
{
  double ax = 0.0, ay = 0.0, bx = 0.0, by = 0.0, cx = 0.0, cy = 0.0;
  double ix = 0.0, iy = 0.0, ccx = 0.0, ccy = 0.0;
  bool ok = false;
  bool haveCircum = false;
};

void fillLawCircumcenter(LawGeom &g)
{
  const double ux = g.bx - g.ax;
  const double uy = g.by - g.ay;
  const double wx = g.cx - g.ax;
  const double wy = g.cy - g.ay;
  const double d = 2.0 * (ux * wy - uy * wx);
  g.ccx = g.ax;
  g.ccy = g.ay;
  if (std::fabs(d) <= 1e-12)
  {
    return;
  }
  const double u2 = ux * ux + uy * uy;
  const double w2 = wx * wx + wy * wy;
  g.ccx = g.ax + (u2 * wy - w2 * uy) / d;
  g.ccy = g.ay + (ux * w2 - wx * u2) / d;
  g.haveCircum = true;
}

LawGeom lawGeom(const P1Triangle &tri, const Quantizer &q)
{
  LawGeom g;
  g.ax = q.toWorldX(tri.a.x);
  g.ay = q.toWorldY(tri.a.y);
  g.bx = q.toWorldX(tri.b.x);
  g.by = q.toWorldY(tri.b.y);
  g.cx = q.toWorldX(tri.c.x);
  g.cy = q.toWorldY(tri.c.y);
  const double lab = std::hypot(g.bx - g.ax, g.by - g.ay);
  const double lbc = std::hypot(g.cx - g.bx, g.cy - g.by);
  const double lca = std::hypot(g.ax - g.cx, g.ay - g.cy);
  const double sumLen = lab + lbc + lca;
  if (!(sumLen > 0.0))
  {
    return g;
  }
  g.ok = true;
  g.ix = (lbc * g.ax + lca * g.bx + lab * g.cx) / sumLen;
  g.iy = (lbc * g.ay + lca * g.by + lab * g.cy) / sumLen;
  fillLawCircumcenter(g);
  return g;
}

void appendLawCoreCandidates(std::vector<std::pair<double, double>> &cand, const LawGeom &g)
{
  const double mx = (g.ax + g.bx + g.cx) / 3.0;
  const double my = (g.ay + g.by + g.cy) / 3.0;
  cand.push_back({mx, my});
  cand.push_back({g.ix, g.iy});
  if (!g.haveCircum)
  {
    return;
  }
  cand.push_back({g.ccx, g.ccy});
  cand.push_back({g.ax + g.bx + g.cx - 2.0 * g.ccx, g.ay + g.by + g.cy - 2.0 * g.ccy});
  cand.push_back({(g.ix + g.ccx) / 2.0, (g.iy + g.ccy) / 2.0});
  cand.push_back({(g.ix + g.ccx * 2.0) / 3.0, (g.iy + g.ccy * 2.0) / 3.0});
  cand.push_back({(mx + g.ccx) / 2.0, (my + g.ccy) / 2.0});
}

void appendCavityEdgeForI(std::vector<std::pair<double, double>> &cand, const LawGeom &g, int i)
{
  const double px[3] = {g.ax, g.bx, g.cx};
  const double py[3] = {g.ay, g.by, g.cy};
  const int j = (i + 1) % 3;
  const int k = (i + 2) % 3;
  for (const double f : {0.1, 0.25, 0.5, 0.75, 0.9})
  {
    cand.push_back({px[i] + f * (px[k] - px[i]), py[i] + f * (py[k] - py[i])});
    cand.push_back({px[i] + f * (px[j] - px[i]), py[i] + f * (py[j] - py[i])});
    cand.push_back({px[i] + 0.5 * f * (px[j] + px[k] - 2.0 * px[i]), py[i] + 0.5 * f * (py[j] + py[k] - 2.0 * py[i])});
  }
}

void appendLawEdgeCandidates(std::vector<std::pair<double, double>> &cand, const LawGeom &g, bool cavityExtras)
{
  const double px[3] = {g.ax, g.bx, g.cx};
  const double py[3] = {g.ay, g.by, g.cy};
  const double mx = (g.ax + g.bx + g.cx) / 3.0;
  const double my = (g.ay + g.by + g.cy) / 3.0;
  for (int i = 0; i < 3; ++i)
  {
    const int j = (i + 1) % 3;
    const int k = (i + 2) % 3;
    if (cavityExtras)
    {
      appendCavityEdgeForI(cand, g, i);
    }
    const double ex = (px[i] + px[j]) / 2.0;
    const double ey = (py[i] + py[j]) / 2.0;
    for (const double alpha : {0.25, 0.5, 0.75})
    {
      cand.push_back({ex + alpha * (g.ix - ex), ey + alpha * (g.iy - ey)});
      cand.push_back({ex + alpha * (mx - ex), ey + alpha * (my - ey)});
      cand.push_back({ex + alpha * (px[k] - ex), ey + alpha * (py[k] - ey)});
    }
    cand.push_back({px[i] + 0.5 * (g.ix - px[i]), py[i] + 0.5 * (g.iy - py[i])});
    cand.push_back({px[i] + 0.5 * (mx - px[i]), py[i] + 0.5 * (my - py[i])});
  }
}

std::vector<std::pair<double, double>> lawCandidates(const LawGeom &g, bool cavityExtras)
{
  std::vector<std::pair<double, double>> cand;
  appendLawCoreCandidates(cand, g);
  appendLawEdgeCandidates(cand, g, cavityExtras);
  return cand;
}

bool gridPointSafe(const Quantizer &q, double wx, double wy)
{
  const double gx = (wx - q.originX()) * q.scaleX();
  const double gy = (wy - q.originY()) * q.scaleY();
  return std::isfinite(wx) && std::isfinite(wy) && std::fabs(gx) <= static_cast<double>(kGridMax) - 2.0 &&
         std::fabs(gy) <= static_cast<double>(kGridMax) - 2.0;
}

bool lawPointUsable(const P1Triangle &tri, const Point &p, const LawEval &law, const Quantizer &q)
{
  if (!strictlyInsideTriangle(tri.a, tri.b, tri.c, p))
  {
    return false;
  }
  if (!(law.spacingM > 0.0))
  {
    return true;
  }
  const double dmin = std::min({strip_detail::worldLen(q, p.x - tri.a.x, p.y - tri.a.y),
                                strip_detail::worldLen(q, p.x - tri.b.x, p.y - tri.b.y),
                                strip_detail::worldLen(q, p.x - tri.c.x, p.y - tri.c.y)});
  return dmin >= law.spacingM;
}

// #228 law 6: nearest medial-axis candidate strictly inside the face, land-free and at least spacingM
// from every face corner (same admissibility rule as the shape-law candidate search). Deterministic:
// candidates are sorted lexicographically and distance ties keep the first.
bool skeletonPointUsable(const ChartEvidence::State &s, const P1Triangle &tri, const Point &p, const LawEval &spacing)
{
  const bool land = s.lawLand.has_value() && s.lawLand->contains(p);
  return lawPointUsable(tri, p, spacing, s.quant) && !land;
}

double skeletonDistance2(const ChartEvidence::State &s, const Point &p, const Point &pC)
{
  const double dx = s.quant.toWorldX(p.x) - s.quant.toWorldX(pC.x), dy = s.quant.toWorldY(p.y) - s.quant.toWorldY(pC.y);
  return dx * dx + dy * dy;
}

std::optional<Point> chooseSkeletonPoint(const ChartEvidence::State &s, const P1Triangle &tri, const Point &pC,
                                         double spacingM)
{
  const std::int64_t minX = std::min({tri.a.x, tri.b.x, tri.c.x});
  const std::int64_t maxX = std::max({tri.a.x, tri.b.x, tri.c.x});
  const std::int64_t minY = std::min({tri.a.y, tri.b.y, tri.c.y});
  const std::int64_t maxY = std::max({tri.a.y, tri.b.y, tri.c.y});
  auto it = std::lower_bound(s.skeletonPoints.begin(), s.skeletonPoints.end(), minX,
                             [](const Point &p, std::int64_t x) { return p.x < x; });
  LawEval spacing;
  spacing.spacingM = spacingM;
  std::optional<Point> best;
  double bestD2 = 0.0;
  for (; it != s.skeletonPoints.end() && it->x <= maxX; ++it)
  {
    if (it->y < minY || it->y > maxY || !skeletonPointUsable(s, tri, *it, spacing))
    {
      continue;
    }
    const double d2 = skeletonDistance2(s, *it, pC);
    if (!best.has_value() || d2 < bestD2)
    {
      best = *it;
      bestD2 = d2;
    }
  }
  return best;
}

struct LawChildScore
{
  double worstMax = 1e300;
  double worstMin = -1e300;
  double sumMax = 1e300;
  int slivers = 0;
};

LawChildScore lawChildScore(const Point &p, const P1Triangle &tri, const LawEval &law, const Quantizer &q)
{
  const LawShape s1 = lawShape(p, tri.a, tri.b, law.frame, q);
  const LawShape s2 = lawShape(p, tri.b, tri.c, law.frame, q);
  const LawShape s3 = lawShape(p, tri.c, tri.a, law.frame, q);
  LawChildScore out;
  out.worstMax = std::max({s1.maxAngle, s2.maxAngle, s3.maxAngle});
  out.worstMin = std::min({s1.minAngle, s2.minAngle, s3.minAngle});
  out.sumMax = s1.maxAngle + s2.maxAngle + s3.maxAngle;
  out.slivers = (s1.minAngle < kLawSliverAngleDeg ? 1 : 0) + (s2.minAngle < kLawSliverAngleDeg ? 1 : 0) +
                (s3.minAngle < kLawSliverAngleDeg ? 1 : 0);
  return out;
}

bool betterLawScore(const LawChildScore &a, const Point &pa, const LawChildScore &b, const Point &pb)
{
  constexpr double eps = 1e-9;
  if (a.worstMax < b.worstMax - eps)
  {
    return true;
  }
  if (std::fabs(a.worstMax - b.worstMax) > eps)
  {
    return false;
  }
  if (a.worstMin > b.worstMin + eps)
  {
    return true;
  }
  if (std::fabs(a.worstMin - b.worstMin) > eps)
  {
    return false;
  }
  if (a.sumMax < b.sumMax - eps)
  {
    return true;
  }
  if (std::fabs(a.sumMax - b.sumMax) > eps)
  {
    return false;
  }
  return pa.x < pb.x || (pa.x == pb.x && pa.y < pb.y);
}

struct LawSearch
{
  const ChartEvidence::State &s;
  const P1Triangle &tri;
  const LawEval &law;
  std::set<std::pair<std::int64_t, std::int64_t>> seen;

  bool gridPoint(const std::pair<double, double> &candP, Point &p)
  {
    if (!gridPointSafe(s.quant, candP.first, candP.second))
    {
      return false;
    }
    p = s.quant.toGrid(candP.first, candP.second);
    return seen.insert({p.x, p.y}).second && lawPointUsable(tri, p, law, s.quant);
  }
};

std::optional<Point> chooseLawPoint(const ChartEvidence::State &s, const P1Triangle &tri, const LawEval &law)
{
  const LawGeom g = lawGeom(tri, s.quant);
  if (!g.ok)
  {
    return std::nullopt;
  }
  LawSearch search{s, tri, law, {}};
  std::optional<Point> best;
  LawChildScore bestScore;
  for (const auto &candP : lawCandidates(g, false))
  {
    Point p;
    if (!search.gridPoint(candP, p))
    {
      continue;
    }
    const LawChildScore score = lawChildScore(p, tri, law, s.quant);
    if (!best.has_value() || betterLawScore(score, p, bestScore, *best))
    {
      best = p;
      bestScore = score;
    }
  }
  return best;
}

// Law 3 (#232 author criterion): put the point where one insertion destroys the most thin triangles.
// A new point destroys exactly the faces whose circumcircles contain it (the Bowyer-Watson cavity);
// among the interior candidate points of a bad face, prefer the one whose overlapping bad-face
// circumcircles carry the largest narrowness weight, breaking ties by the best child metric angles.
struct CavityFace
{
  Point a;
  Point b;
  Point c;
  double weight = 0.0;
};

double narrowWeight(const Point &a, const Point &b, const Point &c, const Quantizer &q)
{
  const LawFrame iso{0.0, 0.0, 1.0, 0.0, 1.0, 1.0};
  const LawShape shape = lawShape(a, b, c, iso, q);
  const double obtuse = std::max(0.0, (shape.maxAngle - 90.0) / 90.0);
  const double sharp = std::max(0.0, 1.0 - shape.minAngle / 60.0);
  return obtuse + sharp;
}

std::set<int> neighbourhoodFaces(const LiveCdt &tin, const Triangle &face)
{
  std::set<int> verts;
  const int corners[3] = {face.a, face.b, face.c};
  for (int v : corners)
  {
    verts.insert(v);
    for (int w : tin.ringVertices(v))
    {
      verts.insert(w);
    }
  }
  std::set<int> faces;
  for (int v : verts)
  {
    for (int f : tin.incidentFaces(v))
    {
      faces.insert(f);
    }
  }
  return faces;
}

std::vector<CavityFace> cavityNeighbourhood(const ChartEvidence::State &s, const LiveCdt &tin, const Triangle &face)
{
  const std::set<int> faces = neighbourhoodFaces(tin, face);
  std::vector<CavityFace> out;
  out.reserve(faces.size());
  for (int f : faces)
  {
    const Triangle t = tin.face(f);
    const Point a = tin.vertex(t.a);
    const Point b = tin.vertex(t.b);
    const Point c = tin.vertex(t.c);
    const double w = narrowWeight(a, b, c, s.quant);
    if (w > 0.0)
    {
      out.push_back(CavityFace{a, b, c, w});
    }
  }
  return out;
}

bool insideCircumcircle(const Point &a, const Point &b, const Point &c, const Point &p)
{
  const int o = orient2d(a, b, c);
  if (o > 0)
  {
    return inCircle(a, b, c, p) > 0;
  }
  if (o < 0)
  {
    return inCircle(b, a, c, p) > 0;
  }
  return false;
}

double cavityDestroyed(const std::vector<CavityFace> &cav, const Point &p)
{
  double destroyed = 0.0;
  for (const CavityFace &cf : cav)
  {
    if (insideCircumcircle(cf.a, cf.b, cf.c, p))
    {
      destroyed += cf.weight;
    }
  }
  return destroyed;
}

struct CavityScore
{
  double destroyed = -1.0;
  LawChildScore shape;
  Point p;
};

bool betterCavityScore(const CavityScore &a, const CavityScore &b)
{
  constexpr double eps = 1e-9;
  if (a.destroyed > b.destroyed + eps)
  {
    return true;
  }
  if (std::fabs(a.destroyed - b.destroyed) > eps)
  {
    return false;
  }
  return betterLawScore(a.shape, a.p, b.shape, b.p);
}

std::optional<Point> chooseCavityPoint(const ChartEvidence::State &s, const P1Triangle &tri, const LawEval &law,
                                       const std::vector<CavityFace> &cav)
{
  const LawGeom g = lawGeom(tri, s.quant);
  if (!g.ok)
  {
    return std::nullopt;
  }
  LawSearch search{s, tri, law, {}};
  std::optional<CavityScore> best;
  for (const auto &candP : lawCandidates(g, true))
  {
    Point p;
    if (!search.gridPoint(candP, p))
    {
      continue;
    }
    CavityScore score{cavityDestroyed(cav, p), lawChildScore(p, tri, law, s.quant), p};
    if (!best.has_value() || betterCavityScore(score, *best))
    {
      best = score;
    }
  }
  return best.has_value() ? std::optional<Point>(best->p) : std::nullopt;
}

// Mode 7 guard: a cavity point is accepted only when its three children are no worse than the
// centroid's under all three local shape measures (sliver-child count, worst max angle, worst min
// angle) and satisfy the law's own angle bounds (min metric angle, max angle parameter). The centroid
// always stays an admissible candidate, so a near-edge or sliver-breeding law point is rejected and the
// mode-0 centroid is kept.
bool lawChildAdmissible(const LawChildScore &cand, const LawChildScore &cen, double maxAngleBoundDeg)
{
  constexpr double eps = 1e-9;
  if (cand.slivers > cen.slivers || cand.worstMax > cen.worstMax + eps || cand.worstMin < cen.worstMin - eps)
  {
    return false;
  }
  return cand.worstMin >= kLawMinMetricAngleDeg && cand.worstMax <= maxAngleBoundDeg;
}

// Mode 9 height-sampling guard: the chart's own strip profile (Hormann, auto-C1 inside the ladder)
// is the local height target between the rungs bracketing the face. A split is scored by (a) the
// area-weighted mean and maximum |P1(child vertices) - profile| at the child centroids and (b) the
// point's own |profile - P1| prediction residual. A moved point is admissible only when all three are
// no worse than the centroid split. No per-chart constant: both sides are measured on the same face
// and rung pair, so the guard is a comparison of two samplings of the same chart-derived field.
struct ProfileHeightScore
{
  bool valid = false;
  double meanAbs = 0.0;
  double maxAbs = 0.0;
};

struct HeightGuard
{
  bool active = false;
  int i1 = -1;
  double hA = 0.0;
  double hB = 0.0;
  double hC = 0.0;
  double resC = 0.0;
  ProfileHeightScore cen;
};

bool profilePriorAtGrid(const ChartEvidence::State &s, int i1, double gx, double gy, double &z)
{
  if (i1 < 0 || static_cast<std::size_t>(i1 + 1) >= s.ll.levels.size())
  {
    return false;
  }
  const double l1 = s.ll.levels[static_cast<std::size_t>(i1)];
  const double l2 = s.ll.levels[static_cast<std::size_t>(i1 + 1)];
  const HormannSample hs = hormannAt(s.ll, {gx, gy}, l1, l2);
  if (!hs.ok)
  {
    return false;
  }
  const bool c1 = i1 > 0 && static_cast<std::size_t>(i1 + 2) < s.ll.levels.size();
  z = hormannPrior(hs, c1, false);
  return true;
}

bool profilePriorAtPoint(const ChartEvidence::State &s, int i1, const Point &p, double &z)
{
  return profilePriorAtGrid(s, i1, static_cast<double>(p.x), static_cast<double>(p.y), z);
}

ProfileHeightScore splitProfileError(const ChartEvidence::State &s, const P1Triangle &tri, const Point &p,
                                     const HeightGuard &hg, double hP)
{
  ProfileHeightScore out;
  const Point vs[3][3] = {{p, tri.a, tri.b}, {p, tri.b, tri.c}, {p, tri.c, tri.a}};
  const double hv[3][3] = {{hP, hg.hA, hg.hB}, {hP, hg.hB, hg.hC}, {hP, hg.hC, hg.hA}};
  double areaSum = 0.0, wErr = 0.0;
  for (int k = 0; k < 3; ++k)
  {
    const double area2 =
        std::abs(static_cast<double>(vs[k][1].x - vs[k][0].x) * static_cast<double>(vs[k][2].y - vs[k][0].y) -
                 static_cast<double>(vs[k][2].x - vs[k][0].x) * static_cast<double>(vs[k][1].y - vs[k][0].y));
    const double gx =
        (static_cast<double>(vs[k][0].x) + static_cast<double>(vs[k][1].x) + static_cast<double>(vs[k][2].x)) / 3.0;
    const double gy =
        (static_cast<double>(vs[k][0].y) + static_cast<double>(vs[k][1].y) + static_cast<double>(vs[k][2].y)) / 3.0;
    double hS = 0.0;
    if (!(area2 > 0.0) || !profilePriorAtGrid(s, hg.i1, gx, gy, hS))
    {
      return out;
    }
    const double err = std::abs((hv[k][0] + hv[k][1] + hv[k][2]) / 3.0 - hS);
    out.maxAbs = std::max(out.maxAbs, err);
    wErr += area2 * err;
    areaSum += area2;
  }
  out.meanAbs = wErr / areaSum;
  out.valid = areaSum > 0.0;
  return out;
}

HeightGuard buildHeightGuard(const ChartEvidence::State &s, const P1Triangle &tri)
{
  HeightGuard hg;
  const Point cen = centroid(tri);
  const bool nearSourceLaw = s.params.placementLaw == 11 || s.params.placementLaw == 13;
  const int i1 = (s.params.placementLaw == 9 || nearSourceLaw) ? rungPairAt(s.ll, baryDepth(tri, cen)) : -1;
  double hCen = 0.0;
  if (i1 < 0 || !profilePriorAtPoint(s, i1, cen, hCen) || !profilePriorAtPoint(s, i1, tri.a, hg.hA) ||
      !profilePriorAtPoint(s, i1, tri.b, hg.hB) || !profilePriorAtPoint(s, i1, tri.c, hg.hC))
  {
    return hg;
  }
  hg.i1 = i1;
  hg.active = true;
  hg.resC = std::abs(hCen - baryDepth(tri, cen));
  hg.cen = splitProfileError(s, tri, cen, hg, hCen);
  hg.active = hg.cen.valid;
  return hg;
}

bool heightSplitAdmissible(const ChartEvidence::State &s, const P1Triangle &tri, const Point &p, const HeightGuard &hg)
{
  if (!hg.active)
  {
    return true;
  }
  double hP = 0.0;
  if (!profilePriorAtGrid(s, hg.i1, static_cast<double>(p.x), static_cast<double>(p.y), hP))
  {
    return false;
  }
  const ProfileHeightScore cand = splitProfileError(s, tri, p, hg, hP);
  if (!cand.valid)
  {
    return false;
  }
  constexpr double eps = 1e-9;
  const double resP = std::abs(hP - baryDepth(tri, p));
  return resP <= hg.resC + eps && cand.meanAbs <= hg.cen.meanAbs + eps && cand.maxAbs <= hg.cen.maxAbs + eps;
}

struct GuardedCavity
{
  const ChartEvidence::State &s;
  const P1Triangle &tri;
  const LawEval &law;
  const std::vector<CavityFace> &cav;
  LawChildScore cenScore;
  HeightGuard height;
  double maxAngleDeg = 140.0;
};

std::optional<CavityScore> guardedCavityScore(const GuardedCavity &g, const Point &p)
{
  const LawChildScore score = lawChildScore(p, g.tri, g.law, g.s.quant);
  if (!lawChildAdmissible(score, g.cenScore, g.maxAngleDeg) || !heightSplitAdmissible(g.s, g.tri, p, g.height))
  {
    return std::nullopt;
  }
  return CavityScore{cavityDestroyed(g.cav, p), score, p};
}

GuardedCavity makeGuardedCavity(const ChartEvidence::State &s, const P1Triangle &tri, const LawEval &law,
                                const std::vector<CavityFace> &cav, const Point &cen)
{
  return GuardedCavity{s,
                       tri,
                       law,
                       cav,
                       lawChildScore(cen, tri, law, s.quant),
                       buildHeightGuard(s, tri),
                       std::max(60.0, s.params.placementAngleDeg)};
}

std::optional<Point> chooseCavityPointGuarded(const ChartEvidence::State &s, const P1Triangle &tri, const LawEval &law,
                                              const std::vector<CavityFace> &cav)
{
  const LawGeom g = lawGeom(tri, s.quant);
  if (!g.ok)
  {
    return std::nullopt;
  }
  const Point cen = centroid(tri);
  const GuardedCavity guard = makeGuardedCavity(s, tri, law, cav, cen);
  CavityScore best{cavityDestroyed(cav, cen), guard.cenScore, cen};
  LawSearch search{s, tri, law, {}};
  for (const auto &candP : lawCandidates(g, true))
  {
    Point p;
    if (!search.gridPoint(candP, p) || p == cen)
    {
      continue;
    }
    const std::optional<CavityScore> score = guardedCavityScore(guard, p);
    if (score.has_value() && betterCavityScore(*score, best))
    {
      best = *score;
    }
  }
  return best.p;
}

std::optional<Point> choosePlacementPoint(const ChartEvidence::State &s, const LiveCdt &tin, int face,
                                          const P1Triangle &tri, const LawEval &law)
{
  if (s.params.placementLaw == 3 || s.params.placementLaw == 5)
  {
    return chooseCavityPoint(s, tri, law, cavityNeighbourhood(s, tin, tin.face(face)));
  }
  if (s.params.placementLaw == 7 || s.params.placementLaw == 8 || s.params.placementLaw == 9 ||
      s.params.placementLaw == 11 || s.params.placementLaw == 13)
  {
    return chooseCavityPointGuarded(s, tri, law, cavityNeighbourhood(s, tin, tin.face(face)));
  }
  return chooseLawPoint(s, tri, law);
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

InsertCandidate finishCoarse(const CoarseFaceCtx &c, const Need &need, const LawEval *law)
{
  InsertCandidate cand = startCandidate(c.s, c.tin, c.face, need);
  if (law != nullptr)
  {
    cand.priority = law->rank;
    cand.targetM = law->h;
    cand.spacingM = law->spacingM;
  }
  cand.bracketLo = std::min({c.tri.za, c.tri.zb, c.tri.zc});
  cand.bracketHi = std::max({c.tri.za, c.tri.zb, c.tri.zc});
  cand.point.z = std::clamp(baryDepth(c.tri, cand.point.p), cand.bracketLo, cand.bracketHi);
  applyProfileSpanHeight(c, need, cand);
  return cand;
}

std::optional<std::pair<LawEval, int>> evaluateCoarseLaw(const ChartEvidence::State &s, const P1Triangle &tri)
{
  // #228: a law face is chosen by its triangle metric, not the legacy link gate; height evidence
  // stays the same (P1 plus the calibrated strip profile when the face spans a charted rung pair).
  const Point p = centroid(tri);
  const int i1 = rungPairAt(s.ll, baryDepth(tri, p));
  if (i1 < 0)
  {
    return std::nullopt;
  }
  const double widthC = stripWidthM(s.ll, i1, i1 + 1, p, s.quant);
  if (!(widthC > 0.0))
  {
    return std::nullopt;
  }
  const LawEval law = evaluateLawFace(s, tri, p, widthC);
  if (!law.eligible)
  {
    return std::nullopt;
  }
  return std::make_pair(law, i1);
}

std::optional<InsertCandidate> proposeCoarseLaw(ChartEvidence::State &s, const LiveCdt &tin, int face,
                                                const P1Triangle &tri)
{
  const std::optional<std::pair<LawEval, int>> lawRung = evaluateCoarseLaw(s, tri);
  if (!lawRung.has_value())
  {
    return std::nullopt;
  }
  const LawEval &law = lawRung->first;
  const int i1 = lawRung->second;
  const std::optional<Point> lawPoint = choosePlacementPoint(s, tin, face, tri, law);
  if (!lawPoint.has_value())
  {
    return std::nullopt;
  }
  const std::optional<Need> need = measureNeedAt(s, tri, i1, i1 + 1, *lawPoint);
  if (!need.has_value() || !(need->widthM > 0.0))
  {
    return std::nullopt;
  }
  const CoarseFaceCtx ctx{s, tin, face, tri, i1};
  return finishCoarse(ctx, *need, &law);
}

// #228 plateau guard: a coarse face touching a pinned sounding that is on a chart rung or in a flat
// exact-level sounding plateau (#223) keeps the centroid until #232 has a forced-insertion trigger.
bool exactLevelPlateauFace(const ChartEvidence::State &s, const LiveCdt &tin, int face)
{
  const Triangle t = tin.face(face);
  const int corners[3] = {t.a, t.b, t.c};
  for (const int v : corners)
  {
    if (v >= tin.originalVertexCount())
    {
      continue;
    }
    const Point &p = tin.vertex(v);
    if (s.plateauSoundings.count({p.x, p.y}) != 0)
    {
      return true;
    }
  }
  return false;
}

// #232 forced vertex: a face touching a pinned exact-level plateau sounding whose other two corners
// straddle that level is where the level set must pass through the sounding and turns sharply. Insert
// one free vertex off-centre near the sounding, on a chart-derived edge fraction toward the below-level
// corner and slightly inward, with a chart-scale (local link / sounding spacing) spacing guard and
// bracket. The synthesised ratio gate is bypassed only for this shape-evidence trigger; the scheduler
// validates the candidate (strict interior, spacing, land, bracket) through `gate` before admission.
struct ForcedSite
{
  int slot = -1;
  int above = -1;
  int below = -1;
  double level = 0.0;
  std::pair<std::int64_t, std::int64_t> key{};
};

std::optional<ForcedSite> forcedSounding(const ChartEvidence::State &s, const LiveCdt &tin, const int vs[3])
{
  for (int k = 0; k < 3; ++k)
  {
    const int v = vs[k];
    if (v >= tin.originalVertexCount())
    {
      continue;
    }
    const Point &p = tin.vertex(v);
    const std::pair<std::int64_t, std::int64_t> key{p.x, p.y};
    const auto it = s.forcedPlateauLevels.find(key);
    if (it == s.forcedPlateauLevels.end() || it->second != tin.depth(v))
    {
      continue;
    }
    if (s.forcedPlateauDone.count(key) != 0)
    {
      return std::nullopt;
    }
    ForcedSite out;
    out.slot = k;
    out.level = it->second;
    out.key = key;
    return out;
  }
  return std::nullopt;
}

bool setForcedStraddle(const LiveCdt &tin, const int vs[3], ForcedSite &out)
{
  const int a = vs[(out.slot + 1) % 3];
  const int b = vs[(out.slot + 2) % 3];
  const double za = tin.depth(a);
  const double zb = tin.depth(b);
  if (za > out.level + 1e-9 && zb < out.level - 1e-9)
  {
    out.above = a;
    out.below = b;
  }
  else if (zb > out.level + 1e-9 && za < out.level - 1e-9)
  {
    out.above = b;
    out.below = a;
  }
  return out.above >= 0;
}

std::optional<ForcedSite> forcedSiteAt(const ChartEvidence::State &s, const LiveCdt &tin, const int vs[3])
{
  std::optional<ForcedSite> site = forcedSounding(s, tin, vs);
  if (!site.has_value() || !setForcedStraddle(tin, vs, *site))
  {
    return std::nullopt;
  }
  return site;
}

Point forcedPlateauPoint(const LiveCdt &tin, const ForcedSite &site, const int vs[3])
{
  constexpr double kFraction = 1.0 / 9.0;
  constexpr double kInward = 0.01;
  const Point &b = tin.vertex(vs[site.slot]);
  const Point &up = tin.vertex(site.above);
  const Point &dn = tin.vertex(site.below);
  const double dx = static_cast<double>(dn.x - b.x), dy = static_cast<double>(dn.y - b.y);
  const double ux = static_cast<double>(up.x - b.x), uy = static_cast<double>(up.y - b.y);
  const double gx = static_cast<double>(b.x) + kFraction * ((1.0 - kInward) * dx + kInward * ux);
  const double gy = static_cast<double>(b.y) + kFraction * ((1.0 - kInward) * dy + kInward * uy);
  return Point{static_cast<std::int64_t>(std::llround(gx)), static_cast<std::int64_t>(std::llround(gy))};
}

InsertCandidate forcedCandidate(const ChartEvidence::State &s, const LiveCdt &tin, int face, const P1Triangle &tri,
                                const Point &p)
{
  InsertCandidate cand;
  cand.kind = InsertKind::CoarseFace;
  cand.forced = true;
  cand.owner = face;
  cand.ownerVersion = tin.version(face);
  cand.point.p = p;
  cand.bracketLo = std::min({tri.za, tri.zb, tri.zc});
  cand.bracketHi = std::max({tri.za, tri.zb, tri.zc});
  cand.point.z = std::clamp(baryDepth(tri, p), cand.bracketLo, cand.bracketHi);
  cand.meanEdgeM = triMeanEdgeM(tri.a, tri.b, tri.c, s.quant);
  cand.targetM = lawBaseSize(s, p);
  cand.priority = cand.meanEdgeM / cand.targetM;
  cand.spacingM = cand.targetM;
  cand.benefitM = unresolvedIsobathM(cand.meanEdgeM, cand.targetM) * cand.meanEdgeM;
  cand.rank = cand.benefitM;
  return cand;
}

Proposal proposeForcedPlateau(ChartEvidence::State &s, const LiveCdt &tin, int face, const CandidateGate &gate)
{
  const Triangle t = tin.face(face);
  const int vs[3] = {t.a, t.b, t.c};
  const std::optional<ForcedSite> site = forcedSiteAt(s, tin, vs);
  if (!site.has_value())
  {
    return Proposal{};
  }
  const P1Triangle tri = tin.faceP1(face);
  const Point p = forcedPlateauPoint(tin, *site, vs);
  if (!strictlyInsideTriangle(tri.a, tri.b, tri.c, p))
  {
    return Proposal{};
  }
  const InsertCandidate cand = forcedCandidate(s, tin, face, tri, p);
  if (gate(cand) != RejectReason::None)
  {
    return Proposal{};
  }
  s.forcedPlateauDone.insert(site->key);
  return proposalOf(cand);
}

// #232 mode 12: live symbolic-side classification of one vertex for the contour walk, matching
// contourLevel's per-vertex tie rule (constraint endpoints stay above, unconstrained exact-level
// vertices touching only below neighbours follow them below).
struct LevelCrossingCtx
{
  const ChartEvidence::State &s;
  const LiveCdt &tin;
  double level = 0.0;
};

bool touchesBelowOnly(const LevelCrossingCtx &c, int v)
{
  int sides = 0;
  bool off = false;
  for (const int f : c.tin.incidentFaces(v))
  {
    const Triangle t = c.tin.face(f);
    for (const int w : {t.a, t.b, t.c})
    {
      if (w == v || c.tin.depth(w) == c.level)
      {
        continue;
      }
      off = true;
      sides |= c.tin.depth(w) < c.level ? 1 : 2;
    }
  }
  return off && sides == 1;
}

bool symbolicBelow(const LevelCrossingCtx &c, int v)
{
  const double z = c.tin.depth(v);
  if (z < c.level)
  {
    return true;
  }
  if (z > c.level)
  {
    return false;
  }
  if (static_cast<std::size_t>(v) < c.s.pinnedOriginal.size() && c.s.pinnedOriginal[static_cast<std::size_t>(v)] != 0)
  {
    return false;
  }
  return touchesBelowOnly(c, v);
}

std::array<double, 2> levelCrossingWorld(const LevelCrossingCtx &c, std::array<int, 2> edge)
{
  if (edge[0] > edge[1])
  {
    std::swap(edge[0], edge[1]);
  }
  const int u = edge[0], w = edge[1];
  const double zu = c.tin.depth(u), zw = c.tin.depth(w);
  double tt = 0.0;
  if (zu == zw)
  {
    tt = symbolicBelow(c, u) ? 1.0 - 1e-9 : 1e-9;
  }
  else
  {
    tt = std::clamp((c.level - zu) / (zw - zu), 1e-9, 1.0 - 1e-9);
  }
  const Point &pu = c.tin.vertex(u);
  const Point &pw = c.tin.vertex(w);
  return {c.s.quant.toWorldX(pu.x) + tt * (c.s.quant.toWorldX(pw.x) - c.s.quant.toWorldX(pu.x)),
          c.s.quant.toWorldY(pu.y) + tt * (c.s.quant.toWorldY(pw.y) - c.s.quant.toWorldY(pu.y))};
}

struct FaceSeg
{
  std::array<int, 2> e0{};
  std::array<int, 2> e1{};
  int count = 0;
};

FaceSeg faceLevelSegment(const LevelCrossingCtx &c, const std::array<int, 3> &vs)
{
  const bool sb[3] = {symbolicBelow(c, vs[0]), symbolicBelow(c, vs[1]), symbolicBelow(c, vs[2])};
  FaceSeg out;
  for (int k = 0; k < 3; ++k)
  {
    const int ia = k, ib = (k + 1) % 3;
    if (sb[ia] == sb[ib])
    {
      continue;
    }
    if (out.count < 2)
    {
      std::array<int, 2> &edge = out.count == 0 ? out.e0 : out.e1;
      edge = {vs[ia], vs[ib]};
    }
    ++out.count;
  }
  return out;
}

void addSegmentRay(std::vector<std::pair<double, double>> &rays, double bx, double by, const std::array<double, 2> &p0,
                   const std::array<double, 2> &p1)
{
  if (std::hypot(p0[0] - bx, p0[1] - by) < 0.5)
  {
    const double ox = p1[0] - bx, oy = p1[1] - by;
    if (std::hypot(ox, oy) > 0.01)
    {
      rays.push_back({ox, oy});
    }
  }
  else if (std::hypot(p1[0] - bx, p1[1] - by) < 0.5)
  {
    const double ox = p0[0] - bx, oy = p0[1] - by;
    if (std::hypot(ox, oy) > 0.01)
    {
      rays.push_back({ox, oy});
    }
  }
}

double maxRayTurnDeg(const std::vector<std::pair<double, double>> &rays)
{
  double best = 0.0;
  for (std::size_t i = 0; i < rays.size(); ++i)
  {
    for (std::size_t j = i + 1; j < rays.size(); ++j)
    {
      const double a = std::hypot(rays[i].first, rays[i].second);
      const double b = std::hypot(rays[j].first, rays[j].second);
      if (a < 1e-9 || b < 1e-9)
      {
        continue;
      }
      const double c =
          std::clamp((rays[i].first * rays[j].first + rays[i].second * rays[j].second) / (a * b), -1.0, 1.0);
      best = std::max(best, 180.0 - std::acos(c) * (180.0 / 3.14159265358979323846));
    }
  }
  return best;
}

// #232 mode 12: exact geometric turn (degrees) of the level set at an exact-level sounding, from
// the local incident faces only. Returns 0 when the level set does not pass through the vertex.
double localExactTurnDeg(const ChartEvidence::State &s, const LiveCdt &tin, int v, double level)
{
  const LevelCrossingCtx c{s, tin, level};
  const Point &pv = tin.vertex(v);
  const double bx = s.quant.toWorldX(pv.x), by = s.quant.toWorldY(pv.y);
  std::vector<std::pair<double, double>> rays;
  for (const int f : tin.incidentFaces(v))
  {
    const Triangle t = tin.face(f);
    const std::array<int, 3> vs = {t.a, t.b, t.c};
    if (vs[0] != v && vs[1] != v && vs[2] != v)
    {
      continue;
    }
    const FaceSeg seg = faceLevelSegment(c, vs);
    if (seg.count != 2)
    {
      continue;
    }
    addSegmentRay(rays, bx, by, levelCrossingWorld(c, seg.e0), levelCrossingWorld(c, seg.e1));
  }
  return maxRayTurnDeg(rays);
}

void ensureForcedBaseTurns(ChartEvidence::State &s)
{
  if (!s.forcedBaseTurn.empty() || !s.forcedBaseMesh)
  {
    return;
  }
  for (const auto &entry : s.forcedPlateauNodeId)
  {
    s.forcedBaseTurn[entry.first] =
        localExactTurnDeg(s, *s.forcedBaseMesh, entry.second, s.forcedPlateauLevels[entry.first]);
  }
}

bool hasSharpBaseNeighbour(const ChartEvidence::State &s, const LiveCdt &tin, int v, double level)
{
  for (const int w : tin.ringVertices(v))
  {
    if (tin.depth(w) != level)
    {
      continue;
    }
    const Point &wp = tin.vertex(w);
    const auto wit = s.forcedBaseTurn.find({wp.x, wp.y});
    if (wit != s.forcedBaseTurn.end() && wit->second > 50.0)
    {
      return true;
    }
  }
  return false;
}

bool forcedTriggerAllowed(const ChartEvidence::State &s, const LiveCdt &tin, int v, double level,
                          const std::pair<std::int64_t, std::int64_t> &key)
{
  if (localExactTurnDeg(s, tin, v, level) <= 50.0)
  {
    return false;
  }
  const auto bt = s.forcedBaseTurn.find(key);
  if (bt != s.forcedBaseTurn.end() && bt->second > 50.0)
  {
    return true;
  }
  return bt != s.forcedBaseTurn.end() && !hasSharpBaseNeighbour(s, tin, v, level);
}

struct PlateauFace
{
  int face = -1;
  int neighbor = -1;
  int third = -1;
};

PlateauFace chooseAbovePlateauFace(const ChartEvidence::State &s, const LiveCdt &tin, int v, double level)
{
  for (const int f : tin.incidentFaces(v))
  {
    const Triangle t = tin.face(f);
    int nb = -1, third = -1;
    for (const int w : {t.a, t.b, t.c})
    {
      if (w == v)
      {
        continue;
      }
      const Point &wp = tin.vertex(w);
      if (tin.depth(w) == level && s.plateauLevels.count({wp.x, wp.y}) != 0)
      {
        nb = w;
      }
      else
      {
        third = w;
      }
    }
    if (nb >= 0 && third >= 0 && tin.depth(third) > level + 1e-9)
    {
      return PlateauFace{f, nb, third};
    }
  }
  return PlateauFace{};
}

std::optional<std::array<double, 2>> bisectorDirection(const ChartEvidence::State &s, const LiveCdt &tin, int v,
                                                       int nbId, int thirdId)
{
  const Point &b = tin.vertex(v);
  const Point &nb = tin.vertex(nbId);
  const Point &third = tin.vertex(thirdId);
  const double bx = s.quant.toWorldX(b.x), by = s.quant.toWorldY(b.y);
  const double ux = s.quant.toWorldX(nb.x) - bx, uy = s.quant.toWorldY(nb.y) - by;
  const double tx = s.quant.toWorldX(third.x) - bx, ty = s.quant.toWorldY(third.y) - by;
  const double ul = std::hypot(ux, uy), tl = std::hypot(tx, ty);
  if (!(ul > 0.0) || !(tl > 0.0))
  {
    return std::nullopt;
  }
  const double dx = ux / ul + tx / tl;
  const double dy = uy / ul + ty / tl;
  const double dl = std::hypot(dx, dy);
  if (!(dl > 0.0))
  {
    return std::nullopt;
  }
  return std::array<double, 2>{dx / dl, dy / dl};
}

std::optional<Point> bisectorPoint(const ChartEvidence::State &s, const LiveCdt &tin, const PlateauFace &pf, int v,
                                   double hBase)
{
  const std::optional<std::array<double, 2>> dir = bisectorDirection(s, tin, v, pf.neighbor, pf.third);
  if (!dir.has_value())
  {
    return std::nullopt;
  }
  const Point &b = tin.vertex(v);
  const double bx = s.quant.toWorldX(b.x), by = s.quant.toWorldY(b.y);
  const P1Triangle tri = tin.faceP1(pf.face);
  const double gridStepM = std::max(1.0 / s.quant.scaleX(), 1.0 / s.quant.scaleY());
  for (int it = 0; it < 64; ++it)
  {
    const double d = hBase + static_cast<double>(it) * gridStepM;
    const Point p = s.quant.toGrid(bx + d * (*dir)[0], by + d * (*dir)[1]);
    if (strip_detail::worldLen(s.quant, static_cast<double>(p.x) - b.x, static_cast<double>(p.y) - b.y) >= hBase &&
        strictlyInsideTriangle(tri.a, tri.b, tri.c, p))
    {
      return p;
    }
  }
  return std::nullopt;
}

std::optional<int> readyForcedVertex(const ChartEvidence::State &s, const LiveCdt &tin,
                                     const std::pair<std::pair<std::int64_t, std::int64_t>, double> &entry)
{
  const auto &key = entry.first;
  if (s.forcedPlateauDone.count(key) != 0)
  {
    return std::nullopt;
  }
  const auto nit = s.forcedPlateauNodeId.find(key);
  if (nit == s.forcedPlateauNodeId.end())
  {
    return std::nullopt;
  }
  const int v = nit->second;
  if (!forcedTriggerAllowed(s, tin, v, entry.second, key))
  {
    return std::nullopt;
  }
  return v;
}

std::optional<InsertCandidate> pollCandidateAt(ChartEvidence::State &s, const LiveCdt &tin, const PlateauFace &pf,
                                               const Point &p, const CandidateGate &gate)
{
  const InsertCandidate cand = forcedCandidate(s, tin, pf.face, tin.faceP1(pf.face), p);
  if (gate(cand) != RejectReason::None)
  {
    return std::nullopt;
  }
  return cand;
}

std::optional<InsertCandidate>
pollOneForcedSounding(ChartEvidence::State &s, const LiveCdt &tin,
                      const std::pair<std::pair<std::int64_t, std::int64_t>, double> &entry, const CandidateGate &gate)
{
  const std::optional<int> ready = readyForcedVertex(s, tin, entry);
  if (!ready.has_value())
  {
    return std::nullopt;
  }
  const int v = *ready;
  const PlateauFace pf = chooseAbovePlateauFace(s, tin, v, entry.second);
  const double hBase = lawBaseSize(s, tin.vertex(v));
  if (pf.face < 0 || !(hBase > 0.0))
  {
    return std::nullopt;
  }
  const std::optional<Point> p = bisectorPoint(s, tin, pf, v, hBase);
  if (!p.has_value())
  {
    return std::nullopt;
  }
  const std::optional<InsertCandidate> cand = pollCandidateAt(s, tin, pf, *p, gate);
  if (cand.has_value())
  {
    s.forcedPlateauDone.insert(entry.first);
  }
  return cand;
}

std::optional<InsertCandidate> pollForcedPlateau(ChartEvidence::State &s, const LiveCdt &tin, const CandidateGate &gate)
{
  ensureForcedBaseTurns(s);
  for (const auto &entry : s.forcedPlateauLevels)
  {
    const std::optional<InsertCandidate> cand = pollOneForcedSounding(s, tin, entry, gate);
    if (cand.has_value())
    {
      return cand;
    }
  }
  return std::nullopt;
}

// Replace only the candidate's interior position (and the height evidence at that position); payload
// and queue order stay those measured on the selected-face centroid.
InsertCandidate movedCoarseCandidate(const CoarseFaceCtx &ctx, const Need &baseNeed, const InsertCandidate &base,
                                     const Point &lawPoint)
{
  InsertCandidate moved = base;
  moved.point.p = lawPoint;
  moved.point.z = std::clamp(baryDepth(ctx.tri, lawPoint), moved.bracketLo, moved.bracketHi);
  const std::optional<SpanHeight> span = spanProfileHeight(ctx, baseNeed, lawPoint, moved.point.z);
  if (span.has_value())
  {
    moved.point.z = std::clamp(span->z, moved.bracketLo, moved.bracketHi);
  }
  return moved;
}

// #228 mode 8: admissibility parity — the moved point is allowed only when the mode-0 centroid
// candidate itself passes the scheduler admission gate at proposal time.
bool centroidPassesGate(const InsertCandidate &base, const CandidateGate &gate)
{
  return gate(base) == RejectReason::None;
}

bool hybridNeedsGateParity(int law) { return law == 8 || law == 9 || law == 11 || law == 13; }

bool hybridKeepsCentroid(const CoarseFaceCtx &ctx, const Point &lawPoint, const Point &cen)
{
  const int law = ctx.s.params.placementLaw;
  if ((law == 7 || law == 8 || law == 9 || law == 11 || law == 13) && lawPoint == cen)
  {
    return true;
  }
  return (law == 11 || law == 13) && !nearSourceData(ctx.s, lawPoint);
}

Proposal proposeCoarseHybrid(const CoarseFaceCtx &ctx, const Need &baseNeed, const CandidateGate &gate)
{
  // #228 hybrid: the height-evidence gate and ordering stay the #161/#204 ones; only the interior
  // point of a selected face is chosen by the placement law (4/5 = Ruppert/cavity point, 6 =
  // skeleton, 7 = mode-5 shape guard, 8 = centroid admission parity, 9 = strip-profile height guard,
  // 11 = mode-9 near-source only, 13 = mode-11 plus the mode-12 forced plateau poll). Plateau faces,
  // parity refusals, failed searches and mode-11/13 mid-strip faces keep the centroid. The payload is
  // measured once at the centroid.
  const InsertCandidate base = finishCoarse(ctx, baseNeed, nullptr);
  if (exactLevelPlateauFace(ctx.s, ctx.tin, ctx.face) ||
      (hybridNeedsGateParity(ctx.s.params.placementLaw) && !centroidPassesGate(base, gate)))
  {
    return proposalOf(base);
  }
  if (ctx.s.params.placementLaw == 6)
  {
    const std::optional<Point> skeletonPoint = chooseSkeletonPoint(ctx.s, ctx.tri, centroid(ctx.tri), base.spacingM);
    return proposalOf(skeletonPoint.has_value() ? movedCoarseCandidate(ctx, baseNeed, base, *skeletonPoint) : base);
  }
  const LawEval law = evaluateLawFace(ctx.s, ctx.tri, centroid(ctx.tri), baseNeed.widthM);
  const std::optional<Point> lawPoint = choosePlacementPoint(ctx.s, ctx.tin, ctx.face, ctx.tri, law);
  if (!lawPoint.has_value() || hybridKeepsCentroid(ctx, *lawPoint, centroid(ctx.tri)))
  {
    return proposalOf(base);
  }
  return proposalOf(movedCoarseCandidate(ctx, baseNeed, base, *lawPoint));
}

// CoarseFace: a face coarser than its local target, including an oversized flat shelf face whose flatness
// may be an artifact of missing degrees of freedom. Base height is barycentric P1 of the live
// face. In the product allocation path `profileSpanning` replaces it with the sounding-calibrated Dean
// strip-profile height inside the charted rung bracket and the candidate carries nonzero isobath-defect
// benefit; with the control disabled it remains coplanar and benefit 0. Only faces whose P1 read falls
// between two charted rungs, with a width there, qualify: deeper than the last contour or shallower than
// the first there is no charted local scale, hence no measurable need.
Proposal proposeCoarse(ChartEvidence::State &s, const LiveCdt &tin, int face, const CandidateGate &gate)
{
  const P1Triangle tri = tin.faceP1(face);
  const Point p = centroid(tri);
  if (s.params.placementLaw >= 1 && s.params.placementLaw <= 3)
  {
    const std::optional<InsertCandidate> cand = proposeCoarseLaw(s, tin, face, tri);
    return cand.has_value() ? proposalOf(*cand) : Proposal{};
  }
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
  if ((s.params.placementLaw >= 4 && s.params.placementLaw <= 9) || s.params.placementLaw == 11 ||
      s.params.placementLaw == 13)
  {
    return proposeCoarseHybrid(ctx, *need, gate);
  }
  return proposalOf(finishCoarse(ctx, *need, nullptr));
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

std::optional<LawEval> evaluateEarLaw(const ChartEvidence::State &s, const P1Triangle &tri, const Point &pC,
                                      double widthC)
{
  const LawEval law = evaluateLawFace(s, tri, pC, widthC);
  return law.eligible ? std::optional<LawEval>(law) : std::nullopt;
}

void applyEarLaw(Proposal &out, const LawEval &law)
{
  if (out.candidate.has_value())
  {
    out.candidate->priority = law.rank;
    out.candidate->targetM = law.h;
    out.candidate->spacingM = law.spacingM;
  }
}

Proposal proposeEarLaw(ChartEvidence::State &s, const LiveCdt &tin, int face, const P1Triangle &tri, const Bracket &b)
{
  const Point pC = centroid(tri);
  const double widthC = stripWidthM(s.ll, b.i1, b.i2, pC, s.quant);
  if (!(widthC > 0.0))
  {
    return refusedAt(pC, RejectReason::NoScale);
  }
  const std::optional<LawEval> law = evaluateEarLaw(s, tri, pC, widthC);
  if (!law.has_value())
  {
    return Proposal{};
  }
  const std::optional<Point> lawPoint = choosePlacementPoint(s, tin, face, tri, *law);
  if (!lawPoint.has_value())
  {
    return Proposal{};
  }
  const std::optional<Need> need = measureNeedAt(s, tri, b.i1, b.i2, *lawPoint);
  if (!need.has_value() || need->widthM <= 0.0)
  {
    return need.has_value() ? refusedAt(need->p, RejectReason::NoScale) : Proposal{};
  }
  Proposal out = earCandidate(s, tin, face, *need, b);
  applyEarLaw(out, *law);
  return out;
}

Proposal proposeEarDefault(ChartEvidence::State &s, const LiveCdt &tin, int face, const Bracket &b)
{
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
  if (s.params.placementLaw >= 1 && s.params.placementLaw <= 3)
  {
    return proposeEarLaw(s, tin, face, tin.faceP1(face), b);
  }
  return proposeEarDefault(s, tin, face, b);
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
  const auto coarse = [state](const LiveCdt &tin, int face, const CandidateGate &gate)
  { return proposeCoarse(*state, tin, face, gate); };
  const auto ear = [state](const LiveCdt &tin, int face, const CandidateGate &)
  { return proposeEar(*state, tin, face); };
  const auto pocket = [state](const LiveCdt &tin, int face, const CandidateGate &)
  { return proposePocket(*state, tin, face); };
  const auto forced = [state](const LiveCdt &tin, int face, const CandidateGate &gate)
  { return proposeForcedPlateau(*state, tin, face, gate); };
  // Specific shape evidence owns a flat face before the generic resolution fallback: coarse insertion
  // may subdivide flat shelves, but it must not preempt an ear or a closed-pocket seed on the same face.
  std::vector<EvidenceSource> out{EvidenceSource{InsertKind::FlatEar, ear},
                                  EvidenceSource{InsertKind::ClosedPocket, pocket}};
  if (state->params.placementLaw == 10)
  {
    out.push_back(EvidenceSource{InsertKind::CoarseFace, forced});
  }
  out.push_back(EvidenceSource{InsertKind::CoarseFace, coarse});
  if (state->params.placementLaw == 12 || state->params.placementLaw == 13)
  {
    EvidenceSource polled;
    polled.kind = InsertKind::CoarseFace;
    polled.poll = [state](const LiveCdt &tin, const CandidateGate &gate)
    { return pollForcedPlateau(*state, tin, gate); };
    out.push_back(polled);
  }
  return out;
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
