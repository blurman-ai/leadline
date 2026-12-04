#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>
#include <vector>

#include "chart.h"
#include "geomorph/contour_graph.h"
#include "geomorph/contour_morph.h"
#include "quantizer.h"
#include "validate/strip_bench.h"

using namespace leadline;

namespace
{

struct Args
{
  std::string chart;
  std::string out;
  double holdout = 0.0;
  double l1 = 0.0;
  double l2 = 0.0;
  double stepM = 10.0;
  double influenceM = 500.0;
  double clearanceM = 20.0;
  int smoothPasses = 8;
  bool help = false;
};

struct EvalContext
{
  const SparseChart &chart;
  const std::vector<Segment> &reference;
  const Quantizer &quant;
  double l1 = 0.0;
  double l2 = 0.0;
  double stepM = 10.0;
  double reachM = 0.0;
};

Args parse(int argc, char **argv)
{
  Args a;
  for (int i = 1; i < argc; ++i)
  {
    const std::string s = argv[i];
    if (s == "--out" && i + 1 < argc)
      a.out = argv[++i];
    else if (s == "--level" && i + 1 < argc)
      a.holdout = std::atof(argv[++i]);
    else if (s == "--l1" && i + 1 < argc)
      a.l1 = std::atof(argv[++i]);
    else if (s == "--l2" && i + 1 < argc)
      a.l2 = std::atof(argv[++i]);
    else if (s == "--step" && i + 1 < argc)
      a.stepM = std::atof(argv[++i]);
    else if (s == "--influence" && i + 1 < argc)
      a.influenceM = std::atof(argv[++i]);
    else if (s == "--clearance" && i + 1 < argc)
      a.clearanceM = std::atof(argv[++i]);
    else if (s == "--smooth-passes" && i + 1 < argc)
      a.smoothPasses = std::atoi(argv[++i]);
    else if (s == "--help")
      a.help = true;
    else if (!s.empty() && s[0] != '-')
      a.chart = s;
  }
  return a;
}

std::vector<Segment> levelSegments(const SparseChart &chart, double level)
{
  std::vector<Segment> out;
  for (const Contour &c : chart.contours)
  {
    if (std::abs(c.level - level) <= 1e-9)
    {
      out.insert(out.end(), c.segments.begin(), c.segments.end());
    }
  }
  return out;
}

void writeSegments(std::ofstream &f, const char *tag, const std::vector<Segment> &segs, const Quantizer &q)
{
  for (const Segment &s : segs)
  {
    f << "PLAN " << tag << ' ' << q.toWorldX(s.a.x) << ' ' << q.toWorldY(s.a.y) << ' ' << q.toWorldX(s.b.x) << ' '
      << q.toWorldY(s.b.y) << '\n';
  }
}

void writeMorph(std::ofstream &f, const char *tag, const MorphResult &morph)
{
  for (const MorphLine &line : morph.lines)
  {
    const std::size_t nseg = line.pts.size() - 1 + (line.closed ? 1 : 0);
    for (std::size_t i = 0; i < nseg; ++i)
    {
      const auto &a = line.pts[i];
      const auto &b = line.pts[(i + 1) % line.pts.size()];
      f << "PLAN " << tag << ' ' << a[0] << ' ' << a[1] << ' ' << b[0] << ' ' << b[1] << '\n';
    }
  }
}

void writeStats(std::ofstream &f, const char *name, const MorphResult &morph, const std::vector<Segment> &ref,
                const Quantizer &q, double stepM)
{
  const std::vector<Segment> ms = morphSegments(morph, q);
  const StripDevStats fwd = deviationStats(ms, ref, q, stepM);
  const StripDevStats rev = deviationStats(ref, ms, q, stepM);
  f << "SUMMARY " << name << " comps " << morph.lines.size() << " length_m " << morph.stats.lengthM << " anchors "
    << morph.stats.anchored << " interp " << morph.stats.interpolated << " dropped " << morph.stats.dropped
    << " branch_breaks " << morph.stats.branchBreaks << " line2ref_n " << fwd.n << " line2ref_mean " << fwd.mean
    << " line2ref_p95 " << fwd.p95 << " line2ref_max " << fwd.max << " ref2line_n " << rev.n << " ref2line_mean "
    << rev.mean << " ref2line_p95 " << rev.p95 << " ref2line_max " << rev.max << '\n';
}

BracketedLineEval evalSegments(const std::vector<Segment> &segs, const EvalContext &ctx)
{
  const BracketedLineQuery query{ctx.chart, segs, ctx.reference, ctx.quant, ctx.l1, ctx.l2, ctx.stepM, ctx.reachM};
  return bracketedLineDeviation(query);
}

void writeBracketStats(std::ofstream &f, const char *name, const std::vector<Segment> &segs, const EvalContext &ctx)
{
  const BracketedLineEval eval = evalSegments(segs, ctx);
  f << "BRACKET " << name << " reach_m " << eval.bracketReachM << " line_b_n " << eval.lineBracketed.n
    << " line_b_mean " << eval.lineBracketed.mean << " line_b_p95 " << eval.lineBracketed.p95 << " line_b_max "
    << eval.lineBracketed.max << " ref_b_n " << eval.refBracketed.n << " ref_b_mean " << eval.refBracketed.mean
    << " ref_b_p95 " << eval.refBracketed.p95 << " ref_b_max " << eval.refBracketed.max << " cover100 "
    << eval.refCover100 << " cover250 " << eval.refCover250 << " cover500 " << eval.refCover500 << " line_u_n "
    << eval.lineUnbounded.n << " ref_u_n " << eval.refUnbounded.n << '\n';
}

void writeBracketMorph(std::ofstream &f, const char *name, const MorphResult &morph, const EvalContext &ctx)
{
  writeBracketStats(f, name, morphSegments(morph, ctx.quant), ctx);
}

bool neighbours(const ContourGraph &g, double holdout, double &l1, double &l2)
{
  const auto it = std::lower_bound(g.levels.begin(), g.levels.end(), holdout);
  if (it == g.levels.end() || std::abs(*it - holdout) > 1e-9 || it == g.levels.begin() || it + 1 == g.levels.end())
  {
    return false;
  }
  l1 = *(it - 1);
  l2 = *(it + 1);
  return true;
}

} // namespace

