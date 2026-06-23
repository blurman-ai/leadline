// Гейт мульти-масштабной fuzzy-membership банки/гребня (062). На аналитическом дне в каждом узле
// сетки выводим (x, y, depth, membership): membership∈[0,1] — устойчивая по масштабам выпуклость
// plan-curvature (banking peak/ridge, Fisher-Wood-Cheng 2004). Должна быть высокой НА банке (300,660)
// и низкой на плечах канала/склоне, где single-scale размазывает. Логика — C++ (bankMembershipAt);
// поле рисует plot_membership.py. Вход для плоттера: stdout '# x y depth membership'.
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
  std::fprintf(stderr, "  аналитика: вершин=%zu граней=%zu; банка в (%.0f,%.0f)\n", mesh.tin.ct.mesh.vertices.size(),
               mesh.tin.ct.mesh.triangles.size(), p.bankX, p.bankY);

  std::printf("# x_m y_m depth membership\n");
  sampleMembershipGrid(mesh, 200);
  return 0;
}
