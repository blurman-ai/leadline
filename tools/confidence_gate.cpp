// Gate data for confidence field (§0.5, 031): geomorph surface of Stage-4 on analytic bottom, at each
// grid node — (x,y,depth,confidence). Confidence high at original chart nodes (soundings/contours),
// low in center of large empty faces (far from data). Samples same surface as
// measured (geomorphDepthAt), confidence — confidenceAt on same point-location. Logic in C++;
// transparency/hatching by confidence drawn by plot_confidence.py.
#include <cstdio>

#include "geomorph/confidence.h"
#include "geomorph/wall_zdouble.h"
#include "interpolate/sample.h"
#include "seabed.h"
#include "seabed_sampling.h"
#include "stage4.h"
#include "stage4_sampler.h"

using namespace leadline;

namespace
{

// Regular sampling n×n nodes over domain 1000×1000 m: Stage-4 depth and confidence in same
// point-located face. f<0 (outside TIN) -> nan stub for plotter.
void sampleConfidenceGrid(const Stage4Mesh &mesh, const WallField &wf, double dRef, int n)
{
  int hint = 0;
  for (int j = 0; j <= n; ++j)
  {
    for (int i = 0; i <= n; ++i)
    {
      const double xm = (1000.0 * i) / n;
      const double ym = (1000.0 * j) / n;
      const Point q = mesh.quant.toGrid(xm, ym);
      const int f = locateFace(mesh.dcel, q, hint);
      if (f < 0)
      {
        std::printf("%.3f %.3f nan nan\n", xm, ym);
        continue;
      }
      hint = f;
      std::printf("%.3f %.3f %.4f %.4f\n", xm, ym, geomorphDepthAt(mesh, wf, f, q), confidenceAt(mesh.tin, f, q, dRef));
    }
  }
}

} // namespace

int main()
{
  const GridSpec spec{201, 201, 0.0, 0.0, 5.0, 5.0};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  const Stage4Mesh mesh = buildStage4Mesh(truth);
  const WallField wf = buildWallField(mesh.dcel, mesh.tin);
  const double dRef = referenceScale(mesh.tin);
  // 135: dRef (grid units) -> metres for a stderr diagnostic. This gate runs on synthetic isotropic
  // seabed, so scaleX == scaleY; a mean edge length has no single axis anyway.
  std::fprintf(stderr, "  analytics: vertices=%zu faces=%zu dRef=%.1f m (mean edge length)\n",
               mesh.tin.ct.mesh.vertices.size(), mesh.tin.ct.mesh.triangles.size(), dRef / mesh.quant.scaleX());

  std::printf("# x_m y_m depth confidence\n");
  sampleConfidenceGrid(mesh, wf, dRef, 240);
  return 0;
}
