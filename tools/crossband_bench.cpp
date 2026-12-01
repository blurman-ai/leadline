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
//           the surface and measure horizontal deviation both ways + component count (confetti);
//   surf  — mesh size vs originals (vertex growth) and wall seconds of the mesh build.
//
// usage: crossband_bench --coarse B4.chart --truth B5.chart [--variant naive|refine|relax]
//                        [--holdout L] [--iso-step M] [--sample-step M]
// --holdout L additionally runs the in-chart hidden-isobath bench (recon/ref ratios for the
// Scorecard) on the same variant — one process prints the whole column.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <numeric>
#include <string>
#include <vector>

#include "chart.h"
#include "contour_extract.h"
#include "contour_tin.h"
#include "geomorph/segment_index.h"
#include "interpolate/sample.h"
#include "interpolate/strip_refine.h"
#include "interpolate/strip_relax.h"
#include "quantizer.h"
#include "stage4.h"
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
  double holdout = 0.0;
  double isoStep = 25.0;
  double sampleStep = 25.0;
  bool spanning = false; // --strip-spanning: sounding-sparse terrain regime (see strip_refine.h)
};

bool parseArgs(int argc, char **argv, Args &a)
{
  for (int i = 1; i < argc; ++i)
  {
    const std::string arg = argv[i];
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
    else if (arg == "--holdout" && i + 1 < argc)
    {
      a.holdout = std::atof(argv[++i]);
    }
    else if (arg == "--iso-step" && i + 1 < argc)
    {
      a.isoStep = std::atof(argv[++i]);
    }
    else if (arg == "--sample-step" && i + 1 < argc)
    {
      a.sampleStep = std::atof(argv[++i]);
    }
    else if (arg == "--strip-spanning")
    {
      a.spanning = true;
    }
    else
    {
      return false;
    }
  }
  return !a.coarsePath.empty() && !a.truthPath.empty();
}

// Densified coarse surface per --variant, mirroring strip_bench's buildDensifiedMesh paths.
Stage4Mesh buildVariant(const SparseChart &chart, const std::string &variant, bool spanning)
{
  if (variant == "naive")
  {
    return buildMeshFromChart(chart);
  }
  const Stage4Mesh base = buildMeshFromChart(chart);
  const CdtInput in = cdtInputFromChart(chart);
  StripRefineParams sp;
  sp.spanning = spanning;
  sp.flatEarsOnly = !spanning;
  const StripRefineResult rr = stripRefine(base.tin, in, chart, sp);
  CdtInput densified = rr.input;
  if (variant == "relax")
  {
    StripRelaxParams rp;
    rp.originalNodeCount = rr.originalNodeCount;
    const StripRelaxResult rl = stripRelax(rr.tin, densified, chart, rp);
    densified = rl.input;
  }
  return buildMeshFromCdtInput(densified, base.quant, chart);
}

struct ErrStats
{
  int n = 0;
  double meanAbs = 0.0;
  double rmse = 0.0;
  double p95Abs = 0.0;
  double p95Over = 0.0;
  double maxOver = 0.0;
};

ErrStats finishErr(std::vector<double> absE, std::vector<double> over)
{
  ErrStats out;
  out.n = static_cast<int>(absE.size());
  if (absE.empty())
  {
    return out;
  }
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
  std::fprintf(stderr, "XB iso_dev recon_to_truth n=%zu mean=%.3f p95=%.3f | truth_to_recon n=%d mean=%.3f p95=%.3f\n",
               devRecon.size(), devRecon.empty() ? 0.0 : sumReconToTruth / static_cast<double>(devRecon.size()),
               p95(devRecon), nTruth, nTruth ? sumTruthToRecon / nTruth : 0.0, p95(devTruth));
}

} // namespace

int main(int argc, char **argv)
{
  Args args;
  if (!parseArgs(argc, argv, args))
  {
    std::fprintf(stderr,
                 "usage: %s --coarse B4.chart --truth B5.chart [--variant naive|refine|relax] "
                 "[--holdout L] [--iso-step M] [--sample-step M]\n",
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
  const Stage4Mesh mesh = buildVariant(coarse, args.variant, args.spanning);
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

  evalSoundings(mesh, truth, aff, ladderMin, ladderMax);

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
    const std::vector<Segment> recon = toSegments(contourLevel(mesh.tin, level));
    const IsoStats iso = isoStats(recon, mesh.quant.scaleX());
    std::fprintf(stderr, "XB iso level=%.0f truth_segs=%zu recon_segs=%zu comps=%zu tiny=%d length_m=%.0f\n", level,
                 truthSegs.size(), recon.size(), iso.components, iso.tiny, iso.lengthM);
    isoDeviation(recon, truthSegs, mesh.quant, args.isoStep);
  }

  if (args.holdout > 0.0)
  {
    StripBenchOptions opts;
    opts.holdoutLevel = args.holdout;
    if (args.variant == "refine")
    {
      opts.densify = StripDensify::StripRefine;
    }
    else if (args.variant == "relax")
    {
      opts.densify = StripDensify::StripRelax;
    }
    const StripBenchResult bench = runStripBenchmark(coarse, opts);
    if (bench.mesh.has_value())
    {
      std::fprintf(stderr, "XB holdout level=%.1f recon_br n=%d mean=%.3f p95=%.3f | ref_br n=%d mean=%.3f p95=%.3f\n",
                   bench.holdoutLevel, bench.reconBracketed.n, bench.reconBracketed.mean, bench.reconBracketed.p95,
                   bench.refBracketed.n, bench.refBracketed.mean, bench.refBracketed.p95);
    }
  }
  return 0;
}
