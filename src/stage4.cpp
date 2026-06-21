#include "stage4.h"

#include <cstddef>

#include "cdt.h"
#include "cdt_input.h"
#include "seabed.h"

namespace leadline
{

double geomorphDepthAt(const Stage4Mesh &mesh, const WallField &wf, int face, Point q)
{
  const Triangle &t = mesh.tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const bool wall = wf.ref[static_cast<std::size_t>(t.a)] >= 0 || wf.ref[static_cast<std::size_t>(t.b)] >= 0 ||
                    wf.ref[static_cast<std::size_t>(t.c)] >= 0;
  return wall ? wallBaryDepth(mesh.tin, wf, face, q) : anisoEstimateAt(mesh.tin, mesh.dcel, mesh.af, face, q);
}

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
