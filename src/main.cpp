#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

#include "chart.h"
#include "quantizer.h"
#include "truth_field.h"

namespace
{

constexpr const char *kVersion = "leadline 0.0.0 (scaffold)";

void printHelp()
{
  std::printf("%s\n", kVersion);
  std::printf("usage:\n");
  std::printf("  leadline --version\n");
  std::printf("  leadline gen-seabed <out.grid>          generate the analytic truth seabed\n");
  std::printf("  leadline stage1 <outdir>                analytic Stage 1: truth.grid + sparse.chart\n");
  std::printf("  leadline stage1-grid <in.grid> <out>    Stage 1 on a real DTM grid -> out chart\n");
}

int cmdGenSeabed(int argc, char **argv)
{
  if (argc < 3)
  {
    std::fprintf(stderr, "gen-seabed: missing <out.grid>\n");
    return 2;
  }
  const leadline::SeabedParams params;
  const leadline::GridSpec spec{201, 201, 0.0, 0.0, 5.0, 5.0};
  const leadline::TruthField truth = leadline::sampleSeabed(params, spec);
  truth.writeText(argv[2]);
  std::printf("wrote truth field %dx%d to %s\n", truth.nx(), truth.ny(), argv[2]);
  return 0;
}

int cmdStage1(int argc, char **argv)
{
  if (argc < 3)
  {
    std::fprintf(stderr, "stage1: missing <outdir>\n");
    return 2;
  }
  const std::string outdir = argv[2];
  const leadline::SeabedParams params;
  const leadline::GridSpec spec{201, 201, 0.0, 0.0, 5.0, 5.0};
  const leadline::TruthField truth = leadline::sampleSeabed(params, spec);
  truth.writeText(outdir + "/truth.grid");

  const leadline::Quantizer quant(1000.0, 0.0, 0.0); // мм-сетка над доменом 0..1000 м
  leadline::SparseChart chart = leadline::buildSparseChart(truth, quant, leadline::ChartBuildOptions{});
  chart.walls.push_back(leadline::buildWall(params, quant)); // аналитическая стена
  leadline::writeChart(chart, outdir + "/sparse.chart");

  std::printf("stage1: wrote %s/truth.grid and %s/sparse.chart\n", outdir.c_str(), outdir.c_str());
  return 0;
}

// Подобрать «круглые» уровни изобат и DEPARE-полосу по диапазону глубин реального поля.
leadline::ChartBuildOptions deriveOptions(const leadline::TruthField &field)
{
  double mn = field.at(0, 0);
  double mx = field.at(0, 0);
  for (int j = 0; j < field.ny(); ++j)
  {
    for (int i = 0; i < field.nx(); ++i)
    {
      mn = std::min(mn, field.at(i, j));
      mx = std::max(mx, field.at(i, j));
    }
  }
  const double range = mx - mn;
  const double interval = (range > 150.0) ? 50.0 : (range > 60.0) ? 20.0 : 10.0;

  leadline::ChartBuildOptions opts;
  opts.levels.clear();
  for (double level = std::ceil(mn / interval) * interval; level < mx; level += interval)
  {
    opts.levels.push_back(level);
  }
  opts.soundingStep = std::max(1, std::min(field.nx(), field.ny()) / 14);
  if (opts.levels.size() >= 3)
  {
    opts.depareZmin = opts.levels[1];
    opts.depareZmax = opts.levels[opts.levels.size() - 2];
  }
  return opts;
}

int cmdStage1Grid(int argc, char **argv)
{
  if (argc < 4)
  {
    std::fprintf(stderr, "stage1-grid: usage: stage1-grid <in.grid> <out.chart>\n");
    return 2;
  }
  const leadline::TruthField truth = leadline::TruthField::readText(argv[2]);
  const leadline::Quantizer quant(100.0, 0.0, 0.0); // см-сетка
  const leadline::ChartBuildOptions opts = deriveOptions(truth);
  const leadline::SparseChart chart = leadline::buildSparseChart(truth, quant, opts);
  leadline::writeChart(chart, argv[3]);
  std::printf("stage1-grid: wrote %s (%zu isobath levels)\n", argv[3], opts.levels.size());
  return 0;
}

} // namespace

int main(int argc, char **argv)
{
  const std::string cmd = (argc > 1) ? argv[1] : "";

  if (cmd == "--version")
  {
    std::printf("%s\n", kVersion);
    return 0;
  }
  if (cmd == "--help" || cmd.empty())
  {
    printHelp();
    return 0;
  }
  if (cmd == "gen-seabed")
  {
    return cmdGenSeabed(argc, argv);
  }
  if (cmd == "stage1")
  {
    return cmdStage1(argc, argv);
  }
  if (cmd == "stage1-grid")
  {
    return cmdStage1Grid(argc, argv);
  }

  std::fprintf(stderr, "unknown argument: %s\n", cmd.c_str());
  return 2;
}
