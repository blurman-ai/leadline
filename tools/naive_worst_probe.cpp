// #157 probe — per-sample emission of the naive hidden-isobath measurement. Pure measurement, no
// product logic: run the standard strip benchmark (naive P1 surface), explode both directions into
// per-sample rows carrying the deviation and the situational features of the sample location, and
// write them as space-separated text for tools/analyze_naive_worst.py. Row format:
//   SAMPLE dir D br B x X y Y dev M cross M along M width M u U snd M bend D wig D end M brsh N brdp N refcomp C
// plus a few META/PLAN rows so the analysis script can verify assignments independently.

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>
#include <vector>

#include "chart.h"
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
    else if (s == "--step" && i + 1 < argc)
      a.stepM = std::atof(argv[++i]);
    else if (s == "--help")
      a.help = true;
    else if (!s.empty() && s[0] != '-')
      a.chart = s;
  }
  return a;
}

void writeSample(std::ofstream &f, const StripProbeSample &s)
{
  f << "SAMPLE dir " << s.direction << " br " << (s.bracketed ? 1 : 0) << " x " << s.x << " y " << s.y << " dev "
    << s.devM << " cross " << s.crossM << " along " << s.alongM << " width " << s.widthM << " u " << s.u << " snd "
    << s.sndDistM << " bend " << s.bendDeg << " wig " << s.wigDeg << " end " << s.endDistM << " brsh "
    << s.branchShallow << " brdp " << s.branchDeep << " refcomp " << s.refComp << '\n';
}

void writeRefLines(std::ofstream &f, const std::vector<ContourLine> &lines, const Quantizer &q)
{
  for (std::size_t li = 0; li < lines.size(); ++li)
  {
    const ContourLine &line = lines[li];
    const std::size_t nseg = line.pts.size() - 1 + (line.closed ? 1 : 0);
    for (std::size_t k = 0; k < nseg; ++k)
    {
      const Point &a = line.pts[k];
      const Point &b = line.pts[(k + 1) % line.pts.size()];
      f << "PLAN REF" << li << ' ' << q.toWorldX(a.x) << ' ' << q.toWorldY(a.y) << ' ' << q.toWorldX(b.x) << ' '
        << q.toWorldY(b.y) << '\n';
    }
  }
}

} // namespace

int main(int argc, char **argv)
{
  const Args args = parse(argc, argv);
  if (args.help || args.chart.empty() || args.out.empty())
  {
    std::fprintf(stderr, "usage: naive_worst_probe CHART --out FILE [--level H] [--step M]\n");
    return args.help ? 0 : 1;
  }
  const SparseChart chart = readChart(args.chart);
  StripBenchOptions benchOpts;
  benchOpts.holdoutLevel = args.holdout;
  benchOpts.sampleStepM = args.stepM;
  const StripBenchResult bench = runStripBenchmark(chart, benchOpts);
  if (!bench.mesh.has_value() || !bench.haveStrip)
  {
    std::fprintf(stderr, "no strip for holdout %.6g — nothing to probe\n", args.holdout);
    return 1;
  }
  const std::vector<StripProbeSample> samples = probeStripSamples(bench, args.stepM);

  std::ofstream f(args.out);
  if (!f)
  {
    std::fprintf(stderr, "cannot write %s\n", args.out.c_str());
    return 1;
  }
  f.precision(12);
  f << "META chart " << args.chart << " holdout " << bench.holdoutLevel << " l1 " << bench.l1 << " l2 " << bench.l2
    << " step_m " << args.stepM << " bracket_reach_m " << bench.bracketReachM << " recon_br_n "
    << bench.reconBracketed.n << " recon_br_mean " << bench.reconBracketed.mean << " recon_br_p95 "
    << bench.reconBracketed.p95 << " ref_br_n " << bench.refBracketed.n << " ref_br_mean " << bench.refBracketed.mean
    << " ref_br_p95 " << bench.refBracketed.p95 << '\n';
  for (const StripProbeSample &s : samples)
  {
    writeSample(f, s);
  }
  writeRefLines(f, bench.referenceLines, bench.mesh->quant);
  std::printf("wrote %s: %zu samples (holdout %.6g, bracket %.6g..%.6g)\n", args.out.c_str(), samples.size(),
              bench.holdoutLevel, bench.l1, bench.l2);
  return 0;
}
