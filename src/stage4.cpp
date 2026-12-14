#include "stage4.h"

#include <cstddef>
#include <utility>

#include "cdt.h"
#include "cdt_input.h"
#include "chart_ops.h"
#include "geomorph/wall_zdouble.h"
#include "interpolate/aniso_estimator.h"
#include "seabed.h"
#include "stage4_sampler.h"
#include "tin_build.h"

namespace leadline
{

double geomorphDepthAt(const Stage4Mesh &mesh, const WallField &wf, int face, Point q)
{
  const Triangle &t = mesh.tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const bool wall = wf.ref[static_cast<std::size_t>(t.a)] >= 0 || wf.ref[static_cast<std::size_t>(t.b)] >= 0 ||
                    wf.ref[static_cast<std::size_t>(t.c)] >= 0;
  return wall ? wallBaryDepth(mesh.tin, wf, face, q) : anisoEstimateAt(mesh.tin, mesh.dcel, mesh.af, face, q);
}

// cppcheck-suppress passedByValue
Stage4Mesh buildMeshFromCdtInput(CdtInput in, const Quantizer &quant, const SparseChart &chart)
{
  ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
  TinField tin = buildTinField(ct, in.depth);
  Dcel dcel = buildDcel(tin.ct);
  AnisoField af = buildAnisoField(tin, dcel, AnisoParams{});
  return Stage4Mesh{std::move(tin), std::move(dcel), std::move(af), quant, chart};
}

Stage4Mesh buildMeshFromChart(const SparseChart &chart)
{
  const Quantizer quant(chart.scaleX, chart.scaleY, chart.originX, chart.originY);
  return buildMeshFromCdtInput(cdtInputFromChart(chart), quant, chart);
}

Stage4Mesh buildStage4MeshWithOpts(const TruthField &truth, ChartBuildOptions opts)
{
  const Quantizer quant(1000.0, 0.0, 0.0);
  const Wall wall = buildWall(SeabedParams{}, quant);
  for (std::size_t k = 0; k + 1 < wall.line.size(); ++k) // protect contour vertices at wall (086/§59)
  {
    const Segment seg{wall.line[k], wall.line[k + 1]};
    opts.protectLines.push_back(seg);
    opts.breakLines.push_back(seg);
  }
  SparseChart chart = buildSparseChart(truth, quant, opts);
  chart.walls.push_back(wall);
  return buildMeshFromChart(chart);
}

Stage4Mesh buildStage4Mesh(const TruthField &truth, double targetScaleDenom)
{
  ChartBuildOptions opts;
  opts.levels = {5.0, 10.0, 15.0, 20.0};
  opts.soundingStep = 10;
  opts.targetScaleDenom = targetScaleDenom;
  opts.smoothContourCorners = true; // 086: synthetic test chart resembles a real chart (smooth isobaths)
  return buildStage4MeshWithOpts(truth, opts);
}

} // namespace leadline
