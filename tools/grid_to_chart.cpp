// grid_to_chart: TruthField text grid -> sparse.chart via buildSparseChart — the SAME chart
// fabrication every synthetic scene uses (a dense DTM is ground truth, never pipeline input,
// BRIEF §1). Lets real bathymetry fixtures (e.g. tests/fixtures/real/trench_80.grid) drive the
// strip/interpolate labs exactly like --chart scenes do.
//
// usage: grid_to_chart <in.grid> <out.chart> [--levels 160,180,...] [--scale S]
//                       [--sounding-step N] [--target-scale-denom D] [--smooth]
//                       [--extra <file>]
// defaults: scale 100 grid/m, sounding-step 8, no generalization/smoothing.
// --extra <file> appends world-coordinate chart features (not truth memberships):
//   WALL <QUAY|COASTLINE> <dryHeightM> <x0> <y0> <x1> <y1> ...   (polyline, one per line)
//   LAND <x0> <y0> <x1> <y1> ...                                (closed ring, one per line)
//   SOUNDING <x> <y> <depth>                                    (cartographic sounding)
// Walls become break/protect lines before contour extraction; soundings are appended after
// buildSparseChart. Never reads a truth raster into the pipeline.
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <numeric>
#include <sstream>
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
  std::string extraPath;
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
    else if (arg == "--extra" && i + 1 < argc)
    {
      extraPath = argv[++i];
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

  std::vector<Wall> extraWalls;
  std::vector<LandArea> extraLand;
  std::vector<Sounding> extraSoundings;
  if (!extraPath.empty())
  {
    std::ifstream in(extraPath);
    if (!in)
    {
      std::fprintf(stderr, "cannot open extra file %s\n", extraPath.c_str());
      return 2;
    }
    std::string line;
    while (std::getline(in, line))
    {
      if (line.empty() || line[0] == '#')
      {
        continue;
      }
      std::istringstream ss(line);
      std::string kw;
      ss >> kw;
      if (kw == "WALL")
      {
        std::string type;
        double dry = 0.0;
        ss >> type >> dry;
        Wall w;
        w.type = type == "QUAY" ? WallType::Quay : WallType::Coastline;
        w.drySideHeightM = dry;
        double wx = 0.0, wy = 0.0;
        while (ss >> wx >> wy)
        {
          w.line.push_back(quant.toGrid(wx, wy));
        }
        for (std::size_t k = 0; k + 1 < w.line.size(); ++k)
        {
          opts.breakLines.push_back(Segment{w.line[k], w.line[k + 1]});
          opts.protectLines.push_back(Segment{w.line[k], w.line[k + 1]});
        }
        extraWalls.push_back(std::move(w));
      }
      else if (kw == "LAND")
      {
        std::vector<Point> ring;
        double wx = 0.0, wy = 0.0;
        while (ss >> wx >> wy)
        {
          ring.push_back(quant.toGrid(wx, wy));
        }
        LandArea la;
        for (std::size_t k = 0; k < ring.size(); ++k)
        {
          la.boundary.push_back(Segment{ring[k], ring[(k + 1) % ring.size()]});
        }
        extraLand.push_back(std::move(la));
      }
      else if (kw == "SOUNDING")
      {
        double wx = 0.0, wy = 0.0, depth = 0.0;
        ss >> wx >> wy >> depth;
        extraSoundings.push_back(Sounding{quant.toGrid(wx, wy), depth, SoundingRole::Cartographic});
      }
      else
      {
        std::fprintf(stderr, "unknown extra keyword %s\n", kw.c_str());
        return 2;
      }
    }
  }

  SparseChart chart = buildSparseChart(field, quant, opts);
  for (const Wall &w : extraWalls)
  {
    chart.walls.push_back(w);
  }
  for (const LandArea &la : extraLand)
  {
    chart.land.push_back(la);
  }
  for (const Sounding &s : extraSoundings)
  {
    bool duplicate = false;
    for (const Sounding &e : chart.soundings)
    {
      if (e.pos == s.pos)
      {
        duplicate = true;
        break;
      }
    }
    if (!duplicate)
    {
      chart.soundings.push_back(s);
    }
  }
  writeChart(chart, argv[2]);
  std::size_t segs = 0;
  for (const Contour &c : chart.contours)
  {
    segs += c.segments.size();
  }
  std::printf("wrote %s: grid %dx%d scale %.0f levels=%zu segments=%zu soundings=%zu depare=%zu walls=%zu land=%zu\n",
              argv[2], field.nx(), field.ny(), scale, levels.size(), segs, chart.soundings.size(), chart.depare.size(),
              chart.walls.size(), chart.land.size());
  return 0;
}
