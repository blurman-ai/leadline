#include "stage4.h"

#include "cdt.h"
#include "cdt_input.h"
#include "seabed.h"

namespace leadline
{

Stage4Mesh buildStage4Mesh(const TruthField &truth)
{
  const Quantizer quant(1000.0, 0.0, 0.0);
  ChartBuildOptions opts;
  opts.soundingStep = 10;
  SparseChart chart = buildSparseChart(truth, quant, opts);
  chart.walls.push_back(buildWall(SeabedParams{}, quant));
  CdtInput in = cdtInputFromChart(chart);
  ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
  resolveWallNodeDepth(buildDcel(ct), in);
  TinField tin = buildTinField(ct, in.depth);
  Dcel dcel = buildDcel(tin.ct);
  AnisoField af = buildAnisoField(tin, dcel, AnisoParams{});
  return Stage4Mesh{std::move(tin), std::move(dcel), std::move(af), quant, std::move(chart)};
}

} // namespace leadline
