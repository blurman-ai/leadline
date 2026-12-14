// grid_to_chart: TruthField text grid -> sparse.chart via buildSparseChart — the SAME chart
// fabrication every synthetic scene uses (a dense DTM is ground truth, never pipeline input,
// BRIEF §1). Lets real bathymetry fixtures (e.g. tests/fixtures/real/trench_80.grid) drive the
// strip/interpolate labs exactly like --chart scenes do.
//
// usage: grid_to_chart <in.grid> <out.chart> [--levels 160,180,...] [--scale S]
//                       [--sounding-step N] [--target-scale-denom D] [--smooth]
// defaults: scale 100 grid/m, sounding-step 8, no generalization/smoothing.
#include <cstdio>
#include <cstdlib>
#include <numeric>
#include <string>
#include <vector>

#include "chart_ops.h"
#include "chart_writer.h"
#include "quantizer.h"
#include "truth_field.h"

using namespace leadline;

int main(int argc, char **argv)
{
  if (argc < 3)
  {
    std::fprintf(stderr,
                 "usage: %s <in.grid> <out.chart> [--levels a,b,c] [--scale S] [--sounding-step N] "
                 "[--target-scale-denom D] [--smooth]\n",
                 argv[0]);
    return 2;
  }
  double scale = 100.0;
  int soundingStep = 8;
  double targetScaleDenom = 0.0;
  bool smooth = false;
  std::vector<double> levels;
  for (int i = 3; i < argc; ++i)
  {
    const std::string arg = argv[i];
    if (arg == "--levels" && i + 1 < argc)
    {
      std::string list = argv[++i];
      for (char &c : list)
      {
        if (c == ',')
        {
          c = ' ';
        }
      }
      std::string tok;
      for (std::size_t k = 0; k <= list.size(); ++k)
      {
        if (k == list.size() || list[k] == ' ')
        {
          if (!tok.empty())
          {
            levels.push_back(std::atof(tok.c_str()));
            tok.clear();
          }
        }
        else
        {
          tok.push_back(list[k]);
        }
      }
    }
    else if (arg == "--scale" && i + 1 < argc)
    {
      scale = std::atof(argv[++i]);
    }
    else if (arg == "--sounding-step" && i + 1 < argc)
    {
      soundingStep = std::atoi(argv[++i]);
    }
    else if (arg == "--target-scale-denom" && i + 1 < argc)
    {
      targetScaleDenom = std::atof(argv[++i]);
    }
    else if (arg == "--smooth")
    {
      smooth = true;
    }
    else
    {
      std::fprintf(stderr, "unknown arg %s\n", arg.c_str());
      return 2;
    }
  }
  if (levels.size() < 2)
  {
    std::fprintf(stderr, "need >= 2 levels (--levels a,b,c)\n");
    return 2;
  }
  const TruthField field = TruthField::readText(argv[1]);
  const Quantizer quant(scale, 0.0, 0.0);
  ChartBuildOptions opts;
  opts.levels = levels;
  opts.depareZmin = levels.front();
  opts.depareZmax = levels.back();
  opts.soundingStep = soundingStep;
  opts.targetScaleDenom = targetScaleDenom;
  opts.smoothContourCorners = smooth;
  const SparseChart chart = buildSparseChart(field, quant, opts);
  writeChart(chart, argv[2]);
  std::size_t segs = 0;
  for (const Contour &c : chart.contours)
  {
    segs += c.segments.size();
  }
  std::printf("wrote %s: grid %dx%d scale %.0f levels=%zu segments=%zu soundings=%zu depare=%zu\n", argv[2], field.nx(),
              field.ny(), scale, levels.size(), segs, chart.soundings.size(), chart.depare.size());
  return 0;
}
