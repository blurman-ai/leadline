// Multi-scale fuzzy-membership gate for bank/ridge (062). On analytic seabed at each grid node
// output (x, y, depth, membership): membership∈[0,1] — scale-robust convexity of
// plan-curvature (banking peak/ridge, Fisher-Wood-Cheng 2004). Should be high ON bank (300,660)
// and low on shoulders of channel/slope, where single-scale smears. Logic — C++ (bankMembershipAt);
// field rendered by plot_membership.py. Input for plotter: stdout '# x y depth membership'.
#include <cstdio>

#include "geomorph/curvature.h"
#include "interpolate/sample.h"
#include "quantizer.h"
#include "seabed.h"
#include "stage4.h"
#include "truth_field.h"

using namespace leadline;

namespace
{

void sampleMembershipGrid(const Stage4Mesh &mesh, int n)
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
      const double depth = anisoEstimateAt(mesh.tin, mesh.dcel, mesh.af, f, q);
      const double mu = bankMembershipAt(mesh.tin, mesh.dcel, mesh.af, f, q);
      std::printf("%.3f %.3f %.4f %.4f\n", xm, ym, depth, mu);
    }
  }
}

} // namespace

int main()
{
  const SeabedParams p;
  const GridSpec spec{201, 201, 0.0, 0.0, 5.0, 5.0};
  const TruthField truth = sampleSeabed(p, spec);
  const Stage4Mesh mesh = buildStage4Mesh(truth);
  std::fprintf(stderr, "  analytics: verts=%zu faces=%zu; bank at (%.0f,%.0f)\n", mesh.tin.ct.mesh.vertices.size(),
               mesh.tin.ct.mesh.triangles.size(), p.bankX, p.bankY);

  std::printf("# x_m y_m depth membership\n");
  sampleMembershipGrid(mesh, 200);
  return 0;
}
