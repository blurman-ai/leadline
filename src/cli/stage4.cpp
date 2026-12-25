#include <cstdio>
#include <exception>
#include <fstream>
#include <iomanip>
#include <vector>

#include "cli/display_mesh.h"
#include "geomorph/confidence.h"
#include "geomorph/wall_zdouble.h"
#include "interpolate/sample.h"
#include "seabed.h"
#include "seabed_sampling.h"
#include "stage4_sampler.h"
#include "validate/error_metrics.h"

namespace leadline::cli
{
namespace
{

// Sample naive (P1), geomorph (aniso), and confidence at each truth node (fields on same grid).
void sampleStage4Fields(const Stage4Mesh &m, const leadline::TruthField &truth, leadline::TruthField &naive,
                        leadline::TruthField &geo, leadline::TruthField &conf)
{
  const leadline::ConfidenceField confidence(m.chart);
  const leadline::WallField wf = leadline::buildWallField(m.dcel, m.tin);
  int hint = 0;
  for (int j = 0; j < truth.ny(); ++j)
  {
    for (int i = 0; i < truth.nx(); ++i)
    {
      const auto q = m.quant.toGrid(truth.worldX(i), truth.worldY(j));
      const int f = leadline::locateFace(m.dcel, q, hint);
      if (f < 0)
      {
        naive.set(i, j, truth.at(i, j));
        geo.set(i, j, truth.at(i, j));
        conf.set(i, j, 0.0);
        continue;
      }
      hint = f;
      naive.set(i, j, leadline::baryDepth(m.tin, f, q));
      geo.set(i, j, leadline::geomorphDepthAt(m, wf, f, q));
      conf.set(i, j, confidence.atGrid(m.tin, f, {static_cast<double>(q.x), static_cast<double>(q.y)}, geo.at(i, j)));
    }
  }
}

const char *regionTag(leadline::Region r)
{
  switch (r)
  {
  case leadline::Region::Channel:
    return "channel";
  case leadline::Region::Bank:
    return "bank";
  case leadline::Region::Slope:
    return "slope";
  default:
    return "wall";
  }
}

void writeStage4Metrics(const std::string &path, const std::vector<leadline::RegionReport> &reps)
{
  std::ofstream out(path);
  out << std::setprecision(6);
  out << "# region n rmse_naive rmse_geomorph reduction_pct\n";
  for (const leadline::RegionReport &r : reps)
  {
    out << regionTag(r.region) << ' ' << r.naive.n << ' ' << r.naive.rmse << ' ' << r.geomorph.rmse << ' '
        << r.reductionPct << '\n';
  }
}
void runStage4(const std::string &out, const leadline::GridSpec &spec, const leadline::TruthField &truth)
{
  const Stage4Mesh m = buildDisplayMesh(truth);
  leadline::TruthField naive(spec);
  leadline::TruthField geo(spec);
  leadline::TruthField conf(spec);
  sampleStage4Fields(m, truth, naive, geo, conf);
  truth.writeText(out + "/truth.grid");
  naive.writeText(out + "/naive.grid");
  geo.writeText(out + "/geomorph.grid");
  conf.writeText(out + "/confidence.grid");
  const leadline::SeabedParams params{};
  const leadline::ValidationInput vi{m.tin, m.dcel, m.af, truth, m.quant, params};
  writeStage4Metrics(out + "/metrics.txt", leadline::regionReports(vi));
}

} // namespace

int cmdStage4(int argc, char **argv)
{
  if (argc < 3)
  {
    std::fprintf(stderr, "stage4: usage: stage4 <outdir>\n");
    return 2;
  }
  const leadline::GridSpec spec{201, 201, 0.0, 0.0, 5.0, 5.0};
  const leadline::TruthField truth = leadline::sampleSeabed(leadline::SeabedParams{}, spec);
  try
  {
    runStage4(argv[2], spec, truth);
    std::printf("stage4: wrote truth/naive/geomorph/confidence grids + metrics.txt to %s\n", argv[2]);
  }
  catch (const std::exception &e)
  {
    std::fprintf(stderr, "stage4: %s\n", e.what());
    return 3;
  }
  return 0;
}

} // namespace leadline::cli
