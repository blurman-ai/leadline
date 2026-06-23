// Гейт-данные банок/ям: CT-поверхность дна vs CT + купола банок (ближайший видимый соундинг). Сэмплит сетку и пишет
// "x_m y_m zct zbank" в stdout; в stderr — сводку подъёмов. Логика — C++; рисует plot_bank.py.
#include <array>
#include <cstdio>
#include <vector>

#include "geomorph/bank_pit.h"
#include "geomorph/wall_zdouble.h"
#include "interpolate/aniso_estimator.h"
#include "interpolate/sample.h"
#include "quantizer.h"
#include "seabed.h"
#include "stage4.h"
#include "truth_field.h"

using namespace leadline;

int main()
{
  const GridSpec spec{201, 201, 0.0, 0.0, 5.0, 5.0};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  Stage4Mesh mesh = buildStage4Mesh(truth);
  AnisoParams p;
  p.method = SurfaceMethod::CloughTocher;
  mesh.af = buildAnisoField(mesh.tin, mesh.dcel, p);
  const WallField wf = buildWallField(mesh.dcel, mesh.tin);
  const std::vector<BankLift> lifts = detectBankLifts(mesh.tin, mesh.dcel, mesh.chart);
  std::vector<int> liftOf(mesh.tin.ct.mesh.triangles.size(), -1);
  for (std::size_t i = 0; i < lifts.size(); ++i)
  {
    liftOf[static_cast<std::size_t>(lifts[i].face)] = static_cast<int>(i);
    std::fprintf(stderr, "  lift[%zu]: грань=%d %s уровень=%.2f target(shoal-bias)=%.2f amp=%.2fм\n", i, lifts[i].face,
                 lifts[i].isBank ? "БАНКА" : "яма", lifts[i].level, lifts[i].target,
                 lifts[i].target > lifts[i].level ? lifts[i].target - lifts[i].level
                                                  : lifts[i].level - lifts[i].target);
  }

  std::printf("# x_m y_m zct zbank\n");
  const int n = 240;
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
      const double zct = geomorphDepthAt(mesh, wf, f, q);
      const double zbank =
          liftOf[static_cast<std::size_t>(f)] >= 0
              ? bankDomeAt(mesh.tin, lifts[static_cast<std::size_t>(liftOf[static_cast<std::size_t>(f)])], q)
              : zct;
      std::printf("%.3f %.3f %.4f %.4f\n", xm, ym, zct, zbank);
    }
  }
  return 0;
}
