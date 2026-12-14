#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>
#include <vector>

#include "chart_reader.h"
#include "geomorph/contour_graph.h"
#include "geomorph/contour_morph.h"
#include "geomorph/sounding_constraint.h"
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
  bool help = false;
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

struct MeasureContext
{
  const std::vector<Segment> *ref = nullptr;
  const std::vector<Segment> *l1 = nullptr;
  const std::vector<Segment> *l2 = nullptr;
  const Quantizer *quant = nullptr;
  double stepM = 10.0;
  double reachM = -1.0;
};

void writeBracketStats(std::ofstream &f, const char *name, const std::vector<Segment> &line, const MeasureContext &ctx)
{
  const BracketDeviationInput fwdIn{&line, ctx.ref, ctx.l1, ctx.l2, ctx.quant, ctx.stepM, ctx.reachM};
  const BracketDeviationInput revIn{ctx.ref, &line, ctx.l1, ctx.l2, ctx.quant, ctx.stepM, ctx.reachM};
  const BracketDeviation fwd = directionalBracketedDeviation(fwdIn);
  const BracketDeviation rev = directionalBracketedDeviation(revIn);
  f << "SUMMARY_BRACKET " << name << " line_br_n " << fwd.bracketed.n << " line_br_mean " << fwd.bracketed.mean
    << " line_br_p95 " << fwd.bracketed.p95 << " line_un_n " << fwd.unbounded.n << " line_un_mean "
    << fwd.unbounded.mean << " ref_br_n " << rev.bracketed.n << " ref_br_mean " << rev.bracketed.mean << " ref_br_p95 "
    << rev.bracketed.p95 << " ref_un_n " << rev.unbounded.n << " ref_un_mean " << rev.unbounded.mean << '\n';
}

void writeNaiveBracketStats(std::ofstream &f, const StripBenchResult &bench)
{
  f << "SUMMARY_BRACKET naive_surface line_br_n " << bench.reconBracketed.n << " line_br_mean "
    << bench.reconBracketed.mean << " line_br_p95 " << bench.reconBracketed.p95 << " line_un_n "
    << bench.reconUnbounded.n << " line_un_mean " << bench.reconUnbounded.mean << " ref_br_n " << bench.refBracketed.n
    << " ref_br_mean " << bench.refBracketed.mean << " ref_br_p95 " << bench.refBracketed.p95 << " ref_un_n "
    << bench.refUnbounded.n << " ref_un_mean " << bench.refUnbounded.mean << '\n';
}

void writeCoverage(std::ofstream &f, const char *name, const std::vector<Segment> &line,
                   const std::vector<ContourLine> &refLines, const Quantizer &q, double stepM)
{
  for (const double radius : {100.0, 250.0, 500.0})
  {
    const CoverageMeasureInput in{&refLines, &line, &q, stepM, radius};
    const std::vector<ComponentCoverage> rows = coverageByReferenceComponent(in);
    double length = 0.0;
    double covered = 0.0;
    for (const ComponentCoverage &row : rows)
    {
      length += row.lengthM;
      covered += row.coveredM;
      f << "COVERAGE_COMPONENT " << name << " radius_m " << radius << " component " << row.component << " length_m "
        << row.lengthM << " covered_m " << row.coveredM << " fraction " << row.fraction << '\n';
    }
    f << "COVERAGE " << name << " radius_m " << radius << " ref_length_m " << length << " covered_m " << covered
      << " fraction " << (length > 0.0 ? covered / length : 0.0) << '\n';
  }
}

void writeSoundingPoints(std::ofstream &f, const SparseChart &chart, const StripFrame &frame, double zStar)
{
  const Quantizer q(chart.scaleX, chart.scaleY, chart.originX, chart.originY);
  for (const Sounding &s : chart.soundings)
  {
    if (s.role != SoundingRole::Cartographic)
    {
      continue;
    }
    const std::array<double, 2> p{q.toWorldX(s.pos.x), q.toWorldY(s.pos.y)};
    if (!stripGeometryAt(frame, p).inside)
    {
      continue;
    }
    f << "PNT " << (s.depth < zStar ? "SHALLOW_SND" : "DEEP_SND") << ' ' << p[0] << ' ' << p[1] << ' ' << s.depth
      << '\n';
  }
}

MorphResult asMorphResult(const std::vector<MorphLine> &lines)
{
  MorphResult out;
  out.lines = lines;
  for (const MorphLine &line : lines)
  {
    out.stats.lengthM += line.lengthM;
  }
  return out;
}

