// crossband_bench (#149): evaluate a coarse Usage Band 3/4 chart surface against the overlapping
// fine Band 5 ENC cell as independent ground truth. Both cells carry absolute georeference in the
// chart's first line (GEOREF lon0 lat0 mx my — enc_to_chart.py), so truth geometry maps into the
// coarse world frame by a per-axis affine: x_c = x_t*(mx_c/mx_t) + (lon0_t-lon0_c)*mx_c.
//
// Metrics (all in world metres, text only, deterministic):
//   snd   — depth error at Band-5 SOUNDG positions: mean_abs / rmse / p95_abs / p95_over
//           (over-depth = max(0, predicted - true), the dangerous direction) + max_over,
//           split into ladder-bracketed (true depth inside [minL, maxL]) vs unbracketed;
//   iso   — Band-5 isobath at a level ABSENT from the coarse ladder: reconstruct that level from
//           the surface and measure horizontal deviation both ways + the isobath-eye stats
//           (components/tiny islands/mean turning angle) against the truth segmentions' own;
//   shape — hidden-isobath bench (--holdout): hold a charted rung out of the coarse chart, rebuild
//           the variant surface on the thinned chart, reconstruct the hidden rung through it and
//           measure plan-view deviation in world metres. This is the OBJECTIVE axis (#154);
//   guard — depth error at Band-5 SOUNDG positions, split into insertion-affected vs untouched
//           samples (plus --records, a per-sounding table the summarizer joins across variants);
//   surf  — mesh size vs originals (vertex growth) and wall seconds of the mesh build.
//
// Promotion rule (#154, DECISIONS 2026-12-04): the shape axis decides; the depth guard is a
// catastrophe tripwire, not a scoring instrument. Depth sanity is enforced by construction (rung
// brackets, DEPARE clamps, pinned soundings). `--records` plus `summarize_corpus_154.py` produce the
// two-axis corpus table.
//
// usage: crossband_bench --coarse B4.chart --truth B5.chart [--variant
// naive|canonical|canonicaltopo|strip|tension|oracle]
//                        [--holdout L] [--iso-step M] [--sample-step M] [--records PATH] [--iso-records PATH]
//                        [--iso-lines PATH]
//                        [--holdout-plot PATH]
// --variant names are the #161 product registry entries; scheduler ablations are schema flags on
// `canonical` (for example `--variant canonical --sched-coarse-only` is the P1 flip control). `canonicaltopo`
// is a bench-only raw-topology diagnostic control outside the registry. `oracle` is not a surface method:
// it is the bench-only hidden-rung ceiling probe over the naive registry surface.
// --holdout L additionally runs the in-chart hidden-isobath bench (recon/ref ratios for the
// Scorecard) on the same surface parameters — one process prints the whole column.
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <limits>
#include <map>
#include <numeric>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "chart_quantizer.h"
#include "chart_reader.h"
#include "contour_tin.h"
#include "contour_types.h"
#include "dcel.h"
#include "densify.h"
#include "geomorph/flat_correct.h"
#include "geomorph/segment_index.h"
#include "interpolate/aniso_estimator.h"
#include "interpolate/curved_tin.h"
#include "interpolate/depare_index.h"
#include "interpolate/insert_scheduler.h"
#include "interpolate/sample.h"
#include "interpolate/strip_common.h"
#include "params/param_schema.h"
#include "params/provenance.h"
#include "stage4_mesh.h"
#include "validate/iso_eye.h"
#include "validate/strip_bench.h"

using namespace leadline;

