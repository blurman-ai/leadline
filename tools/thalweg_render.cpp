// Гейт тальвегов/гребней: аналитическое дно (канал+банка+склон) + сеть линий traceNetwork поверх. Пишет в
// stdout фон-грид и полилинии (мировые координаты, флаг канал/гребень). Логика — C++; рисует plot_thalweg.py.
#include <cstdio>
#include <vector>

#include "geomorph/thalweg.h"
#include "quantizer.h"
#include "seabed.h"
#include "stage4.h"
#include "truth_field.h"

using namespace leadline;

int main()
{
  const GridSpec spec{201, 201, 0.0, 0.0, 5.0, 5.0};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  const Stage4Mesh mesh = buildStage4Mesh(truth);
  const std::vector<SurfacePath> net = traceNetwork(mesh.tin, mesh.dcel);

  std::printf("GRID %d %d\n", truth.nx(), truth.ny());
  for (int j = 0; j < truth.ny(); ++j)
  {
    for (int i = 0; i < truth.nx(); ++i)
    {
      std::printf("%.2f %.2f %.4f\n", truth.worldX(i), truth.worldY(j), truth.at(i, j));
    }
  }
  const std::vector<Point> &V = mesh.tin.ct.mesh.vertices;
  for (const SurfacePath &p : net)
  {
    std::printf("%c", p.isChannel ? 'C' : 'R');
    for (const int vid : p.vertices)
    {
      const Point &pt = V[static_cast<std::size_t>(vid)];
      std::printf(" %.2f %.2f", mesh.quant.toWorldX(pt.x), mesh.quant.toWorldY(pt.y));
    }
    std::printf("\n");
  }
  return 0;
}
