// #6 / #158: vertical seabed section (cross-section) — TIN depth along world line (x1,y1)->(x2,y2).
// Renders with tools/render_section.py or Q3 profile scripts. All geometry — C++ (sampleDepth over TIN);
// Python only reads CSV and draws.
//
// Usage:
//   section_profile <chart> <x1> <y1> <x2> <y2> <out.csv> [n=200]
//   section_profile <chart> <x1> <y1> <x2> <y2> <out.csv> [n=200] --compare-holdout <H> [--tension-scale <S>]
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <string>

#include "cdt_input.h"
#include "chart_reader.h"
#include "dcel.h"
#include "geomorph/chart_forms.h"
#include "interpolate/sample.h"
#include "interpolate/tension_surface.h"
#include "stage4.h"
#include "validate/strip_bench.h"

namespace
{

struct ProfileArgs
{
  std::string chart;
  double x1 = 0.0, y1 = 0.0, x2 = 0.0, y2 = 0.0;
  std::string out;
  int n = 200;
  std::optional<double> holdout;
  double tensionScale = 2.5;
  bool navierContours = false;
  double depthPower = 1.0;
  bool adaptiveDepthPower = false;
  double fcNormalWeight = 0.0;
  double planCurvGain = 0.0;
  double anisoGain = 0.0;
  double bankWeight = 0.0;
  double thalwegWeight = 0.0;
  double thalwegMaxCorridorM = 0.0;
};

void parseOptFlag(int &i, int argc, char **argv, ProfileArgs &a)
{
  const std::string s = argv[i];
  if (s == "--compare-holdout" && i + 1 < argc)
    a.holdout = std::atof(argv[++i]);
  else if (s == "--tension-scale" && i + 1 < argc)
    a.tensionScale = std::atof(argv[++i]);
  else if (s == "--tension-navier-contours")
    a.navierContours = true;
  else if (s == "--tension-power" && i + 1 < argc)
    a.depthPower = std::atof(argv[++i]);
  else if (s == "--tension-adaptive-power")
    a.adaptiveDepthPower = true;
  else if (s == "--tension-fc-normal" && i + 1 < argc)
    a.fcNormalWeight = std::atof(argv[++i]);
  else if (s == "--tension-curv-gain" && i + 1 < argc)
    a.planCurvGain = std::atof(argv[++i]);
  else if (s == "--tension-aniso" && i + 1 < argc)
    a.anisoGain = std::atof(argv[++i]);
}

// Opt-in geomorphology flags (P5/P6), parsed apart from parseOptFlag to keep its complexity in budget.
void parseGeomorphFlag(int &i, int argc, char **argv, ProfileArgs &a)
{
  const std::string s = argv[i];
  if (s == "--tension-bank" && i + 1 < argc)
    a.bankWeight = std::atof(argv[++i]);
  else if (s == "--tension-thalweg" && i + 1 < argc)
    a.thalwegWeight = std::atof(argv[++i]);
  else if (s == "--tension-thalweg-max-width" && i + 1 < argc)
    a.thalwegMaxCorridorM = std::atof(argv[++i]);
}

bool parseArgs(int argc, char **argv, ProfileArgs &a)
{
  if (argc < 7)
    return false;
  a.chart = argv[1];
  a.x1 = std::atof(argv[2]);
  a.y1 = std::atof(argv[3]);
  a.x2 = std::atof(argv[4]);
  a.y2 = std::atof(argv[5]);
  a.out = argv[6];
  int i = 7;
  if (i < argc && argv[i][0] != '-')
    a.n = std::atoi(argv[i++]);
  for (; i < argc; ++i)
  {
    parseOptFlag(i, argc, argv, a);
    parseGeomorphFlag(i, argc, argv, a);
  }
  return a.n > 0;
}

void writeSingleProfile(const leadline::Stage4Mesh &mesh, const ProfileArgs &a, std::FILE *f)
{
  std::fprintf(f, "dist_m,depth_m,wx,wy\n");
  const double dx = a.x2 - a.x1, dy = a.y2 - a.y1, len = std::hypot(dx, dy);
  int hit = 0;
  for (int i = 0; i <= a.n; ++i)
  {
    const double t = static_cast<double>(i) / a.n;
    const double wx = a.x1 + t * dx, wy = a.y1 + t * dy;
    const std::optional<double> z = leadline::sampleDepth(mesh.tin, mesh.dcel, mesh.quant.toGrid(wx, wy), 0);
    if (z)
    {
      std::fprintf(f, "%.3f,%.4f,%.2f,%.2f\n", t * len, *z, wx, wy);
      ++hit;
    }
  }
  std::printf("wrote %s: %d/%d samples on-mesh along %.1f m\n", a.out.c_str(), hit, a.n + 1, len);
}

leadline::TensionSurfaceParams tensionParamsFromArgs(const ProfileArgs &a)
{
  leadline::TensionSurfaceParams tp;
  tp.tensionScale = a.tensionScale;
  tp.navierContours = a.navierContours;
  tp.depthPower = a.depthPower;
  tp.adaptiveDepthPower = a.adaptiveDepthPower;
  tp.fcNormalWeight = a.fcNormalWeight;
  tp.planCurvGain = a.planCurvGain;
  tp.anisoGain = a.anisoGain;
  tp.bankWeight = a.bankWeight;
  tp.thalwegWeight = a.thalwegWeight;
  tp.thalwegMaxCorridorM = a.thalwegMaxCorridorM;
  return tp;
}

void writeCompareProfile(const leadline::SparseChart &chart, const ProfileArgs &a, std::FILE *f)
{
  const leadline::Stage4Mesh full = leadline::buildMeshFromChart(chart);
  const leadline::HoldoutChart held = leadline::holdOutLevel(chart, *a.holdout);
  const leadline::Stage4Mesh naive = leadline::buildMeshFromChart(held.chart);
  const auto tens =
      leadline::buildTensionSurface(naive.tin, leadline::cdtInputFromChart(held.chart), held.chart,
                                    leadline::classifyChart(naive.tin, held.chart), tensionParamsFromArgs(a));
  const leadline::Dcel tensDcel = leadline::buildDcel(tens.tin.ct);
  std::fprintf(f, "dist_m,z_full,z_naive,z_tension,wx,wy\n");
  const double dx = a.x2 - a.x1, dy = a.y2 - a.y1, len = std::hypot(dx, dy);
  int hit = 0;
  for (int i = 0; i <= a.n; ++i)
  {
    const double t = static_cast<double>(i) / a.n, wx = a.x1 + t * dx, wy = a.y1 + t * dy;
    const leadline::Point gp = full.quant.toGrid(wx, wy);
    const auto zf = leadline::sampleDepth(full.tin, full.dcel, gp, 0);
    const auto zn = leadline::sampleDepth(naive.tin, naive.dcel, gp, 0);
    const auto zt = leadline::sampleDepth(tens.tin, tensDcel, gp, 0);
    if (zf && zn && zt && (++hit > 0))
      std::fprintf(f, "%.3f,%.4f,%.4f,%.4f,%.2f,%.2f\n", t * len, *zf, *zn, *zt, wx, wy);
  }
  std::printf("wrote %s: %d/%d compare samples (H=%.6g, s=%.3g) along %.1f m\n", a.out.c_str(), hit, a.n + 1,
              *a.holdout, a.tensionScale, len);
}

} // namespace

int main(int argc, char **argv)
{
  ProfileArgs a;
  if (!parseArgs(argc, argv, a))
  {
    std::fprintf(stderr, "usage: section_profile <chart> <x1> <y1> <x2> <y2> <out.csv> [n=200] "
                         "[--compare-holdout H] [--tension-scale S]\n");
    return 2;
  }
  std::FILE *f = std::fopen(a.out.c_str(), "w");
  if (f == nullptr)
  {
    std::fprintf(stderr, "cannot write %s\n", a.out.c_str());
    return 1;
  }
  const leadline::SparseChart chart = leadline::readChart(a.chart);
  if (a.holdout.has_value())
    writeCompareProfile(chart, a, f);
  else
    writeSingleProfile(leadline::buildMeshFromChart(chart), a, f);
  std::fclose(f);
  return 0;
}
