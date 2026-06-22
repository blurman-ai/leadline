// Гейт-данные поля доверия (§0.5, 031): геоморф-поверхность Стадии-4 на аналитическом дне, в каждом
// узле сетки — (x,y,depth,confidence). Доверие высоко у исходных узлов чарта (соундинги/контуры),
// низко в середине больших пустых граней (далеко от данных). Сэмплит ту же поверхность, что
// измеряется (geomorphDepthAt), confidence — confidenceAt по той же point-location. Логика — C++;
// прозрачность/штриховку по confidence рисует plot_confidence.py.
#include <cstdio>

#include "geomorph/confidence.h"
#include "interpolate/sample.h"
#include "quantizer.h"
#include "seabed.h"
#include "stage4.h"
#include "truth_field.h"

using namespace leadline;

namespace
{

// Регулярная выборка n×n узлов по домену 1000×1000 м: глубина Стадии-4 и доверие в той же
// point-located грани. f<0 (вне TIN) -> nan-заглушка для плоттера.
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
  std::fprintf(stderr, "  аналитика: вершин=%zu граней=%zu dRef=%.1fм (средняя длина ребра)\n",
               mesh.tin.ct.mesh.vertices.size(), mesh.tin.ct.mesh.triangles.size(), dRef / mesh.quant.scale());

  std::printf("# x_m y_m depth confidence\n");
  sampleConfidenceGrid(mesh, wf, dRef, 240);
  return 0;
}
