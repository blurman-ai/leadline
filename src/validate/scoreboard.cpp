#include "validate/scoreboard.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <utility>

#include "contour_tin.h"
#include "dcel_ops.h"
#include "geomorph/feature_label.h"
#include "geomorph/feature_support.h"
#include "interpolate/aniso_estimator.h"
#include "interpolate/sample.h"
#include "stage4_sampler.h"
#include "tin_face.h"
#include "validate/point_probe.h"
#include "validate/surface_diag.h"

namespace leadline
{

const char *geoCatName(GeoCat c)
{
  switch (c)
  {
  case GeoCat::Channel:
    return "channel";
  case GeoCat::Slope:
    return "slope";
  case GeoCat::ThalwegAxis:
    return "thalweg";
  case GeoCat::Wall:
    return "wall";
  case GeoCat::Bank:
    return "bank";
  case GeoCat::Pit:
    return "pit";
  case GeoCat::Escarpment:
    return "escarp";
  case GeoCat::Flat:
    return "flat";
  case GeoCat::Nearshore:
    return "nearshore";
  case GeoCat::Land:
    return "land";
  }
  return "?";
}

namespace
{

// Bank/pit membership half-width in sigmas: at 2.5σ the Gaussian residual is ~4.4% of amplitude
// (0.18 m bank / 0.22 m pit) — at/below the repo's own visible-difference margin (0.25 m,
// point_probe.cpp kFieldWorseMarginM), so the disc holds everything an estimator must reproduce
// INCLUDING the flanks (where the #125 pit-flank break lives), and only sub-visible relief outside.
constexpr double kGaussBandSigma = 2.5;
// Escarpment band half-width in e-folding widths: tanh(2)=0.964, so 96% of the drop is inside ±2W.
constexpr double kEscarpBandW = 2.0;
// v1 wall apron half-width (m): the discontinuity's face-incident zone, a mesh-scale constant.
constexpr double kWallBandM = 25.0;

bool withinGauss(double x, double y, double cx, double cy, double sigma)
{
  const double dx = x - cx;
  const double dy = y - cy;
  const double r = kGaussBandSigma * sigma;
  return dx * dx + dy * dy <= r * r;
}

// Split the channel family by cross-contour offset: inner half of the flat bed = the held-out axis
// band, rest of the bed = Flat, beyond it = the 1V:3H side slopes.
GeoCat channelSubcat(double off, double bedHalfWidth)
{
  if (off <= 0.5 * bedHalfWidth)
  {
    return GeoCat::ThalwegAxis;
  }
  return off <= bedHalfWidth ? GeoCat::Flat : GeoCat::Channel;
}

} // namespace

GeoCat categorizeV2Node(const VerifSeabedParams &p, double x, double y)
{
  if (y < p.coastY)
  {
    return GeoCat::Land; // shoreward of the shoreline — mirrors verifSeabedDepth's own early return
  }
  // Channel family: the dredged cut wins verifSeabedDepth's max exactly where it is at least as deep
  // as the natural floor. Both sides call the same arithmetic (commit 1), so the predicate is exact.
  if (verifSeabedDepth(p, x, y) <= verifChannelCutDepth(p, x, y))
  {
    return channelSubcat(std::fabs(x - verifChannelAxisX(p, y)), p.bedHalfWidth);
  }
  if (withinGauss(x, y, p.bankX, p.bankY, p.bankSigma))
  {
    return GeoCat::Bank;
  }
  if (withinGauss(x, y, p.pitX, p.pitY, p.pitSigma))
  {
    return GeoCat::Pit;
  }
  if (std::fabs(y - p.escarpY) <= kEscarpBandW * p.escarpW)
  {
    return GeoCat::Escarpment;
  }
  if (p.deanA * std::pow(y - p.coastY, 2.0 / 3.0) < p.nearshoreNoSoundingDepth)
  {
    return GeoCat::Nearshore; // the fixture's own sounding-free rule, verbatim
  }
  return GeoCat::Slope;
}

GeoCat categorizeV1Node(const SeabedParams &p, double x, double y)
{
  if (std::fabs(x - p.wallX) <= kWallBandM && y >= p.wallY0 - kWallBandM && y <= p.wallY1 + kWallBandM)
  {
    return GeoCat::Wall;
  }
  const double off = std::fabs(x - (p.channelX0 + p.channelAmp * std::sin(p.channelWave * y)));
  if (off <= 0.5 * p.channelSigma)
  {
    return GeoCat::ThalwegAxis;
  }
  if (off <= kGaussBandSigma * p.channelSigma)
  {
    return GeoCat::Channel;
  }
  return withinGauss(x, y, p.bankX, p.bankY, p.bankSigma) ? GeoCat::Bank : GeoCat::Slope;
}

namespace
{

// Toggle-and-sample a geomorph surface variant from the SAME precomputed field (vgrad/dirs are
// method-independent) — the case1_profile/worst_cell geoWith pattern; the caller restores the method.
double geoWith(Stage4Mesh &mesh, const WallField &wf, SurfaceMethod m, int f, Point q)
{
  mesh.af.params.method = m;
  return geomorphDepthAt(mesh, wf, f, q);
}

} // namespace

double estimatorValue(const ScoreCtx &ctx, EstCol est, int face, Point q)
{
  switch (est)
  {
  case EstCol::Naive:
    return baryDepth(ctx.sc.mesh.tin, face, q);
  case EstCol::Mls:
    return geoWith(ctx.sc.mesh, ctx.wf, SurfaceMethod::MlsC0, face, q);
  case EstCol::Tangent:
    return geoWith(ctx.sc.mesh, ctx.wf, SurfaceMethod::TangentBlend, face, q);
  case EstCol::Ct:
    return geoWith(ctx.sc.mesh, ctx.wf, SurfaceMethod::CloughTocher, face, q);
  case EstCol::Hss:
    return zByRule(ProbeEnv{ctx.sc.mesh, ctx.wf, ctx.ll, ctx.sc.truth}, ZRule::Hss, face, q);
  case EstCol::Case1:
    return zByRule(ProbeEnv{ctx.sc.mesh, ctx.wf, ctx.ll, ctx.sc.truth}, ZRule::Case1, face, q);
  }
  return 0.0;
}

namespace
{

// One estimator's reading at one node, bundled (CLAUDE.md params≤4) for accumulateCell.
struct CellHit
{
  double value, zt, wx, wy;
  bool inBracket;
};

void accumulateCell(CatEstStat &s, const CellHit &h)
{
  ++s.n;
  const double err = std::fabs(h.value - h.zt);
  s.sumAbs += err;
  if (s.n == 1 || err > s.worstAbs) // seed on the first node so worst coords are always valid
  {
    s.worstAbs = err;
    s.worstX = h.wx;
    s.worstY = h.wy;
    s.worstTruth = h.zt;
    s.worstEst = h.value;
  }
  s.bracketViol += h.inBracket ? 0 : 1;
}

} // namespace

ScoreboardGrid scoreboardAudit(const ScoreCtx &ctx, const ScoreboardSpec &spec)
{
  ScoreboardGrid grid{};
  const SurfaceMethod entry = ctx.sc.mesh.af.params.method;
  const ProbeEnv env{ctx.sc.mesh, ctx.wf, ctx.ll, ctx.sc.truth};
  forEachInHullTruthNode(
      ctx.sc.mesh, ctx.sc.truth, spec.stride,
      [&](int f, Point q, int i, int j)
      {
        const double zt = ctx.sc.truth.at(i, j);
        const double wx = ctx.sc.truth.worldX(i);
        const double wy = ctx.sc.truth.worldY(j);
        std::array<CatEstStat, kEstColCount> &row = grid[static_cast<std::size_t>(spec.categorize(wx, wy))];
        for (int e = 0; e < kEstColCount; ++e)
        {
          if (!spec.methods[static_cast<std::size_t>(e)])
          {
            continue;
          }
          const double v = estimatorValue(ctx, static_cast<EstCol>(e), f, q);
          accumulateCell(row[static_cast<std::size_t>(e)], CellHit{v, zt, wx, wy, zInChartBracket(env, f, v)});
        }
      });
  ctx.sc.mesh.af.params.method = entry;
  return grid;
}

namespace
{

SurfaceMethod familyMethod(SurfFamily f)
{
  switch (f)
  {
  case SurfFamily::GeoTangent:
    return SurfaceMethod::TangentBlend;
  case SurfFamily::GeoCt:
    return SurfaceMethod::CloughTocher;
  default:
    return SurfaceMethod::MlsC0;
  }
}

} // namespace

TinField familySurface(const ScoreCtx &ctx, const FamilySpec &spec)
{
  if (spec.family == SurfFamily::Naive)
  {
    return ctx.sc.mesh.tin; // the P1 surface IS the base TIN — marched directly
  }
  if (spec.family == SurfFamily::Hss)
  {
    return sampledSubTin(SubTinSpec{ctx.sc.mesh, ctx.wf, &ctx.ll}, spec.k);
  }
  const SurfaceMethod entry = ctx.sc.mesh.af.params.method;
  ctx.sc.mesh.af.params.method = familyMethod(spec.family);
  TinField t = sampledSubTin(SubTinSpec{ctx.sc.mesh, ctx.wf, nullptr}, spec.k);
  ctx.sc.mesh.af.params.method = entry;
  return t;
}

IsoStats isoStatsInCategory(const std::vector<Segment> &segs, double scale, GeoCat cat,
                            const NodeCategorizer &categorize)
{
  std::vector<Segment> in;
  for (const Segment &s : segs)
  {
    const double mx = 0.5 * (static_cast<double>(s.a.x) + static_cast<double>(s.b.x));
    const double my = 0.5 * (static_cast<double>(s.a.y) + static_cast<double>(s.b.y));
    if (categorize(mx, my) == cat)
    {
      in.push_back(s);
    }
  }
  return isoStats(in, scale);
}

ClassifierConfusion classifierConfusion(const Stage4Mesh &mesh, const NodeCategorizer &categorize)
{
  const std::vector<BathyFeature> labels = classifyAll(mesh);
  ClassifierConfusion m{};
  for (std::size_t f = 0; f < labels.size(); ++f)
  {
    const Point c = faceCentroid(mesh.tin, static_cast<int>(f));
    const GeoCat gc = categorize(mesh.quant.toWorldX(c.x), mesh.quant.toWorldY(c.y));
    ++m[static_cast<std::size_t>(labels[f])][static_cast<std::size_t>(gc)];
  }
  return m;
}

std::vector<GeoCat> faceCategories(const Stage4Mesh &mesh, const NodeCategorizer &categorize)
{
  const std::size_t nf = mesh.tin.ct.mesh.triangles.size();
  std::vector<GeoCat> cats(nf);
  for (std::size_t f = 0; f < nf; ++f)
  {
    const Point c = faceCentroid(mesh.tin, static_cast<int>(f));
    cats[f] = categorize(mesh.quant.toWorldX(c.x), mesh.quant.toWorldY(c.y));
  }
  return cats;
}

namespace
{
constexpr double kDihedralMinAngleDeg = 5.0; // needle threshold, matches point_probe's wrinkle gauge

// A free interior edge (twin, counted once, not constrained/wall) whose BOTH faces are in cat.
bool freeInCatEdge(const Stage4Mesh &mesh, const std::vector<GeoCat> &faceCat, GeoCat cat, int h)
{
  const HalfEdge &e = mesh.dcel.halfEdges[static_cast<std::size_t>(h)];
  if (e.twin < 0 || e.origin > halfEdgeDest(mesh.dcel, h) || e.constrained || e.wall)
  {
    return false;
  }
  const int f2 = mesh.dcel.halfEdges[static_cast<std::size_t>(e.twin)].face;
  return faceCat[static_cast<std::size_t>(e.face)] == cat && faceCat[static_cast<std::size_t>(f2)] == cat;
}
} // namespace

void setSweepKnob(AnisoParams &params, SweepKnob knob, double value)
{
  switch (knob)
  {
  case SweepKnob::AMax:
    params.aMax = value;
    return;
  case SweepKnob::KRing:
    params.kRing = static_cast<int>(value);
    return;
  case SweepKnob::HScale:
    params.hScale = value;
    return;
  case SweepKnob::Decluster:
    params.declusterStencil = value != 0.0;
    return;
  case SweepKnob::Tension:
    params.tension = value != 0.0;
    return;
  }
}

SweepResult runSweep(const ScoreCtx &ctx, const SweepSpec &spec)
{
  const AnisoField entry = ctx.sc.mesh.af; // full snapshot: params AND the precomputed grads/vgrad
  SweepResult result;
  result.baseline = scoreboardAudit(ctx, spec.board); // af still at its entry state here
  result.perValue.reserve(spec.values.size());
  for (const double v : spec.values)
  {
    AnisoParams p = entry.params; // only ONE field differs from baseline per run
    setSweepKnob(p, spec.knob, v);
    // FULL rebuild, not a params-only mutation: `tension` is baked into vgrad inside
    // buildAnisoField (tensionGradients runs once at construction) and never re-read per query —
    // a params-only mutation would silently no-op that knob (measured: 0.000 delta at tension=0
    // vs the tension=1 baseline). aMax/hScale/kRing/decluster ARE read live per query, so the
    // rebuild is a no-op-equivalent for them beyond the recompute cost.
    ctx.sc.mesh.af = buildAnisoField(ctx.sc.mesh.tin, ctx.sc.mesh.dcel, p);
    result.perValue.push_back(scoreboardAudit(ctx, spec.board));
  }
  ctx.sc.mesh.af = entry; // no knob, and no rebuilt field, leaks past this call
  return result;
}

DeltaGrid sweepDelta(const ScoreboardGrid &baseline, const ScoreboardGrid &swept)
{
  DeltaGrid d{};
  for (int c = 0; c < kGeoCatCount; ++c)
  {
    for (int e = 0; e < kEstColCount; ++e)
    {
      const CatEstStat &b = baseline[static_cast<std::size_t>(c)][static_cast<std::size_t>(e)];
      const CatEstStat &s = swept[static_cast<std::size_t>(c)][static_cast<std::size_t>(e)];
      CatEstDelta &out = d[static_cast<std::size_t>(c)][static_cast<std::size_t>(e)];
      const double bMean = b.n > 0 ? b.sumAbs / b.n : 0.0;
      const double sMean = s.n > 0 ? s.sumAbs / s.n : 0.0;
      out.dMean = sMean - bMean;
      out.dWorst = s.worstAbs - b.worstAbs;
      out.worstMoved = s.worstX != b.worstX || s.worstY != b.worstY;
      out.dBracketViol = s.bracketViol - b.bracketViol;
    }
  }
  return d;
}

CatDihedral categoryDihedral(const ScoreCtx &ctx, const std::vector<GeoCat> &faceCat, GeoCat cat)
{
  CatDihedral d;
  const Stage4Mesh &mesh = ctx.sc.mesh;
  double geoSum = 0.0;
  double naiveSum = 0.0;
  for (int h = 0; h < static_cast<int>(mesh.dcel.halfEdges.size()); ++h)
  {
    if (!freeInCatEdge(mesh, faceCat, cat, h))
    {
      continue;
    }
    const std::optional<std::pair<double, double>> dih = edgeDihedral(mesh, ctx.wf, h, kDihedralMinAngleDeg);
    if (!dih)
    {
      ++d.abstained; // sliver-adjacent: unmeasured, reported (not counted as a smooth 0)
      continue;
    }
    ++d.edges;
    geoSum += dih->first;
    naiveSum += dih->second;
    d.geoWorstDeg = std::max(d.geoWorstDeg, dih->first);
    d.naiveWorstDeg = std::max(d.naiveWorstDeg, dih->second);
  }
  d.geoMeanDeg = d.edges > 0 ? geoSum / d.edges : 0.0;
  d.naiveMeanDeg = d.edges > 0 ? naiveSum / d.edges : 0.0;
  return d;
}

} // namespace leadline