void writeConstraintStats(std::ofstream &f, const SoundingConstraintResult &r, int fallbackLines, double fallbackLen)
{
  const SoundingConstraintStats &s = r.stats;
  f << "SUMMARY_CONSTRAINT fused comps " << r.lines.size() << " soundings " << s.soundings << " inside_strip "
    << s.insideStrip << " ignored_band " << s.ignoredBand << " assigned " << s.assigned << " skipped_far "
    << s.skippedFar << " conflict_vertices " << s.conflictVertices << " dropped " << s.droppedConstraints
    << " constrained_vertices " << s.constrainedVertices << " residual_violations " << s.residualViolations
    << " max_residual_u " << s.maxResidualU << " fallback_lines " << fallbackLines << " fallback_length_m "
    << fallbackLen << '\n';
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
    std::fprintf(stderr, "usage: lines_first_lab CHART --out FILE [--level H --l1 A --l2 B] [--step M]\n");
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
  StripBenchOptions benchOpts;
  benchOpts.holdoutLevel = holdout;
  benchOpts.sampleStepM = args.stepM;
  const StripBenchResult naiveBench = runStripBenchmark(chart, benchOpts);

  const StripFrame frame = buildStripFrame(chart, l1, l2);
  std::vector<MorphLine> fallback;
  if (naiveBench.mesh.has_value())
  {
    const std::vector<MorphLine> normalized = normalizedDistanceLines(naiveBench.mesh->tin, frame, quant, fraction);
    fallback = fallbackAwayFromBackbone(normalized, nearest.lines, 250.0);
  }
  std::vector<MorphLine> fusedInput = nearest.lines;
  fusedInput.insert(fusedInput.end(), fallback.begin(), fallback.end());
  SoundingConstraintParams constraintParams;
  constraintParams.zStar = holdout;
  const SoundingConstraintResult fused = deformBySoundings(fusedInput, held.chart, frame, constraintParams);
  const MorphResult fusedMorph = asMorphResult(fused.lines);
  const MorphResult fallbackMorph = asMorphResult(fallback);
  double fallbackLen = 0.0;
  for (const MorphLine &line : fallback)
  {
    fallbackLen += line.lengthM;
  }

  std::ofstream f(args.out);
  if (!f)
  {
    std::fprintf(stderr, "cannot write %s\n", args.out.c_str());
    return 1;
  }
  f.precision(12);
  f << "META chart " << args.chart << " holdout " << holdout << " l1 " << l1 << " l2 " << l2 << " fraction " << fraction
    << " step_m " << args.stepM << " bracket_reach_m " << naiveBench.bracketReachM
    << " oracle_ceiling_m 4.10 oracle_context GR4APP12_budget16384_bracketed\n";
  writeStats(f, "nearest", nearest, held.referenceSegments, quant, args.stepM);
  writeStats(f, "normal_ray", normal, held.referenceSegments, quant, args.stepM);
  writeStats(f, "mutual", mutual, held.referenceSegments, quant, args.stepM);
  writeStats(f, "midline_nearest_t05", midline, held.referenceSegments, quant, args.stepM);
  writeNaiveBracketStats(f, naiveBench);
  const MeasureContext measure{&held.referenceSegments, &l1segs, &l2segs, &quant, args.stepM, naiveBench.bracketReachM};
  const std::vector<Segment> nearestSegs = morphSegments(nearest, quant);
  writeBracketStats(f, "nearest", nearestSegs, measure);
  writeBracketStats(f, "midline_nearest_t05", morphSegments(midline, quant), measure);
  const std::vector<Segment> fusedSegs = morphSegments(fusedMorph, quant);
  writeBracketStats(f, "fused", fusedSegs, measure);
  writeCoverage(f, "nearest", nearestSegs, held.referenceLines, quant, args.stepM);
  writeCoverage(f, "fused", fusedSegs, held.referenceLines, quant, args.stepM);
  writeCoverage(f, "naive_surface", naiveBench.reconstruction, held.referenceLines, quant, args.stepM);
  writeConstraintStats(f, fused, static_cast<int>(fallback.size()), fallbackLen);
  writeSoundingPoints(f, held.chart, frame, holdout);
  writeSegments(f, "L1", l1segs, quant);
  writeSegments(f, "L2", l2segs, quant);
  writeSegments(f, "REF", held.referenceSegments, quant);
  writeSegments(f, "NAIVE", naiveBench.reconstruction, quant);
  writeMorph(f, "NEAREST", nearest);
  writeMorph(f, "NORMAL", normal);
  writeMorph(f, "MUTUAL", mutual);
  writeMorph(f, "MIDLINE", midline);
  writeMorph(f, "FUSED", fusedMorph);
  writeMorph(f, "FALLBACK", fallbackMorph);
  std::printf("wrote %s (holdout %.6g, bracket %.6g..%.6g, t %.6g)\n", args.out.c_str(), holdout, l1, l2, fraction);
  return 0;
}