namespace
{

struct Georef
{
  double lon0 = 0.0;
  double lat0 = 0.0;
  double mx = 0.0;
  double my = 0.0;
};

// First chart line only: "... GEOREF lon0=<int> lat0=<int> mx=<g> my=<g>" (readChart ignores it).
bool readGeoref(const std::string &path, Georef &g)
{
  std::ifstream in(path);
  std::string line;
  if (!std::getline(in, line))
  {
    return false;
  }
  std::size_t pos = line.find("GEOREF");
  if (pos == std::string::npos)
  {
    return false;
  }
  return std::sscanf(line.c_str() + pos, "GEOREF lon0=%lf lat0=%lf mx=%lf my=%lf", &g.lon0, &g.lat0, &g.mx, &g.my) == 4;
}

struct Affine
{
  double sx = 1.0;
  double tx = 0.0;
  double sy = 1.0;
  double ty = 0.0;
};

// Truth world (metres, truth frame) -> coarse world (metres, coarse frame), per axis. lon0/lat0
// are S-57 integer degrees (deg * 1e7) — the 1e-7 recovers degrees before the metres conversion.
Affine truthToCoarse(const Georef &c, const Georef &t)
{
  Affine a;
  a.sx = c.mx / t.mx;
  a.tx = (t.lon0 - c.lon0) * 1e-7 * c.mx;
  a.sy = c.my / t.my;
  a.ty = (t.lat0 - c.lat0) * 1e-7 * c.my;
  return a;
}

struct Args
{
  std::string coarsePath;
  std::string truthPath;
  std::string variant = "naive";
  double holdout = 0.0;           // --holdout L: hidden-isobath bench level (0 = middle charted rung)
  bool holdoutBench = false;      // --holdout given: run the shape axis (the objective)
  std::string recordsPath;        // --records PATH: per-truth-sounding table for the two-axis summarizer
  std::string isoRecordsPath;     // --iso-records PATH: per-sample truth-isobath table (A/B joins)
  std::string isoLinesPath;       // --iso-lines PATH: the variant's own isobath segments read by the positional metric
  std::string sectionPath;        // --section X1 Y1 X2 Y2 PATH: surface + containing-face corners along a line
  std::string holdoutSectionPath; // --holdout-section PATH: same line through the holdout (thinned) mesh
  std::array<double, 4> section{};
  double ladderMin = 0.0; // coarse ladder bounds, filled after the charts load
  double ladderMax = 0.0;
  std::string holdoutPlotPath;    // --holdout-plot PATH: deterministic rows for plan crops + sections
  std::string holdoutRecordsPath; // --holdout-records PATH: per-sample hidden-rung deviation rows
  double plotCenterX = -1.0;      // --plot-center X Y: fixed crop centre for cross-variant comparable renders
  double plotCenterY = -1.0;      //   (negative = per-variant worst site, the bench default)
  double isoStep = 25.0;
  double sampleStep = 25.0;              // --sample-step M: hidden-rung deviation sampling step
  int oracleBudget = 1024;               // --oracle-budget N: hidden-rung oracle samples in the holdout bench
  double oracleDepthOffsetFrac = 0.0001; // --oracle-depth-offset-frac F: extraction-degeneracy offset
  bool exactLevelEdges = false;          // --exact-level-edges: #156 phase-0 extraction probe
  bool curveChordControl = false;        // --curve-chord-control: #231 lab control on the holdout chart
  SurfaceParams surface;                 // schema-owned scheduler/tension generation knobs (#162)
};

bool canonicalTopologyControl(const std::string &variant);

bool parseSchemaFlag(int &i, int argc, char **argv, SurfaceParams &params, std::string &error)
{
  bool negated = false;
  const params::ParamSpec *spec = params::findCliParam(argv[i], negated);
  if (spec == nullptr)
    return false;
  std::string nextValue;
  const std::string *next = nullptr;
  if (i + 1 < argc)
  {
    nextValue = argv[i + 1];
    next = &nextValue;
  }
  const params::CliParamResult r = params::applySurfaceCliParam(params, argv[i], next);
  if (r.consumedValue && next != nullptr)
    ++i;
  if (!r.ok)
    error = r.error;
  return true;
}

bool parseArgs(int argc, char **argv, Args &a)
{
  for (int i = 1; i < argc; ++i)
  {
    const std::string arg = argv[i];
    std::string schemaError;
    if (parseSchemaFlag(i, argc, argv, a.surface, schemaError))
    {
      if (!schemaError.empty())
      {
        std::fprintf(stderr, "crossband_bench: %s\n", schemaError.c_str());
        return false;
      }
      continue;
    }
    if (arg == "--coarse" && i + 1 < argc)
    {
      a.coarsePath = argv[++i];
    }
    else if (arg == "--truth" && i + 1 < argc)
    {
      a.truthPath = argv[++i];
    }
    else if (arg == "--variant" && i + 1 < argc)
    {
      a.variant = argv[++i];
    }
    else if (arg == "--curve-chord-control")
    {
      a.curveChordControl = true;
    }
    else if (arg == "--c1-variant" && i + 1 < argc)
    {
      a.surface.c1.variant = std::atoi(argv[++i]);
    }
    else if (arg == "--c1-exact-opposite-cubic")
    {
      a.surface.c1.exactOppositeCubic = true;
    }
    else if (arg == "--c1-micro-pair-fix")
    {
      a.surface.c1.microPairFix = true;
    }
    else if (arg == "--c1-bridge-constrained")
    {
      a.surface.c1.bridgeConstrained = true;
    }
    else if (arg == "--holdout" && i + 1 < argc)
    {
      a.holdoutBench = true;
      a.holdout = std::atof(argv[++i]);
    }
    else if (arg == "--records" && i + 1 < argc)
    {
      a.recordsPath = argv[++i];
    }
    else if (arg == "--holdout-records" && i + 1 < argc)
    {
      a.holdoutRecordsPath = argv[++i];
    }
    else if (arg == "--iso-records" && i + 1 < argc)
    {
      a.isoRecordsPath = argv[++i];
    }
    else if (arg == "--iso-lines" && i + 1 < argc)
    {
      a.isoLinesPath = argv[++i];
    }
    else if (arg == "--section" && i + 5 < argc)
    {
      for (double &v : a.section)
      {
        v = std::atof(argv[++i]);
      }
      a.sectionPath = argv[++i];
    }
    else if (arg == "--holdout-section" && i + 1 < argc)
    {
      a.holdoutSectionPath = argv[++i];
    }
    else if (arg == "--iso-step" && i + 1 < argc)
    {
      a.isoStep = std::atof(argv[++i]);
    }
    else if (arg == "--sample-step" && i + 1 < argc)
    {
      a.sampleStep = std::atof(argv[++i]);
    }
    else if (arg == "--oracle-budget" && i + 1 < argc)
    {
      a.oracleBudget = std::atoi(argv[++i]);
    }
    else if (arg == "--oracle-depth-offset-frac" && i + 1 < argc)
    {
      a.oracleDepthOffsetFrac = std::atof(argv[++i]);
    }
    else if (arg == "--exact-level-edges")
    {
      a.exactLevelEdges = true;
    }
    else if (arg == "--holdout-plot" && i + 1 < argc)
    {
      a.holdoutPlotPath = argv[++i];
    }
    else if (arg == "--plot-center" && i + 2 < argc)
    {
      a.plotCenterX = std::atof(argv[++i]);
      a.plotCenterY = std::atof(argv[++i]);
    }
    else
    {
      return false;
    }
  }
  return !a.coarsePath.empty() && !a.truthPath.empty() &&
         (findSurfaceMethod(a.variant) != nullptr || a.variant == "oracle" || canonicalTopologyControl(a.variant));
}

// Densified coarse surface per --variant. The surface itself comes only from the #161 product
// registry; the bench adds mesh diagnostics around it and carries the appended Steiner nodes so
// strata can attribute errors to the insertions.
struct VariantBuild
{
  Stage4Mesh mesh;
  std::vector<Point> inserted;
};

SchedulerParams schedulerParamsFromArgs(const Args &args) { return args.surface.scheduler; }

bool canonicalTopologyControl(const std::string &variant) { return variant == "canonicaltopo"; }

Stage4Mesh meshFromRegistrySurface(SurfaceBuild &surface, const SparseChart &chart)
{
  Dcel dcel = buildDcel(surface.tin.ct);
  AnisoField af = buildAnisoField(surface.tin, dcel, AnisoParams{});
  const Quantizer quant = quantizerFromChart(chart);
  return Stage4Mesh{std::move(surface.tin), std::move(dcel), std::move(af), quant, chart};
}

VariantBuild buildVariant(const SparseChart &chart, const std::string &variant, const Args &args)
{
  const SurfaceMethodInfo *info = findSurfaceMethod(variant);
  const surface::SurfaceMethod method = info != nullptr ? info->method : surface::SurfaceMethod::Naive;
  SurfaceBuild surface = canonicalTopologyControl(variant) ? buildCanonicalTopologyControlSurface(chart, args.surface)
                                                           : buildSurface(chart, method, args.surface);
  const std::size_t orig = static_cast<std::size_t>(surface.originalNodeCount);
  std::vector<Point> inserted;
  if (orig < surface.input.nodes.size())
  {
    inserted.assign(surface.input.nodes.begin() + static_cast<std::ptrdiff_t>(orig), surface.input.nodes.end());
  }
  if (!surface.detail.empty())
  {
    std::fprintf(stderr, "XB surface method=%s detail=%s\n", variant.c_str(), surface.detail.c_str());
  }
  Stage4Mesh mesh = meshFromRegistrySurface(surface, chart);
  return VariantBuild{std::move(mesh), inserted};
}

struct ErrStats
{
  static constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();
  int n = 0;
  double meanAbs = kNaN;
  double rmse = kNaN;
  double p95Abs = kNaN;
  double p95Over = kNaN;
  double maxOver = kNaN;
};

ErrStats finishErr(std::vector<double> absE, std::vector<double> over)
{
  ErrStats out;
  out.n = static_cast<int>(absE.size());
  if (absE.empty())
  {
    return out;
  }
  out.meanAbs = 0.0;
  double sumSq = 0.0;
  for (const double e : absE)
  {
    out.meanAbs += e;
    sumSq += e * e;
  }
  out.meanAbs /= static_cast<double>(out.n);
  out.rmse = std::sqrt(sumSq / static_cast<double>(out.n));
  std::sort(absE.begin(), absE.end());
  out.p95Abs = absE[static_cast<std::size_t>(std::ceil(0.95 * static_cast<double>(out.n))) - 1];
  if (!over.empty())
  {
    std::sort(over.begin(), over.end());
    out.p95Over = over[static_cast<std::size_t>(std::ceil(0.95 * static_cast<double>(over.size()))) - 1];
    out.maxOver = over.back();
  }
  return out;
}

// Depth error population at truth SOUNDG positions located in the coarse surface.
void evalSoundings(const Stage4Mesh &mesh, const SparseChart &truth, const Affine &aff, double ladderMin,
                   double ladderMax)
{
  std::vector<double> absAll;
  std::vector<double> overAll;
  std::vector<double> absBr;
  std::vector<double> overBr;
  std::vector<double> absUn;
  int inHull = 0;
  int hint = 0;
  for (const Sounding &s : truth.soundings)
  {
    const double wx = aff.sx * static_cast<double>(s.pos.x) / truth.scaleX + aff.tx;
    const double wy = aff.sy * static_cast<double>(s.pos.y) / truth.scaleY + aff.ty;
    const Point q = mesh.quant.toGrid(wx, wy);
    const std::optional<double> z = sampleDepth(mesh.tin, mesh.dcel, q, hint);
    if (!z.has_value())
    {
      continue;
    }
    hint = 0;
    ++inHull;
    const double e = *z - s.depth; // positive: surface DEEPER than the measured seabed
    absAll.push_back(std::abs(e));
    overAll.push_back(std::max(0.0, e));
    if (s.depth >= ladderMin && s.depth <= ladderMax)
    {
      absBr.push_back(std::abs(e));
      overBr.push_back(std::max(0.0, e));
    }
    else
    {
      absUn.push_back(std::abs(e));
    }
  }
  const ErrStats all = finishErr(absAll, overAll);
  const ErrStats br = finishErr(absBr, overBr);
  const ErrStats un = finishErr(absUn, {});
  std::fprintf(stderr, "XB snd n=%d in_hull=%d mean_abs=%.3f rmse=%.3f p95_abs=%.3f p95_over=%.3f max_over=%.3f\n",
               all.n, inHull, all.meanAbs, all.rmse, all.p95Abs, all.p95Over, all.maxOver);
  std::fprintf(stderr, "XB snd_bracketed n=%d mean_abs=%.3f rmse=%.3f p95_over=%.3f\n", br.n, br.meanAbs, br.rmse,
               br.p95Over);
  std::fprintf(stderr, "XB snd_unbracketed n=%d mean_abs=%.3f\n", un.n, un.meanAbs);
}

// Deviation between two world-metre segment sets, sampled at ~stepM (both directions reported).
void isoDeviation(const std::vector<Segment> &recon, const std::vector<Segment> &truthSegs, const Quantizer &quant,
                  double stepM)
{
  auto toPairs = [&quant](const std::vector<Segment> &segs)
  {
    std::vector<std::pair<std::array<double, 2>, std::array<double, 2>>> out;
    for (const Segment &s : segs)
    {
      out.push_back({{quant.toWorldX(s.a.x), quant.toWorldY(s.a.y)}, {quant.toWorldX(s.b.x), quant.toWorldY(s.b.y)}});
    }
    return out;
  };
  const SegmentIndex reconIdx = [&toPairs, &recon]()
  {
    SegmentIndex i;
    i.build(toPairs(recon));
    return i;
  }();
  const SegmentIndex truthIdx = [&toPairs, &truthSegs]()
  {
    SegmentIndex i;
    i.build(toPairs(truthSegs));
    return i;
  }();
  auto sample = [](const std::vector<Segment> &segs, const Quantizer &q, double step)
  {
    std::vector<std::array<double, 2>> out;
    for (const Segment &s : segs)
    {
      const double ax = q.toWorldX(s.a.x);
      const double ay = q.toWorldY(s.a.y);
      const double bx = q.toWorldX(s.b.x);
      const double by = q.toWorldY(s.b.y);
      const double len = std::hypot(bx - ax, by - ay);
      const int n = std::max(1, static_cast<int>(std::ceil(len / step)));
      for (int k = 0; k <= n; ++k)
      {
        const double t = static_cast<double>(k) / n;
        out.push_back({ax + t * (bx - ax), ay + t * (by - ay)});
      }
    }
    return out;
  };
  double sumReconToTruth = 0.0;
  std::vector<double> devRecon;
  for (const std::array<double, 2> &p : sample(recon, quant, stepM))
  {
    std::array<double, 2> q{};
    const double d =
        truthIdx.nearest(p, q) ? std::hypot(q[0] - p[0], q[1] - p[1]) : std::numeric_limits<double>::infinity();
    if (std::isfinite(d))
    {
      devRecon.push_back(d);
      sumReconToTruth += d;
    }
  }
  double sumTruthToRecon = 0.0;
  int nTruth = 0;
  std::vector<double> devTruth;
  for (const std::array<double, 2> &p : sample(truthSegs, quant, stepM))
  {
    std::array<double, 2> q{};
    const double d =
        reconIdx.nearest(p, q) ? std::hypot(q[0] - p[0], q[1] - p[1]) : std::numeric_limits<double>::infinity();
    if (std::isfinite(d))
    {
      devTruth.push_back(d);
      sumTruthToRecon += d;
      ++nTruth;
    }
  }
  auto p95 = [](std::vector<double> v)
  {
    if (v.empty())
    {
      return 0.0;
    }
    std::sort(v.begin(), v.end());
    return v[static_cast<std::size_t>(std::ceil(0.95 * static_cast<double>(v.size()))) - 1];
  };
  std::fprintf(stderr, "XB iso_dev recon_to_truth n=%zu mean=%.3f p95=%.3f\n", devRecon.size(),
               devRecon.empty() ? 0.0 : sumReconToTruth / static_cast<double>(devRecon.size()), p95(devRecon));
  std::fprintf(stderr, "XB iso_dev truth_to_recon n=%d mean=%.3f p95=%.3f\n", nTruth,
               nTruth ? sumTruthToRecon / nTruth : 0.0, p95(devTruth));
}

// ---- Truth-isobath axis (#195 follow-up): the Band-5 chart's own isobaths, sampled where the truth chart
// draws them (so the population is clipped to truth coverage by construction), evaluated on the variant
// surface. err = z(variant) - level; horiz = |err| / local face slope, a local estimate of how far the
// variant's level-L isobath sits from the truth isobath. Identical sample order for every variant of a
// pair, so --iso-records tables join point by point (A/B between variants, no naive normalization).
struct TruthIsoSample
{
  std::size_t idx = 0;
  double level = 0.0;
  double wx = 0.0;
  double wy = 0.0;
  double z = 0.0;
  double err = 0.0;
  double horiz = 0.0;
  double pos = 0.0; // distance to the variant's own level isobath (extracted at level + kIsoPosEps), capped
  bool bracketed = false;
  bool affected = false;
};

struct TruthIsoCtx
{
  const Stage4Mesh *mesh = nullptr;
  const strip_detail::SoundingGrid *steiner = nullptr;
  double ladderMin = 0.0;
  double ladderMax = 0.0;
  int hint = 0;
};

// Magnitude of the P1 gradient of face f in metres of depth per world metre.
double faceSlopeMag(const Stage4Mesh &mesh, int f)
{
  const Triangle &t = mesh.tin.ct.mesh.triangles[static_cast<std::size_t>(f)];
  const std::vector<Point> &v = mesh.tin.ct.mesh.vertices;
  const auto wx = [&](int i) { return mesh.quant.toWorldX(v[static_cast<std::size_t>(i)].x); };
  const auto wy = [&](int i) { return mesh.quant.toWorldY(v[static_cast<std::size_t>(i)].y); };
  const auto z = [&](int i) { return mesh.tin.depth[static_cast<std::size_t>(i)]; };
  const double x21 = wx(t.b) - wx(t.a), x31 = wx(t.c) - wx(t.a);
  const double y21 = wy(t.b) - wy(t.a), y31 = wy(t.c) - wy(t.a);
  const double z21 = z(t.b) - z(t.a), z31 = z(t.c) - z(t.a);
  const double det = x21 * y31 - x31 * y21;
  if (std::abs(det) < 1e-12)
  {
    return 0.0;
  }
  return std::hypot((z21 * y31 - z31 * y21) / det, (x21 * z31 - x31 * z21) / det);
}

void sampleTruthPoint(TruthIsoCtx &ctx, double level, double wx, double wy, std::vector<TruthIsoSample> &out)
{
  const Stage4Mesh &mesh = *ctx.mesh;
  const Point q = mesh.quant.toGrid(wx, wy);
  const int f = locateFace(mesh.dcel, q, ctx.hint);
  if (f < 0)
  {
    return;
  }
  ctx.hint = f;
  TruthIsoSample s;
  s.idx = out.size();
  s.level = level;
  s.wx = wx;
  s.wy = wy;
  s.z = baryDepth(mesh.tin, f, q);
  s.err = s.z - level;
  s.horiz = std::min(5000.0, std::abs(s.err) / std::max(1e-6, faceSlopeMag(mesh, f)));
  s.bracketed = level >= ctx.ladderMin && level <= ctx.ladderMax;
  s.affected = ctx.steiner->nearestWithinM(q, 150.0) <= 150.0;
  out.push_back(s);
}

std::vector<TruthIsoSample> sampleTruthIsobaths(TruthIsoCtx &ctx, const SparseChart &truth, const Affine &aff,
                                                double stepM)
{
  std::vector<TruthIsoSample> out;
  for (const Contour &c : truth.contours)
  {
    if (c.level <= 0.0)
    {
      continue; // coastline datum: a wall in the coarse chart, not an interpolated isobath
    }
    for (const Segment &sg : c.segments)
    {
      const double ax = aff.sx * static_cast<double>(sg.a.x) / truth.scaleX + aff.tx;
      const double ay = aff.sy * static_cast<double>(sg.a.y) / truth.scaleY + aff.ty;
      const double bx = aff.sx * static_cast<double>(sg.b.x) / truth.scaleX + aff.tx;
      const double by = aff.sy * static_cast<double>(sg.b.y) / truth.scaleY + aff.ty;
      const int n = std::max(1, static_cast<int>(std::ceil(std::hypot(bx - ax, by - ay) / stepM)));
      for (int k = 0; k < n; ++k)
      {
        const double t = static_cast<double>(k) / n;
        sampleTruthPoint(ctx, c.level, ax + t * (bx - ax), ay + t * (by - ay), out);
      }
    }
  }
  return out;
}

struct TruthIsoStats
{
  int n = 0;
  double meanAbs = 0.0;
  double bias = 0.0;
  double horizMean = 0.0;
  double horizP50 = 0.0;
  double horizP95 = 0.0;
};

TruthIsoStats truthIsoStats(const std::vector<TruthIsoSample> &v, bool affectedOnly)
{
  TruthIsoStats st;
  std::vector<double> h;
  for (const TruthIsoSample &s : v)
  {
    if (!s.bracketed || (affectedOnly && !s.affected))
    {
      continue;
    }
    ++st.n;
    st.meanAbs += std::abs(s.err);
    st.bias += s.err;
    h.push_back(s.horiz);
  }
  if (st.n == 0)
  {
    return st;
  }
  st.meanAbs /= st.n;
  st.bias /= st.n;
  st.horizMean = std::accumulate(h.begin(), h.end(), 0.0) / static_cast<double>(h.size());
  std::sort(h.begin(), h.end());
  st.horizP50 = h[h.size() / 2];
  st.horizP95 = h[static_cast<std::size_t>(std::ceil(0.95 * static_cast<double>(h.size()))) - 1];
  return st;
}

void writeTruthIsoRecords(const std::string &path, const std::vector<TruthIsoSample> &v)
{
  std::ofstream os(path);
  os << "idx\tlevel\twx\twy\tz\terr\thoriz\tbracketed\taffected\tpos\n";
  for (const TruthIsoSample &s : v)
  {
    os << s.idx << '\t' << s.level << '\t' << s.wx << '\t' << s.wy << '\t' << s.z << '\t' << s.err << '\t' << s.horiz
       << '\t' << (s.bracketed ? 1 : 0) << '\t' << (s.affected ? 1 : 0) << '\t' << s.pos << '\n';
  }
}

// Positional truth-isobath metric: distance from each truth isobath sample to the variant surface's own isobath
// of the same level. Extracted at level + kIsoPosEps so a flat face lying exactly at the level (a false terrace)
// yields its deep edge as the isobath and is charged its width, instead of scoring a perfect depth match.
constexpr double kIsoPosEps = 1e-3;
constexpr double kIsoPosCapM = 5000.0;

// With `linesPath` set, the isobath segments of every level are written there (level, x1, y1, x2, y2, world
// metres): the geometry the positional metric reads, so it can be looked at next to the truth isobaths.
void assignIsobathDistances(const Stage4Mesh &mesh, std::vector<TruthIsoSample> &samples, const std::string &linesPath)
{
  std::ofstream lines;
  if (!linesPath.empty())
  {
    lines.open(linesPath);
    lines << "level\tx1\ty1\tx2\ty2\n";
  }
  std::map<double, std::vector<std::size_t>> byLevel;
  for (std::size_t i = 0; i < samples.size(); ++i)
  {
    byLevel[samples[i].level].push_back(i);
  }
  for (const auto &[level, idx] : byLevel)
  {
    std::vector<std::pair<std::array<double, 2>, std::array<double, 2>>> segs;
    for (const Segment &sg : toSegments(contourLevel(drawTin(mesh.tin).tin, level + kIsoPosEps)))
    {
      segs.push_back({{mesh.quant.toWorldX(sg.a.x), mesh.quant.toWorldY(sg.a.y)},
                      {mesh.quant.toWorldX(sg.b.x), mesh.quant.toWorldY(sg.b.y)}});
    }
    for (const auto &sg : segs)
    {
      lines << level << '\t' << sg.first[0] << '\t' << sg.first[1] << '\t' << sg.second[0] << '\t' << sg.second[1]
            << '\n';
    }
    SegmentIndex index;
    index.build(segs);
    for (const std::size_t i : idx)
    {
      std::array<double, 2> q{};
      const std::array<double, 2> p{samples[i].wx, samples[i].wy};
      samples[i].pos = index.nearest(p, q) ? std::min(kIsoPosCapM, std::hypot(q[0] - p[0], q[1] - p[1])) : kIsoPosCapM;
    }
  }
}

void reportIsobathDistances(const std::vector<TruthIsoSample> &samples)
{
  for (const bool affectedOnly : {false, true})
  {
    std::vector<double> d;
    for (const TruthIsoSample &s : samples)
    {
      if (s.bracketed && (!affectedOnly || s.affected))
      {
        d.push_back(s.pos);
      }
    }
    std::sort(d.begin(), d.end());
    const double mean = d.empty() ? 0.0 : std::accumulate(d.begin(), d.end(), 0.0) / static_cast<double>(d.size());
    std::fprintf(stderr, "XB truth_iso_pos scope=%s n=%zu mean_m=%.1f p50_m=%.1f p95_m=%.1f\n",
                 affectedOnly ? "affected150" : "all", d.size(), mean, d.empty() ? 0.0 : d[d.size() / 2],
                 d.empty() ? 0.0 : d[static_cast<std::size_t>(std::ceil(0.95 * static_cast<double>(d.size()))) - 1]);
  }
}

void evalTruthIsobaths(const Stage4Mesh &mesh, const SparseChart &truth, const Affine &aff,
                       const std::vector<Point> &inserted, const Args &args)
{
  std::vector<Sounding> steinerSnd;
  for (const Point &p : inserted)
  {
    steinerSnd.push_back(Sounding{p, 0.0, SoundingRole::Cartographic});
  }
  const strip_detail::SoundingGrid steinerGrid(steinerSnd, mesh.quant, 50.0);
  TruthIsoCtx ctx{&mesh, &steinerGrid, args.ladderMin, args.ladderMax, 0};
  std::vector<TruthIsoSample> samples = sampleTruthIsobaths(ctx, truth, aff, args.isoStep);
  assignIsobathDistances(mesh, samples, args.isoLinesPath);
  reportIsobathDistances(samples);
  for (const bool affectedOnly : {false, true})
  {
    const TruthIsoStats st = truthIsoStats(samples, affectedOnly);
    std::fprintf(
        stderr, "XB truth_iso scope=%s n=%d mean_abs=%.3f bias=%.3f horiz_mean=%.1f horiz_p50=%.1f horiz_p95=%.1f\n",
        affectedOnly ? "affected150" : "all", st.n, st.meanAbs, st.bias, st.horizMean, st.horizP50, st.horizP95);
  }
  if (!args.isoRecordsPath.empty())
  {
    writeTruthIsoRecords(args.isoRecordsPath, samples);
  }
}

using GridKeySet = std::set<std::pair<std::int64_t, std::int64_t>>;

// One section row's face corners: inserted flag, depth and distance of each corner of face f.
void writeFaceCorners(std::ofstream &os, const Stage4Mesh &mesh, const GridKeySet &ins, int f,
                      const std::array<double, 2> &w)
{
  const Triangle &tri = mesh.tin.ct.mesh.triangles[static_cast<std::size_t>(f)];
  for (const int vi : {tri.a, tri.b, tri.c})
  {
    const Point &v = mesh.tin.ct.mesh.vertices[static_cast<std::size_t>(vi)];
    const double d = std::hypot(mesh.quant.toWorldX(v.x) - w[0], mesh.quant.toWorldY(v.y) - w[1]);
    os << '\t' << (ins.count({v.x, v.y}) != 0 ? 1 : 0) << '\t' << mesh.tin.depth[static_cast<std::size_t>(vi)] << '\t'
       << d;
  }
}

// Diagnostic section (#195 GR4 dig): every 5 m along (x1,y1)->(x2,y2) the variant surface depth and the three
// corners of the containing face (inserted or original, depth, distance), so a reader sees which vertex
// carries the shape at that point.
void writeSection(const Stage4Mesh &mesh, const std::vector<Point> &inserted, const Args &args)
{
  GridKeySet ins;
  for (const Point &p : inserted)
  {
    ins.insert({p.x, p.y});
  }
  const auto &[x1, y1, x2, y2] = args.section;
  const int n = std::max(1, static_cast<int>(std::ceil(std::hypot(x2 - x1, y2 - y1) / 5.0)));
  std::ofstream os(args.sectionPath);
  os << "s\twx\twy\tz\tc0_ins\tc0_z\tc0_d\tc1_ins\tc1_z\tc1_d\tc2_ins\tc2_z\tc2_d\n";
  int hint = 0;
  for (int k = 0; k <= n; ++k)
  {
    const double t = static_cast<double>(k) / n;
    const double wx = x1 + t * (x2 - x1);
    const double wy = y1 + t * (y2 - y1);
    const Point q = mesh.quant.toGrid(wx, wy);
    const int f = locateFace(mesh.dcel, q, hint);
    if (f < 0)
    {
      continue;
    }
    hint = f;
    os << t * std::hypot(x2 - x1, y2 - y1) << '\t' << wx << '\t' << wy << '\t' << baryDepth(mesh.tin, f, q);
    writeFaceCorners(os, mesh, ins, f, {wx, wy});
    os << '\n';
  }
}

// ---- Stratified error diagnostics (enc_breakthrough): WHERE does the Band-5 error live? ----
// Each truth sounding in the coarse hull is bucketed by four local-regime keys of the COARSE chart:
//   dsnd  — distance to the nearest charted coarse SOUNDG (sounded vs un-sounded seabed);
//   drung — distance to the nearest charted isobath of any rung (mid-strip vs near-data);
//   slope — |grad z| of the local P1 face (flat basin / gentle shelf / steep wall);
//   depth — the truth depth itself (ladder band).
// For every bucket: n, rmse, mean over-depth (surface deeper than truth, +) and mean under-depth
// (surface shallower, -, printed negative), p95 over-depth. All in metres.

struct StrataAgg
{
  int n = 0;
  double sumSq = 0.0;
  double sumOver = 0.0;
  double sumUnder = 0.0;
  std::vector<double> overs;
};

struct SndSample
{
  double err = 0.0;       // z_coarse - z_truth (+: surface deeper)
  double dsnd = 0.0;      // world m to nearest coarse cartographic sounding
  double drung = 0.0;     // world m to nearest coarse isobath (any rung)
  double slope = 0.0;     // |grad z| of the containing P1 face, world m per m
  double depth = 0.0;     // truth depth
  double dsteiner = -1.0; // world m to nearest INSERTED vertex (-1: naive variant, no insertions)
  double wx = 0.0;        // world position (coarse frame) — the worst-site cards' coordinates
  double wy = 0.0;
  double zSurface = 0.0;
  double zDepMin = 0.0; // containing DEPARE bracket (zDepMax < zDepMin = none)
  double zDepMax = -1.0;
  double sndDepth = -1.0; // nearest charted coarse sounding: depth (-1 = none within 2 km) + distance
  double sndDist = -1.0;
};

// Index of the bucket v falls into given ascending edge list.
std::size_t bucketIndex(double v, const std::vector<double> &edges)
{
  std::size_t i = 0;
  while (i < edges.size() && v >= edges[i])
  {
    ++i;
  }
  return i;
}

void printStrata(const std::string &kind, const std::vector<std::string> &labels, std::vector<StrataAgg> &agg)
{
  for (std::size_t i = 0; i < labels.size(); ++i)
  {
    StrataAgg &a = agg[i];
    if (a.n == 0)
    {
      continue;
    }
    double p95Over = 0.0;
    if (!a.overs.empty())
    {
      std::sort(a.overs.begin(), a.overs.end());
      p95Over = a.overs[static_cast<std::size_t>(std::ceil(0.95 * static_cast<double>(a.overs.size()))) - 1];
    }
    const double meanOver = a.sumOver / static_cast<double>(a.n);
    const double meanUnder = a.sumUnder / static_cast<double>(a.n);
    std::fprintf(stderr, "XB strata kind=%s bucket=%s n=%d rmse=%.3f mean_over=%.3f mean_under=%.3f p95_over=%.3f\n",
                 kind.c_str(), labels[i].c_str(), a.n, std::sqrt(a.sumSq / static_cast<double>(a.n)), meanOver,
                 meanUnder, p95Over);
  }
}

using StrataKeyFn = double (*)(const SndSample &);

// Accumulate one key function's buckets and print its rows; edges.size() == labels.size() - 1.
void strataRows(const std::string &kind, const std::vector<double> &edges, const std::vector<std::string> &labels,
                const std::vector<SndSample> &samples, StrataKeyFn key)
{
  std::vector<StrataAgg> agg(labels.size());
  for (const SndSample &s : samples)
  {
    StrataAgg &a = agg[bucketIndex(key(s), edges)];
    a.n += 1;
    a.sumSq += s.err * s.err;
    a.sumOver += std::max(0.0, s.err);
    a.sumUnder += std::min(0.0, s.err);
    if (s.err > 0.0)
    {
      a.overs.push_back(s.err);
    }
  }
  printStrata(kind, labels, agg);
}

// P1 gradient magnitude of the face containing q (world metres); 0 when q is off-mesh.
double faceSlopeAt(const Stage4Mesh &mesh, const Point &q, int hint)
{
  const int f = locateFace(mesh.dcel, q, hint);
  if (f < 0)
  {
    return 0.0;
  }
  const Triangle &t = mesh.tin.ct.mesh.triangles[static_cast<std::size_t>(f)];
  const Point *p[3] = {&mesh.tin.ct.mesh.vertices[static_cast<std::size_t>(t.a)],
                       &mesh.tin.ct.mesh.vertices[static_cast<std::size_t>(t.b)],
                       &mesh.tin.ct.mesh.vertices[static_cast<std::size_t>(t.c)]};
  const double *z = &mesh.tin.depth[static_cast<std::size_t>(t.a)];
  const Quantizer &quant = mesh.quant;
  const double ex[2] = {static_cast<double>(p[1]->x - p[0]->x), static_cast<double>(p[1]->y - p[0]->y)};
  const double ey[2] = {static_cast<double>(p[2]->x - p[0]->x), static_cast<double>(p[2]->y - p[0]->y)};
  double de[2] = {z[1] - z[0], z[2] - z[0]};
  const double det = ex[0] * ey[1] - ex[1] * ey[0];
  if (det == 0.0)
  {
    return 0.0;
  }
  const double gx = (de[0] * ey[1] - de[1] * ey[0]) / det / quant.scaleX();
  const double gy = (ex[0] * de[1] - ex[1] * de[0]) / det / quant.scaleY();
  return std::hypot(gx, gy);
}

// Distance to the nearest charted isobath over ALL coarse ladder rungs (world metres).
double nearestRungM(const LevelLines &ll, const Point &q, const Quantizer &quant)
{
  double best = std::numeric_limits<double>::infinity();
  std::array<double, 2> p{static_cast<double>(q.x), static_cast<double>(q.y)};
  std::array<double, 2> out{};
  for (std::size_t i = 0; i < ll.levels.size(); ++i)
  {
    if (ll.nearestOnRung(static_cast<int>(i), p, out))
    {
      best = std::min(best, strip_detail::worldLen(quant, out[0] - p[0], out[1] - p[1]));
    }
  }
  return best;
}

struct PlotWindow
{
  double x0 = 0.0;
  double y0 = 0.0;
  double x1 = 0.0;
  double y1 = 0.0;
  double sx1 = 0.0;
  double sy1 = 0.0;
  double sx2 = 0.0;
  double sy2 = 0.0;
};

bool inPlotWindow(const PlotWindow &w, double x, double y) { return x >= w.x0 && x <= w.x1 && y >= w.y0 && y <= w.y1; }

std::size_t plotLevelIndex(const LevelLines &ll, double level)
{
  for (std::size_t i = 0; i < ll.levels.size(); ++i)
  {
    if (std::abs(ll.levels[i] - level) <= 1e-9)
    {
      return i;
    }
  }
  return ll.levels.size();
}

bool nearestOnPlotLevel(const LevelLines &ll, double level, const std::array<double, 2> &p, std::array<double, 2> &q)
{
  const std::size_t i = plotLevelIndex(ll, level);
  return i < ll.levels.size() && ll.nearestOnRung(static_cast<int>(i), p, q);
}

std::array<double, 2> plotGridToWorld(const Quantizer &quant, const std::array<double, 2> &p)
{
  return {quant.originX() + p[0] / quant.scaleX(), quant.originY() + p[1] / quant.scaleY()};
}

PlotWindow holdoutPlotWindow(const StripBenchResult &bench, const Quantizer &quant, double centerX = -1.0,
                             double centerY = -1.0)
{
  double cx = bench.worstAt[0];
  double cy = bench.worstAt[1];
  if (centerX >= 0.0 && centerY >= 0.0)
  {
    cx = centerX;
    cy = centerY;
  }
  if (bench.reconBracketed.n + bench.reconUnbounded.n == 0 && !bench.referenceSegments.empty())
  {
    const Segment &s = bench.referenceSegments.front();
    cx = 0.5 * (quant.toWorldX(s.a.x) + quant.toWorldX(s.b.x));
    cy = 0.5 * (quant.toWorldY(s.a.y) + quant.toWorldY(s.b.y));
  }
  const Point pg = quant.toGrid(cx, cy);
  const std::array<double, 2> p{static_cast<double>(pg.x), static_cast<double>(pg.y)};
  const LevelLines ll = buildLevelLines(bench.fullChart);
  std::array<double, 2> q1{};
  std::array<double, 2> q2{};
  const bool have1 = bench.haveStrip && nearestOnPlotLevel(ll, bench.l1, p, q1);
  const bool have2 = bench.haveStrip && nearestOnPlotLevel(ll, bench.l2, p, q2);
  double ux = 1.0;
  double uy = 0.0;
  double stripW = 0.0;
  if (have1 && have2)
  {
    const std::array<double, 2> w1 = plotGridToWorld(quant, q1);
    const std::array<double, 2> w2 = plotGridToWorld(quant, q2);
    stripW = std::hypot(w2[0] - w1[0], w2[1] - w1[1]);
    if (stripW > 1e-9)
    {
      ux = (w2[0] - w1[0]) / stripW;
      uy = (w2[1] - w1[1]) / stripW;
    }
  }
  const double crossHalf = stripW > 1e-9 ? std::clamp(0.8 * stripW, 400.0, 3500.0) : 1200.0;
  const double side = stripW > 1e-9 ? std::clamp(4.0 * stripW, 1600.0, 8000.0) : 3200.0;
  PlotWindow w;
  w.x0 = cx - 0.5 * side;
  w.x1 = cx + 0.5 * side;
  w.y0 = cy - 0.5 * side;
  w.y1 = cy + 0.5 * side;
  w.sx1 = cx - ux * crossHalf;
  w.sy1 = cy - uy * crossHalf;
  w.sx2 = cx + ux * crossHalf;
  w.sy2 = cy + uy * crossHalf;
  return w;
}

void emitPlotSegments(std::FILE *out, const char *tag, const std::vector<Segment> &segs, const Quantizer &quant,
                      const PlotWindow &w)
{
  for (const Segment &s : segs)
  {
    const double ax = quant.toWorldX(s.a.x);
    const double ay = quant.toWorldY(s.a.y);
    const double bx = quant.toWorldX(s.b.x);
    const double by = quant.toWorldY(s.b.y);
    if (inPlotWindow(w, 0.5 * (ax + bx), 0.5 * (ay + by)))
    {
      std::fprintf(out, "PLAN %s %.4f %.4f %.4f %.4f\n", tag, ax, ay, bx, by);
    }
  }
}

void emitChartLevel(std::FILE *out, const SparseChart &chart, double level, const char *tag, const Quantizer &quant,
                    const PlotWindow &w)
{
  if (level <= 0.0)
  {
    return;
  }
  for (const Contour &c : chart.contours)
  {
    if (std::abs(c.level - level) <= 1e-9)
    {
      emitPlotSegments(out, tag, c.segments, quant, w);
    }
  }
}

void emitPlotSoundings(std::FILE *out, const SparseChart &chart, const Quantizer &quant, const PlotWindow &w)
{
  for (const Sounding &s : chart.soundings)
  {
    const double x = quant.toWorldX(s.pos.x);
    const double y = quant.toWorldY(s.pos.y);
    if (inPlotWindow(w, x, y))
    {
      std::fprintf(out, "PLAN SND %.4f %.4f %.3f %d\n", x, y, s.depth, static_cast<int>(s.role));
    }
  }
}

void emitHoldoutProfiles(std::FILE *out, const Stage4Mesh &fullMesh, const Stage4Mesh &holdoutMesh, const PlotWindow &w)
{
  constexpr int kSamples = 240;
  const double dx = w.sx2 - w.sx1;
  const double dy = w.sy2 - w.sy1;
  const double len = std::hypot(dx, dy);
  for (int i = 0; i <= kSamples; ++i)
  {
    const double t = static_cast<double>(i) / kSamples;
    const double wx = w.sx1 + t * dx;
    const double wy = w.sy1 + t * dy;
    const Point q = fullMesh.quant.toGrid(wx, wy);
    const std::optional<double> zf = sampleDepth(fullMesh.tin, fullMesh.dcel, q, 0);
    const std::optional<double> zh = sampleDepth(holdoutMesh.tin, holdoutMesh.dcel, q, 0);
    if (zf.has_value() && zh.has_value())
    {
      std::fprintf(out, "PROFILE %.4f %.5f %.5f %.4f %.4f\n", t * len, *zf, *zh, wx, wy);
    }
  }
}

// Per-sample hidden-rung deviation (#195 local tuning): direction 0 = reconstruction -> hidden rung,
// 1 = hidden rung -> reconstruction (positions fixed on the hidden rung, identical for every variant).
void writeHoldoutRecords(const std::string &path, const StripBenchResult &bench, double stepM)
{
  std::ofstream os(path);
  os << "dir\tbracketed\tx\ty\tdev\tcross\tu\twidth\n";
  for (const StripProbeSample &s : probeStripSamples(bench, stepM))
  {
    os << s.direction << '\t' << (s.bracketed ? 1 : 0) << '\t' << s.x << '\t' << s.y << '\t' << s.devM << '\t'
       << s.crossM << '\t' << s.u << '\t' << s.widthM << '\n';
  }
}

void writeHoldoutPlot(const std::string &path, const SparseChart &chart, const Stage4Mesh &fullMesh,
                      const StripBenchResult &bench, const std::string &variant, double centerX = -1.0,
                      double centerY = -1.0)
{
  std::FILE *out = std::fopen(path.c_str(), "w");
  if (out == nullptr)
  {
    std::fprintf(stderr, "XB holdout_plot FAILED path=%s\n", path.c_str());
    return;
  }
  const PlotWindow w = holdoutPlotWindow(bench, fullMesh.quant, centerX, centerY);
  const double reconMean =
      bench.reconBracketed.n > 0 ? bench.reconBracketed.mean : std::numeric_limits<double>::quiet_NaN();
  const double reconP95 =
      bench.reconBracketed.n > 0 ? bench.reconBracketed.p95 : std::numeric_limits<double>::quiet_NaN();
  std::fprintf(out,
               "META variant=%s holdout=%.6f l1=%.6f l2=%.6f recon_n=%d recon_mean=%.6f recon_p95=%.6f "
               "ref_sample_n=%d ref_sample_hash=%016llx worst_x=%.4f "
               "worst_y=%.4f x0=%.4f y0=%.4f x1=%.4f y1=%.4f sx1=%.4f sy1=%.4f sx2=%.4f sy2=%.4f\n",
               variant.c_str(), bench.holdoutLevel, bench.l1, bench.l2, bench.reconBracketed.n, reconMean, reconP95,
               bench.refSampleCount, static_cast<unsigned long long>(bench.refSampleHash), bench.worstAt[0],
               bench.worstAt[1], w.x0, w.y0, w.x1, w.y1, w.sx1, w.sy1, w.sx2, w.sy2);
  emitPlotSegments(out, "REF", bench.referenceSegments, fullMesh.quant, w);
  emitChartLevel(out, bench.fullChart, bench.l1, "L1", fullMesh.quant, w);
  emitChartLevel(out, bench.fullChart, bench.l2, "L2", fullMesh.quant, w);
  emitPlotSegments(out, "RECON", bench.reconstruction, fullMesh.quant, w);
  emitPlotSoundings(out, chart, fullMesh.quant, w);
  emitHoldoutProfiles(out, fullMesh, *bench.mesh, w);
  std::fclose(out);
  std::fprintf(stderr, "XB holdout_plot path=%s\n", path.c_str());
}

surface::SurfaceMethod benchSurfaceMethod(const std::string &variant)
{
  if (canonicalTopologyControl(variant))
  {
    return surface::SurfaceMethod::Canonical;
  }
  const SurfaceMethodInfo *info = findSurfaceMethod(variant);
  return info != nullptr ? info->method : surface::SurfaceMethod::Naive;
}

OutputProvenance benchProvenance(const Args &args)
{
  OutputProvenance out;
  out.method = args.variant;
  out.paramsHash = params::canonicalSurfaceParamsHash(benchSurfaceMethod(args.variant), args.surface);
  out.gitDescribe = std::string(params::gitDescribe());
  return out;
}

// Per-sounding table for cross-variant joining: one row per truth sounding located in the surface,
// in walk order (deterministic). Coordinates are coarse world metres, so the same sounding matches
// across variants of one pair. Depths/errors in metres.
void writeRecords(const std::string &path, const std::vector<SndSample> &samples, const OutputProvenance &provenance)
{
  std::FILE *out = std::fopen(path.c_str(), "w");
  if (out == nullptr)
  {
    std::fprintf(stderr, "XB records FAILED path=%s\n", path.c_str());
    return;
  }
  std::fprintf(out, "# method=%s params_hash=%s git_describe=%s\n", provenance.method.c_str(),
               provenance.paramsHash.c_str(), provenance.gitDescribe.c_str());
  std::fprintf(out, "wx\twy\ttruth\tz_surface\terr\tdsnd\tdrung\tslope\tdsteiner\n");
  for (const SndSample &s : samples)
  {
    std::fprintf(out, "%.3f\t%.3f\t%.3f\t%.3f\t%+.4f\t%.1f\t%.2f\t%.5f\t%.1f\n", s.wx, s.wy, s.depth, s.zSurface, s.err,
                 s.dsnd, s.drung, s.slope, s.dsteiner);
  }
  std::fclose(out);
  std::fprintf(stderr, "XB records n=%zu path=%s\n", samples.size(), path.c_str());
}

// Per-truth-sounding regime context + the stratified error tables. `inserted` carries the variant's
// appended Steiner nodes (empty for naive): kind=dsteiner then attributes each error sample to the
// distance of the nearest insertion, separating "the ears did it" from "the chords did it".
// `recordsPath`, when given, receives one row per truth sounding so a summarizer can join variants
// sample by sample (exact matched strata, not whole-chart geomeans — #154).
void stratifySoundings(const Stage4Mesh &mesh, const SparseChart &truth, const SparseChart &coarse, const Affine &aff,
                       const std::vector<Point> &inserted, const Args &args)
{
  const Quantizer &quant = mesh.quant;
  const strip_detail::SoundingGrid snd(coarse.soundings, quant, 100.0);
  const LevelLines ll = buildLevelLines(coarse);
  const DepareIndex depareIdx(coarse.depare, quant, 100.0);
  std::vector<Sounding> steinerSnd;
  steinerSnd.reserve(inserted.size());
  for (const Point &p : inserted)
  {
    steinerSnd.push_back(Sounding{p, 0.0, SoundingRole::Cartographic});
  }
  const strip_detail::SoundingGrid steinerGrid(steinerSnd, quant, 50.0);
  std::vector<SndSample> samples;
  int hint = 0;
  for (const Sounding &s : truth.soundings)
  {
    const double wx = aff.sx * static_cast<double>(s.pos.x) / truth.scaleX + aff.tx;
    const double wy = aff.sy * static_cast<double>(s.pos.y) / truth.scaleY + aff.ty;
    const Point q = mesh.quant.toGrid(wx, wy);
    const std::optional<double> z = sampleDepth(mesh.tin, mesh.dcel, q, hint);
    if (!z.has_value())
    {
      continue;
    }
    hint = 0;
    SndSample sm;
    sm.err = *z - s.depth;
    sm.depth = s.depth;
    sm.dsnd = snd.nearestWithinM(q, 2000.0);
    sm.drung = nearestRungM(ll, q, quant);
    sm.slope = faceSlopeAt(mesh, q, 0);
    sm.wx = wx;
    sm.wy = wy;
    sm.zSurface = *z;
    const std::optional<DepareRange> hit = depareIdx.containing(q);
    if (hit.has_value())
    {
      sm.zDepMin = hit->zmin;
      sm.zDepMax = hit->zmax;
    }
    std::vector<strip_detail::SoundingEntry> nearSnd;
    snd.collectWithin(q, 2000.0, nearSnd);
    double bestSnd = std::numeric_limits<double>::infinity();
    for (const strip_detail::SoundingEntry &e : nearSnd)
    {
      const double d = strip_detail::worldLen(quant, q.x - e.pos.x, q.y - e.pos.y);
      if (d < bestSnd)
      {
        bestSnd = d;
        sm.sndDepth = e.depth;
      }
    }
    sm.sndDist = std::isfinite(bestSnd) ? bestSnd : -1.0;
    if (!steinerSnd.empty())
    {
      const double d = steinerGrid.nearestWithinM(q, 500.0);
      sm.dsteiner = std::isfinite(d) ? d : 501.0;
    }
    samples.push_back(sm);
  }
  const std::vector<double> distEdges = {100.0, 250.0, 500.0, 1000.0};
  const std::vector<std::string> distLabels = {"0-100", "100-250", "250-500", "500-1000", ">1000"};
  const std::vector<double> slopeEdges = {0.01, 0.03, 0.10};
  const std::vector<std::string> slopeLabels = {"0-1%", "1-3%", "3-10%", ">10%"};
  const std::vector<double> depthEdges = {5.0, 10.0, 20.0, 50.0, 100.0};
  const std::vector<std::string> depthLabels = {"0-5", "5-10", "10-20", "20-50", "50-100", ">100"};
  strataRows("dsnd", distEdges, distLabels, samples, [](const SndSample &s) { return s.dsnd; });
  strataRows("drung", distEdges, distLabels, samples, [](const SndSample &s) { return s.drung; });
  strataRows("slope", slopeEdges, slopeLabels, samples, [](const SndSample &s) { return s.slope; });
  strataRows("depth", depthEdges, depthLabels, samples, [](const SndSample &s) { return s.depth; });
  if (!steinerSnd.empty())
  {
    const std::vector<double> insEdges = {50.0, 150.0, 500.0};
    const std::vector<std::string> insLabels = {"0-50", "50-150", "150-500", ">500"};
    strataRows("dsteiner", insEdges, insLabels, samples, [](const SndSample &s) { return s.dsteiner; });
  }
  // Guard strata (#154): the depth-guard number split by whether the sample sits near an insertion of
  // THIS variant. A P1-height insertion leaves the surface where it was, so the naive value is the
  // control for the untouched stratum and every variant effect is inside the affected one.
  {
    constexpr double kAffectedM = 150.0;
    double sqA = 0.0;
    double sqU = 0.0;
    int nA = 0;
    int nU = 0;
    for (const SndSample &s : samples)
    {
      const bool affected = s.dsteiner >= 0.0 && s.dsteiner <= kAffectedM;
      (affected ? sqA : sqU) += s.err * s.err;
      (affected ? nA : nU) += 1;
    }
    const double nan = std::numeric_limits<double>::quiet_NaN();
    std::fprintf(stderr,
                 "XB guard affected_m=%.0f affected_n=%d affected_rmse=%.3f unaffected_n=%d unaffected_rmse=%.3f\n",
                 kAffectedM, nA, nA > 0 ? std::sqrt(sqA / nA) : nan, nU, nU > 0 ? std::sqrt(sqU / nU) : nan);
  }
  if (!args.recordsPath.empty())
  {
    writeRecords(args.recordsPath, samples, benchProvenance(args));
  }
  // Worst-site cards: top-K |error| truth soundings with their local regime context (the text
  // optics for cross-band pairs — in-chart strip_lab cards sample the coarse cell, missing the
  // small truth footprint; these are tied to the Band-5 metric itself).
  std::vector<std::size_t> order(samples.size());
  for (std::size_t i = 0; i < order.size(); ++i)
  {
    order[i] = i;
  }
  const int topK = std::min<int>(5, static_cast<int>(order.size()));
  std::partial_sort(order.begin(), order.begin() + topK, order.end(), [&samples](std::size_t a, std::size_t b)
                    { return std::abs(samples[a].err) > std::abs(samples[b].err); });
  for (int k = 0; k < topK; ++k)
  {
    const SndSample &sm = samples[order[static_cast<std::size_t>(k)]];
    std::fprintf(stderr,
                 "XB worst_site k=%d err=%+.3f z=%.3f truth=%.3f wx=%.1f wy=%.1f drung=%.0f slope=%.4f "
                 "depare=%.1f-%.1f near_snd=%.1f@%.0fm\n",
                 k + 1, sm.err, sm.zSurface, sm.depth, sm.wx, sm.wy, sm.drung, sm.slope, sm.zDepMin, sm.zDepMax,
                 sm.sndDepth, sm.sndDist);
  }
}

// ---- DEPARE range-clamp potential probe (enc_breakthrough) ----
// The coarse chart's DEPARE areas carry an honest depth bracket [DRVAL1, DRVAL2] per region — data
// the interpolator currently ignores (JP deep fairway is DEPARE [20,200] while the contour ladder
// tops out at 30 m; NO fjord basins are bracketed to 650 m; dredged channels are exact zmin==zmax).
// This probe measures what a clamp z <- clamp(z, zmin, zmax) of the containing area would do to the
// Band-5 sounding error — pure sampling-side arithmetic, the TIN stays untouched (the product-side
// clamp on inserted heights lives in src/interpolate/depare_index.{h,cpp}).

// Sampling-side DEPARE clamp potential: raw vs clamped error over the same truth soundings.
void depareClampProbe(const Stage4Mesh &mesh, const SparseChart &truth, const SparseChart &coarse, const Affine &aff)
{
  const DepareIndex idx(coarse.depare, mesh.quant, 100.0);
  if (idx.empty())
  {
    std::fprintf(stderr, "XB depare_clamp n_in=0 (no depare)\n");
    return;
  }
  double sqRaw = 0.0;
  double sqClamped = 0.0;
  int n = 0;
  int nIn = 0;
  int lifts = 0;
  int ceilings = 0;
  std::vector<double> overRaw;
  std::vector<double> overClamped;
  int hint = 0;
  for (const Sounding &s : truth.soundings)
  {
    const double wx = aff.sx * static_cast<double>(s.pos.x) / truth.scaleX + aff.tx;
    const double wy = aff.sy * static_cast<double>(s.pos.y) / truth.scaleY + aff.ty;
    const Point q = mesh.quant.toGrid(wx, wy);
    const std::optional<double> z = sampleDepth(mesh.tin, mesh.dcel, q, hint);
    if (!z.has_value())
    {
      continue;
    }
    hint = 0;
    double zc = *z;
    const std::optional<DepareRange> hit = idx.containing(q);
    if (hit.has_value())
    {
      ++nIn;
      const double zClamped = std::clamp(*z, hit->zmin, hit->zmax);
      lifts += zClamped > *z ? 1 : 0;
      ceilings += zClamped < *z ? 1 : 0;
      zc = zClamped;
    }
    const double eRaw = *z - s.depth;
    const double eCl = zc - s.depth;
    sqRaw += eRaw * eRaw;
    sqClamped += eCl * eCl;
    overRaw.push_back(std::max(0.0, eRaw));
    overClamped.push_back(std::max(0.0, eCl));
    ++n;
  }
  auto p95 = [](std::vector<double> v)
  {
    if (v.empty())
    {
      return 0.0;
    }
    std::sort(v.begin(), v.end());
    return v[static_cast<std::size_t>(std::ceil(0.95 * static_cast<double>(v.size()))) - 1];
  };
  std::fprintf(stderr,
               "XB depare_clamp n=%d n_in=%d rmse_raw=%.3f rmse_clamped=%.3f lifts=%d ceilings=%d "
               "p95_over_raw=%.3f p95_over_clamped=%.3f\n",
               n, nIn, n > 0 ? std::sqrt(sqRaw / n) : 0.0, n > 0 ? std::sqrt(sqClamped / n) : 0.0, lifts, ceilings,
               p95(overRaw), p95(overClamped));
}

void configureHoldoutOptions(const Args &args, const SparseChart &chart, StripBenchOptions &opts)
{
  opts.holdoutLevel = args.holdout > 0.0 ? args.holdout : widestHoldoutLevel(chart);
  opts.sampleStepM = args.sampleStep;
  opts.oracleBudget = args.variant == "oracle" ? args.oracleBudget : 0;
  opts.oracleDepthOffsetFrac = args.oracleDepthOffsetFrac;
  opts.exactLevelEdges = args.exactLevelEdges;
  opts.schedulerParams = schedulerParamsFromArgs(args);
  opts.curvedSourceIsobaths = args.surface.densify.curvedSourceIsobaths;
  opts.c1ExactHaloDepth = args.surface.densify.c1ExactHaloDepth;
  opts.curveChordControl = args.curveChordControl;
  const surface::SurfaceMethod method = benchSurfaceMethod(args.variant);
  if (canonicalTopologyControl(args.variant))
  {
    opts.densify = StripDensify::SchedulerTopology;
  }
  else if (method == surface::SurfaceMethod::Canonical || method == surface::SurfaceMethod::CloughTocher)
  {
    opts.densify = StripDensify::Scheduler;
    opts.tensionParams = args.surface.tension;
    opts.c1CloughTocher = method == surface::SurfaceMethod::CloughTocher;
    opts.c1Variant = args.surface.c1.variant;
    opts.c1ExactOppositeCubic = args.surface.c1.exactOppositeCubic;
    opts.c1MicroPairFix = args.surface.c1.microPairFix;
    opts.c1BridgeConstrained = args.surface.c1.bridgeConstrained;
  }
  else if (method == surface::SurfaceMethod::Tension)
  {
    opts.densify = StripDensify::Tension;
    opts.tensionParams = args.surface.tension;
  }
  else if (method == surface::SurfaceMethod::Strip)
  {
    opts.densify = StripDensify::StripRelax;
    opts.stripParams.flatEarsShallowOnly = true;
    opts.stripParams.depareClamp = true;
    opts.relaxParams.depareClamp = true;
  }
}

} // namespace

