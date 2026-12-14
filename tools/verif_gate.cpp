// Verification-scene gate (v2, author 2026-07-10): the fixture where every feature is RECOVERABLE
// from chart information BY DESIGN (src/seabed_verif.h; sources in
// docs/refs/SYNTHETIC_FIXTURE_DESIGN_DIGEST.md). Stdout: plot data for plot_skeleton.py
// (GRID/K/P/T/S). Stderr: the recoverability промеры —
//   1. thalweg GEOMETRY: medial axis built on the flat dredged bed vs the true channel axis
//      (mean/max offset of on-axis vertices, off-axis count, coverage of the flat-bed extent);
//   2. thalweg DEPTH: naive P1 and geomorph reads at the recovered axis vertices vs analytic truth
//      (the horizontal project depth) — the case-2 gap the thalweg stage must close from the
//      fairway soundings;
//   3. nearshore Dean strip (NO soundings there by fixture design): naive/geomorph RMSE + signed
//      bias vs truth — P1 chords read SHALLOWER than the convex profile; recovery must deepen it.
// argv: [1] isobath ladder step m (0 = standard {2,5,10}), [2] thinning denom (086; 0 = raw),
//       [3] skeleton prune min-length (WORLD METERS), [4] skeleton DP tolerance (WORLD METERS),
//       [5] fairway sounding step m (0 = none), [6] extrema-sampler soundingStep (60 = the sparse
//       setting the 083 skeleton gate uses so soundings don't break sleeve faces).
// Logic C++; plotting only in Python. Deterministic.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "chart_ops.h"
#include "dcel.h"
#include "geomorph/skeleton.h"
#include "geomorph/wall_zdouble.h"
#include "interpolate/hormann_profile.h"
#include "interpolate/sample.h"
#include "point.h"
#include "quantizer.h"
#include "seabed_verif.h"
#include "stage4.h"
#include "stage4_sampler.h"
#include "tin_field.h"
#include "truth_field.h"

using namespace leadline;

