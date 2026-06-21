#include <cstdio>

#include "geomorph/wall_zdouble.h"
#include "seabed.h"
#include "stage4.h"
#include "test_harness.h"
#include "truth_field.h"
#include "validate/surface_diag.h"

using namespace leadline;

namespace
{

SurfaceDiag run()
{
  const GridSpec spec{101, 101, 0.0, 0.0, 10.0, 10.0};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  const Stage4Mesh mesh = buildStage4Mesh(truth);
  const WallField wf = buildWallField(mesh.dcel, mesh.tin);
  return surfaceDiagnostics(mesh, wf, 10.0, 0.02); // иглы <10°, излом >2 см
}

} // namespace

// Само-тест поверхности (057): наив C0 (контроль — изломов нет); у текущей geomorph-поверхности
// изломы на свободных рёбрах ЕСТЬ (морщины — документируем проблему до фикса); законные изломы на
// constrained/wall рёбрах тоже есть (стена — vertical fault). Печать чисел в stderr — это и есть отчёт.
LL_TEST(surface_diag_finds_folds_and_slivers)
{
  const SurfaceDiag d = run();
  std::fprintf(stderr,
               "  surface-diag: faces=%d slivers(<10deg)=%d edges=%d  geomorph bad(морщины)=%d ok(стена/контур)=%d "
               "worst=%.2fm  naive bad(контроль)=%d\n",
               d.faces, d.slivers, d.interiorEdges, d.geomorphBadFolds, d.geomorphOkFolds, d.worstGeomorphBadFold,
               d.naiveBadFolds);
  REQUIRE(d.interiorEdges > 0);
  CHECK(d.naiveBadFolds == 0);   // наив непрерывен — иначе сломана сама метрика
  CHECK(d.geomorphBadFolds > 0); // морщины есть (станет регрессией, доказывающей фикс, когда упадёт к 0)
  CHECK(d.geomorphOkFolds > 0); // стена даёт законный разрыв на своём constrained-ребре
}

// Детерминизм: один вход -> один отчёт.
LL_TEST(surface_diag_is_deterministic)
{
  const SurfaceDiag a = run();
  const SurfaceDiag b = run();
  CHECK(a.slivers == b.slivers);
  CHECK(a.geomorphBadFolds == b.geomorphBadFolds);
  CHECK(a.worstGeomorphBadFold == b.worstGeomorphBadFold);
}