int main(int argc, char **argv)
{
  const Args args = parse(argc, argv);
  if (args.help || args.chart.empty() || args.out.empty())
  {
    std::fprintf(stderr, "usage: lines_first_lab CHART --out FILE [--level H --l1 A --l2 B] [--step M]\n"
                         "                         [--influence M] [--clearance M] [--smooth-passes N]\n");
    return args.help ? 0 : 1;
  }
  const SparseChart chart = readChart(args.chart);
  const ContourGraph graph = buildContourGraph(chart);
  double holdout = args.holdout;
  if (holdout == 0.0)
  {
    holdout = widestHoldoutLevel(chart);
  }
  double l1 = args.l1;
  double l2 = args.l2;
  if ((l1 == 0.0 || l2 == 0.0) && !neighbours(graph, holdout, l1, l2))
  {
    std::fprintf(stderr, "holdout %.6g is not an interior charted ladder rung\n", holdout);
    return 1;
  }
  const double fraction = (holdout - l1) / (l2 - l1);
  const Quantizer quant(chart.scaleX, chart.scaleY, chart.originX, chart.originY);
  const HoldoutChart held = holdOutLevel(chart, holdout);
  const std::vector<Segment> l1segs = levelSegments(chart, l1);
  const std::vector<Segment> l2segs = levelSegments(chart, l2);

  const MorphResult nearest = buildMorphLines(chart, l1, l2, fraction, CorrMethod::Nearest);
  const MorphResult normal = buildMorphLines(chart, l1, l2, fraction, CorrMethod::NormalRay);
  const MorphResult mutual = buildMorphLines(chart, l1, l2, fraction, CorrMethod::Mutual);
  const MorphResult midline = buildMorphLines(chart, l1, l2, 0.5, CorrMethod::Nearest);
  SoundingFusionParams fusionParams;
  fusionParams.shallowLevel = l1;
  fusionParams.deepLevel = l2;
  fusionParams.targetLevel = holdout;
  fusionParams.influenceM = args.influenceM;
  fusionParams.clearanceM = args.clearanceM;
  fusionParams.smoothPasses = args.smoothPasses;
  const FusedMorphResult fused = fuseMorphWithSoundings(chart, nearest, fusionParams);

  StripBenchOptions benchOpts;
  benchOpts.holdoutLevel = holdout;
  benchOpts.sampleStepM = args.stepM;
  benchOpts.densify = StripDensify::Naive;
  const StripBenchResult naive = runStripBenchmark(chart, benchOpts);
  if (!naive.mesh.has_value() || !naive.haveStrip)
  {
    std::fprintf(stderr, "naive surface control has no usable %.6g bracket\n", holdout);
    return 1;
  }
  const EvalContext evalCtx{chart, held.referenceSegments, quant, l1, l2, args.stepM, naive.bracketReachM};

  std::ofstream f(args.out);
  if (!f)
  {
    std::fprintf(stderr, "cannot write %s\n", args.out.c_str());
    return 1;
  }
  f.precision(12);
  f << "META chart " << args.chart << " holdout " << holdout << " l1 " << l1 << " l2 " << l2 << " fraction " << fraction
    << " step_m " << args.stepM << " bracket_reach_m " << naive.bracketReachM
    << " oracle_ceiling_m 4.10 oracle_context GR4APP12_budget16384_bracketed\n";
  writeStats(f, "nearest", nearest, held.referenceSegments, quant, args.stepM);
  writeStats(f, "normal_ray", normal, held.referenceSegments, quant, args.stepM);
  writeStats(f, "mutual", mutual, held.referenceSegments, quant, args.stepM);
  writeStats(f, "midline_nearest_t05", midline, held.referenceSegments, quant, args.stepM);
  writeStats(f, "fused", fused.morph, held.referenceSegments, quant, args.stepM);
  f << "FUSION inside_soundings " << fused.fusion.insideSoundings << " shallow_evidence "
    << fused.fusion.shallowEvidence << " deep_evidence " << fused.fusion.deepEvidence << " constrained_vertices "
    << fused.fusion.constrainedVertices << " conflicted_vertices " << fused.fusion.conflictedVertices
    << " shifted_vertices " << fused.fusion.shiftedVertices << " violations_before " << fused.fusion.violationsBefore
    << " violations_after " << fused.fusion.violationsAfter << " mean_abs_shift_m " << fused.fusion.meanAbsShiftM
    << " max_shift_m " << fused.fusion.maxShiftM << '\n';
  writeBracketStats(f, "naive_surface", naive.reconstruction, evalCtx);
  writeBracketMorph(f, "nearest", nearest, evalCtx);
  writeBracketMorph(f, "normal_ray", normal, evalCtx);
  writeBracketMorph(f, "mutual", mutual, evalCtx);
  writeBracketMorph(f, "midline_nearest_t05", midline, evalCtx);
  writeBracketMorph(f, "fused", fused.morph, evalCtx);
  writeSegments(f, "L1", l1segs, quant);
  writeSegments(f, "L2", l2segs, quant);
  writeSegments(f, "REF", held.referenceSegments, quant);
  writeSegments(f, "NAIVE", naive.reconstruction, quant);
  writeMorph(f, "NEAREST", nearest);
  writeMorph(f, "NORMAL", normal);
  writeMorph(f, "MUTUAL", mutual);
  writeMorph(f, "MIDLINE", midline);
  writeMorph(f, "FUSED", fused.morph);
  std::printf("wrote %s (holdout %.6g, bracket %.6g..%.6g, t %.6g)\n", args.out.c_str(), holdout, l1, l2, fraction);
  return 0;
}