namespace
{

constexpr int kCoverBins = 20;

// Accumulator of промер 1: offset stats of on-axis samples + flat-bed coverage bins.
struct GeoAcc
{
  double yFlatEnd = 0.0;
  bool hit[kCoverBins] = {};
  double offSum = 0.0;
  double offMax = 0.0;
  int nOn = 0;
  int nOff = 0;
};

void accumulateAxisSample(double wx, double wy, const VerifSeabedParams &p, GeoAcc &acc)
{
  const double off = std::fabs(wx - verifChannelAxisX(p, wy));
  if (off > p.bedHalfWidth)
  {
    ++acc.nOff;
    return;
  }
  ++acc.nOn;
  acc.offSum += off;
  acc.offMax = std::max(acc.offMax, off);
  if (wy >= 0.0 && wy < acc.yFlatEnd)
  {
    acc.hit[static_cast<int>(wy / acc.yFlatEnd * kCoverBins)] = true;
  }
}

// One polyline, sampled every ~10 m ALONG its segments (a DP-thinned 100 m piece has only 2
// vertices, so vertex counting would understate coverage).
void samplePolyline(const Stage4Mesh &mesh, const std::vector<Point> &poly, const VerifSeabedParams &p, GeoAcc &acc)
{
  constexpr double kSampleStep = 10.0; // world meters
  for (std::size_t k = 0; k + 1 < poly.size(); ++k)
  {
    const double ax = mesh.quant.toWorldX(poly[k].x);
    const double ay = mesh.quant.toWorldY(poly[k].y);
    const double bx = mesh.quant.toWorldX(poly[k + 1].x);
    const double by = mesh.quant.toWorldY(poly[k + 1].y);
    const int nSteps = 1 + static_cast<int>(std::hypot(bx - ax, by - ay) / kSampleStep);
    for (int s = 0; s <= nSteps; ++s)
    {
      const double t = static_cast<double>(s) / nSteps;
      accumulateAxisSample(ax + (bx - ax) * t, ay + (by - ay) * t, p, acc);
    }
  }
}

// Промер 1: does the recovered thalweg lie ON the true axis, and how much of the flat bed does it
// cover? On-axis = within the flat-bed half-width; the bed exists while Dean depth < projectDepth.
void measureThalwegGeometry(const Stage4Mesh &mesh, const std::vector<std::vector<Point>> &polys,
                            const VerifSeabedParams &p)
{
  GeoAcc acc;
  acc.yFlatEnd = std::pow(p.projectDepth / p.deanA, 1.5);
  for (const std::vector<Point> &poly : polys)
  {
    samplePolyline(mesh, poly, p, acc);
  }
  int covered = 0;
  for (const bool h : acc.hit)
  {
    covered += h ? 1 : 0;
  }
  std::fprintf(stderr,
               "  thalweg geometry (10 m samples): on-axis=%d mean-offset=%.1f max=%.1f m | off-axis(>%.0f m)=%d | "
               "flat-bed coverage %d/%d bins (bed ends at y=%.0f)\n",
               acc.nOn, acc.nOn > 0 ? acc.offSum / acc.nOn : 0.0, acc.offMax, p.bedHalfWidth, acc.nOff, covered,
               kCoverBins, acc.yFlatEnd);
}

// Mean/max accumulator of an absolute error stream.
struct MeanMax
{
  double sum = 0.0;
  double max = 0.0;
  int n = 0;
  void add(double e)
  {
    sum += std::fabs(e);
    max = std::max(max, std::fabs(e));
    ++n;
  }
  [[nodiscard]] double mean() const { return n > 0 ? sum / n : 0.0; }
};

// Промер 2: depth along the recovered thalweg — is the horizontal project depth reachable from the
// chart (fairway soundings are CDT nodes; between them P1/geomorph must hold the bed level)?
void measureThalwegDepth(const Stage4Mesh &mesh, const WallField &wf, const std::vector<std::vector<Point>> &polys,
                         const VerifSeabedParams &p)
{
  MeanMax naive;
  MeanMax geo;
  int hint = 0;
  for (const std::vector<Point> &poly : polys)
  {
    for (const Point &q : poly)
    {
      const double wx = mesh.quant.toWorldX(q.x);
      const double wy = mesh.quant.toWorldY(q.y);
      if (std::fabs(wx - verifChannelAxisX(p, wy)) > p.bedHalfWidth)
      {
        continue; // off-axis fragment: geometry промер counts it, depth промер stays on the bed
      }
      const int f = locateFace(mesh.dcel, q, hint);
      if (f < 0)
      {
        continue;
      }
      hint = f;
      const double zTruth = verifSeabedDepth(p, wx, wy);
      naive.add(baryDepth(mesh.tin, f, q) - zTruth);
      geo.add(geomorphDepthAt(mesh, wf, f, q) - zTruth);
    }
  }
  std::fprintf(stderr, "  thalweg depth vs truth (n=%d): naive mean=%.2f max=%.2f m | geomorph mean=%.2f max=%.2f m\n",
               naive.n, naive.mean(), naive.max, geo.mean(), geo.max);
}

// RMSE + signed-bias accumulator of a signed error stream.
struct RmseBias
{
  double sq = 0.0;
  double bias = 0.0;
  int n = 0;
  void add(double d)
  {
    sq += d * d;
    bias += d;
    ++n;
  }
  [[nodiscard]] double rmse() const { return n > 0 ? std::sqrt(sq / n) : 0.0; }
  [[nodiscard]] double meanBias() const { return n > 0 ? bias / n : 0.0; }
};

// Node of the natural (undredged) sounding-free Dean strip: shallower than the no-sounding cut and
// outside the full dredge-cut corridor.
bool inNearshoreStrip(const TruthField &t, int i, int j, const VerifSeabedParams &p)
{
  const double corridor = p.bedHalfWidth + p.projectDepth / p.sideSlope;
  return t.at(i, j) < p.nearshoreNoSoundingDepth &&
         std::fabs(t.worldX(i) - verifChannelAxisX(p, t.worldY(j))) > corridor;
}

// Промер 3: the sounding-free Dean strip. P1 reads shallower than the convex profile (chord under
// concave h(y)); the промер prints how much depth recovery must add, what geomorph does today, and
// what the HSS profile prior (091, its exact home turf: the paper's no-soundings assumption HOLDS
// here by fixture design) would do. HSS falls back to naive where the strip is not rung-bounded.
void measureNearshore(const Stage4Mesh &mesh, const WallField &wf, const TruthField &t, const VerifSeabedParams &p,
                      const LevelLines &ll)
{
  RmseBias naive;
  RmseBias geo;
  RmseBias horm;
  int hormCovered = 0;
  int hint = 0;
  for (int j = 0; j < t.ny(); j += 2)
  {
    for (int i = 0; i < t.nx(); i += 2)
    {
      if (!inNearshoreStrip(t, i, j, p))
      {
        continue;
      }
      const Point q = mesh.quant.toGrid(t.worldX(i), t.worldY(j));
      const int f = locateFace(mesh.dcel, q, hint);
      if (f < 0)
      {
        continue;
      }
      hint = f;
      const double zN = baryDepth(mesh.tin, f, q);
      naive.add(zN - t.at(i, j));
      geo.add(geomorphDepthAt(mesh, wf, f, q) - t.at(i, j));
      const HormannSample hs = hormannAtDepth(ll, {static_cast<double>(q.x), static_cast<double>(q.y)}, zN);
      hormCovered += hs.ok ? 1 : 0;
      horm.add((hs.ok ? hs.c1 : zN) - t.at(i, j));
    }
  }
  std::fprintf(stderr,
               "  nearshore strip (depth<%.0f, no soundings by design, n=%d): naive rmse=%.3f bias=%+.3f | "
               "geomorph rmse=%.3f bias=%+.3f | hormC1 rmse=%.3f bias=%+.3f (covered %d) m\n",
               p.nearshoreNoSoundingDepth, naive.n, naive.rmse(), naive.meanBias(), geo.rmse(), geo.meanBias(),
               horm.rmse(), horm.meanBias(), hormCovered);
}

// Flat-class eye (F layer): pit/bank verdict of floodFlatClass per flat face — the gate must SHOW
// which pockets the thalweg builder considers channel-bottom, not just where the axis survived.
void emitFlatClasses(const Stage4Mesh &mesh)
{
  const std::vector<int> cls = floodFlatClass(mesh.tin, mesh.dcel);
  const std::vector<Triangle> &tris = mesh.tin.ct.mesh.triangles;
  const std::vector<Point> &v = mesh.tin.ct.mesh.vertices;
  int pit = 0;
  int bank = 0;
  for (std::size_t f = 0; f < cls.size(); ++f)
  {
    if (cls[f] == 0)
    {
      continue;
    }
    pit += cls[f] == 1 ? 1 : 0;
    bank += cls[f] == 2 ? 1 : 0;
    const Triangle &t = tris[f];
    const double cx =
        (v[static_cast<std::size_t>(t.a)].x + v[static_cast<std::size_t>(t.b)].x + v[static_cast<std::size_t>(t.c)].x) /
        3.0;
    const double cy =
        (v[static_cast<std::size_t>(t.a)].y + v[static_cast<std::size_t>(t.b)].y + v[static_cast<std::size_t>(t.c)].y) /
        3.0;
    std::printf("F %.2f %.2f %d\n", mesh.quant.toWorldX(static_cast<std::int64_t>(cx)),
                mesh.quant.toWorldY(static_cast<std::int64_t>(cy)), cls[f]);
  }
  std::fprintf(stderr, "  flat classes: pit=%d bank=%d\n", pit, bank);
}

void emitGridAndContours(const TruthField &truth, const Stage4Mesh &mesh)
{
  std::printf("GRID %d %d\n", truth.nx(), truth.ny());
  for (int j = 0; j < truth.ny(); ++j)
  {
    for (int i = 0; i < truth.nx(); ++i)
    {
      std::printf("%.2f %.2f %.4f\n", truth.worldX(i), truth.worldY(j), truth.at(i, j));
    }
  }
  const Quantizer &quant = mesh.quant;
  for (const Contour &c : mesh.chart.contours)
  {
    for (const Segment &s : c.segments)
    {
      std::printf("K %.2f %.2f %.2f %.2f\n", quant.toWorldX(s.a.x), quant.toWorldY(s.a.y), quant.toWorldX(s.b.x),
                  quant.toWorldY(s.b.y));
    }
  }
}

void emitAxesAndSoundings(const TruthField &truth, const Stage4Mesh &mesh, const std::vector<std::vector<Point>> &polys,
                          const VerifSeabedParams &p)
{
  const Quantizer &quant = mesh.quant;
  for (const std::vector<Point> &poly : polys)
  {
    std::printf("P");
    for (const Point &q : poly)
    {
      std::printf(" %.2f %.2f", quant.toWorldX(q.x), quant.toWorldY(q.y));
    }
    std::printf("\n");
  }
  // Truth axis only while the channel physically EXISTS (cut deeper than Dean bed) — drawing the
  // axis formula past yFlatEnd would show a "missed" channel that is not there.
  const double yFlatEnd = std::pow(p.projectDepth / p.deanA, 1.5);
  std::printf("T");
  for (double y = 0.0; y <= std::min(yFlatEnd, truth.worldY(truth.ny() - 1)); y += 20.0)
  {
    std::printf(" %.2f %.2f", verifChannelAxisX(p, y), y);
  }
  std::printf("\n");
  for (const Sounding &s : mesh.chart.soundings)
  {
    if (s.role == SoundingRole::Cartographic)
    {
      std::printf("S %.2f %.2f %.2f\n", quant.toWorldX(s.pos.x), quant.toWorldY(s.pos.y), s.depth);
    }
  }
}

// v2 chart fabrication options from CLI: ladder (0 = the standard non-uniform {2,5,10}), 086
// thinning, extrema-sampler step (60 = the sparse 083-gate setting).
ChartBuildOptions verifChartOpts(double step, double denom, int soundingStep)
{
  ChartBuildOptions opts;
  opts.levels = step > 0.0 ? ladderLevels(step, 10.0) : std::vector<double>{2.0, 5.0, 10.0};
  opts.soundingStep = soundingStep;
  opts.targetScaleDenom = denom;
  opts.smoothContourCorners = true;
  opts.depareZmin = 2.0;
  opts.depareZmax = 10.0;
  return opts;
}

} // namespace