int main(int argc, char **argv)
{
  Args args;
  if (!parseArgs(argc, argv, args))
  {
    std::fprintf(
        stderr,
        "usage: %s --coarse B4.chart --truth B5.chart [--variant naive|canonical|canonicaltopo|strip|tension|oracle] "
        "[--holdout L] [--iso-step M] [--sample-step M] [--records PATH] [--holdout-plot PATH]\n"
        "       canonical scheduler controls come from the parameter schema, e.g. "
        "--sched-ears-only, --sched-coarse-only, --no-sched-profile; oracle: [--oracle-budget N]\n"
        "       --holdout L (0 = widest interior rung) adds the hidden-isobath shape axis\n",
        argv[0]);
    return 2;
  }
  Georef gc;
  Georef gt;
  if (!readGeoref(args.coarsePath, gc) || !readGeoref(args.truthPath, gt))
  {
    std::fprintf(stderr, "crossband_bench: missing GEOREF header (reconvert with enc_to_chart.py >= task 149)\n");
    return 1;
  }
  const SparseChart coarse = readChart(args.coarsePath);
  SparseChart truth = readChart(args.truthPath);
  // The promotion rule this bench feeds (#154, DECISIONS 2026-12-04): the shape axis decides, depth
  // RMSE is a catastrophe tripwire reported stratified, never the objective.
  std::fprintf(stderr,
               "XB axes objective=shape(hidden_isobath,iso_eye,flat_census) guard=rmse(tripwire=+2%%,stratified) "
               "rule=shape_first\n");
  const Affine aff = truthToCoarse(gc, gt);
  // Truth isobath levels absent from the coarse ladder: horizontal-error targets.
  std::vector<double> absent;
  double ladderMin = std::numeric_limits<double>::infinity();
  double ladderMax = -std::numeric_limits<double>::infinity();
  for (const Contour &c : coarse.contours)
  {
    ladderMin = std::min(ladderMin, c.level);
    ladderMax = std::max(ladderMax, c.level);
  }
  for (const Contour &c : truth.contours)
  {
    const bool present = std::any_of(coarse.contours.begin(), coarse.contours.end(),
                                     [&c](const Contour &k) { return std::abs(k.level - c.level) <= 1e-9; });
    if (!present && c.level > ladderMin && c.level < ladderMax)
    {
      absent.push_back(c.level);
    }
  }

  const auto t0 = std::chrono::steady_clock::now();
  const VariantBuild built = buildVariant(coarse, args.variant, args);
  const Stage4Mesh &mesh = built.mesh;
  const double wall = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
  std::size_t originals = 0;
  {
    const CdtInput in = cdtInputFromChart(coarse);
    originals = in.nodes.size();
  }
  const double growth = static_cast<double>(mesh.tin.ct.mesh.vertices.size()) / static_cast<double>(originals);
  std::fprintf(stderr, "XB pair=%s->%s variant=%s levels=%zu absent_iso=%zu\n", args.coarsePath.c_str(),
               args.truthPath.c_str(), args.variant.c_str(), coarse.contours.size(), absent.size());
  std::fprintf(stderr, "XB surf nodes=%zu originals=%zu growth=%.3f wall_s=%.2f\n", mesh.tin.ct.mesh.vertices.size(),
               originals, growth, wall);
  // Flat-face census (041 scene): equal-depth triangles draw a false terrace/plateau. Naive's cells
  // carry the "before" of every variant pair.
  std::fprintf(stderr, "XB flat faces=%d total=%zu\n", flatFaceCount(mesh.tin), mesh.tin.ct.mesh.triangles.size());

  evalSoundings(mesh, truth, aff, ladderMin, ladderMax);
  depareClampProbe(mesh, truth, coarse, aff);
  stratifySoundings(mesh, truth, coarse, aff, built.inserted, args);
  {
    Args isoArgs = args;
    isoArgs.ladderMin = ladderMin;
    isoArgs.ladderMax = ladderMax;
    evalTruthIsobaths(mesh, truth, aff, built.inserted, isoArgs);
  }
  if (!args.sectionPath.empty())
  {
    writeSection(mesh, built.inserted, args);
  }

  for (const double level : absent)
  {
    std::vector<Segment> truthSegs;
    for (const Contour &c : truth.contours)
    {
      if (std::abs(c.level - level) > 1e-9)
      {
        continue;
      }
      for (const Segment &s : c.segments)
      {
        // Truth world metres (coarse frame) -> COARSE GRID units, so downstream world conversions
        // via mesh.quant are correct (a raw world value would be rescaled a second time).
        Segment w;
        w.a.x = std::llround((aff.sx * static_cast<double>(s.a.x) / truth.scaleX + aff.tx) * mesh.quant.scaleX());
        w.a.y = std::llround((aff.sy * static_cast<double>(s.a.y) / truth.scaleY + aff.ty) * mesh.quant.scaleY());
        w.b.x = std::llround((aff.sx * static_cast<double>(s.b.x) / truth.scaleX + aff.tx) * mesh.quant.scaleX());
        w.b.y = std::llround((aff.sy * static_cast<double>(s.b.y) / truth.scaleY + aff.ty) * mesh.quant.scaleY());
        truthSegs.push_back(w);
      }
    }
    const std::vector<Segment> recon = toSegments(contourLevel(drawTin(mesh.tin).tin, level));
    const IsoStats iso = isoStats(recon, mesh.quant.scaleX());
    const IsoStats refIso = isoStats(truthSegs, mesh.quant.scaleX());
    std::fprintf(stderr,
                 "XB iso level=%.0f truth_segs=%zu recon_segs=%zu comps=%zu tiny=%d length_m=%.0f turn_deg=%.2f "
                 "truth_comps=%zu truth_tiny=%d truth_length_m=%.0f truth_turn_deg=%.2f\n",
                 level, truthSegs.size(), recon.size(), iso.components, iso.tiny, iso.lengthM, iso.meanTurnDeg,
                 refIso.components, refIso.tiny, refIso.lengthM, refIso.meanTurnDeg);
    isoDeviation(recon, truthSegs, mesh.quant, args.isoStep);
  }

  if (args.holdoutBench)
  {
    // The shape axis: the same thinned-chart hold-out for every variant, measured on the surface the
    // variant actually builds (the scheduler's own TIN included, not a rebuild).
    StripBenchOptions opts;
    configureHoldoutOptions(args, coarse, opts);
    const StripBenchResult bench = runStripBenchmark(coarse, opts);
    if (bench.mesh.has_value())
    {
      const IsoStats reconIso = isoStats(bench.reconstruction, mesh.quant.scaleX());
      const IsoStats refIso = isoStats(bench.referenceSegments, mesh.quant.scaleX());
      std::fprintf(stderr,
                   "XB holdout level=%.1f l1=%.1f l2=%.1f strip=%d reach_m=%.1f ref_sample_n=%d "
                   "ref_sample_hash=%016llx recon_br_n=%d recon_br_mean=%.3f "
                   "recon_br_p95=%.3f recon_un_n=%d recon_un_mean=%.3f ref_br_n=%d ref_br_mean=%.3f ref_br_p95=%.3f "
                   "steiner=%zu oracle_n=%d oracle_skipped=%d oracle_spacing_m=%.3f oracle_depth=%.6f\n",
                   bench.holdoutLevel, bench.l1, bench.l2, bench.haveStrip ? 1 : 0, bench.bracketReachM,
                   bench.refSampleCount, static_cast<unsigned long long>(bench.refSampleHash), bench.reconBracketed.n,
                   bench.reconBracketed.mean, bench.reconBracketed.p95, bench.reconUnbounded.n,
                   bench.reconUnbounded.mean, bench.refBracketed.n, bench.refBracketed.mean, bench.refBracketed.p95,
                   bench.steinerNodes.size(), bench.oracleCount, bench.oracleSkipped, bench.oracleSpacingM,
                   bench.oracleDepth);
      std::fprintf(
          stderr, "XB holdout_iso comps=%zu tiny=%d turn_deg=%.2f ref_comps=%zu ref_tiny=%d ref_turn_deg=%.2f\n",
          reconIso.components, reconIso.tiny, reconIso.meanTurnDeg, refIso.components, refIso.tiny, refIso.meanTurnDeg);
      if (bench.schedulerStats.has_value())
      {
        std::fprintf(stderr, "XB holdout_sched inserted=%d forced=%d\n", bench.schedulerStats->inserted,
                     bench.schedulerStats->insertedForced);
      }
      if (!args.holdoutPlotPath.empty())
      {
        writeHoldoutPlot(args.holdoutPlotPath, coarse, mesh, bench, args.variant, args.plotCenterX, args.plotCenterY);
      }
      if (!args.holdoutSectionPath.empty())
      {
        Args secArgs = args;
        secArgs.sectionPath = args.holdoutSectionPath;
        writeSection(*bench.mesh, bench.steinerNodes, secArgs);
      }
      if (!args.holdoutRecordsPath.empty())
      {
        writeHoldoutRecords(args.holdoutRecordsPath, bench, args.sampleStep);
      }
    }
    else
    {
      std::fprintf(stderr, "XB holdout level=0 not_applicable=no_holdout_level\n");
    }
  }
  return 0;
}