int main(int argc, char **argv)
{
  const double step = argc > 1 ? std::atof(argv[1]) : 0.0;
  const double denom = argc > 2 ? std::atof(argv[2]) : 0.0;
  const double minLengthM = argc > 3 ? std::atof(argv[3]) : 20.0; // world meters (scale-blind grid
  const double tolM = argc > 4 ? std::atof(argv[4]) : 2.0;        // units bit the ENC promер once)
  VerifSeabedParams p;
  if (argc > 5)
  {
    p.axisSoundingStep = std::atof(argv[5]); // 0 = no fairway soundings (A/B: geometry vs depth info)
  }
  const GridSpec spec{401, 401, 0.0, 0.0, 2.5, 2.5};
  const TruthField truth = sampleVerifSeabed(p, spec);
  const Quantizer quant(1000.0, 0.0, 0.0);
  const ChartBuildOptions opts = verifChartOpts(step, denom, argc > 6 ? std::atoi(argv[6]) : 10);
  const SparseChart chart = buildVerifChart(truth, p, quant, opts);
  const Stage4Mesh mesh = buildMeshFromChart(chart);
  const WallField wf = buildWallField(mesh.dcel, mesh.tin);
  // Axis geometry from the soundings-free scaffold (#120); depth промеры still read the PRODUCT mesh.
  const std::vector<AxisSegment> thalweg = thalwegFromChart(chart);
  const std::vector<std::vector<Point>> polys =
      skeletonPolylines(pruneSkeletonComponents(thalweg, minLengthM * chart.scaleX), tolM * chart.scaleX);
  std::fprintf(stderr, "verif scene: levels=%zu (step %.1f, thin %.0fk) soundings=%zu meshNodes=%zu thalwegSegs=%zu\n",
               opts.levels.size(), step, denom / 1000.0, chart.soundings.size(), mesh.tin.depth.size(), thalweg.size());
  measureThalwegGeometry(mesh, polys, p);
  measureThalwegDepth(mesh, wf, polys, p);
  measureNearshore(mesh, wf, truth, p, buildLevelLines(chart));
  emitGridAndContours(truth, mesh);
  emitAxesAndSoundings(truth, mesh, polys, p);
  emitFlatClasses(mesh);
  return 0;
}
