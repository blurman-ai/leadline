#include <cstdio>

#include "geomorph/wall_zdouble.h"
#include "interpolate/aniso_estimator.h"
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
  std::fprintf(stderr,
               "  C1-линейка (свободные рёбра): geomorph двугранный mean=%.1f° worst=%.1f°  наив(фасеты)=%.1f°\n",
               d.geomorphFreeDihedralMeanDeg, d.geomorphFreeDihedralWorstDeg, d.naiveFreeDihedralMeanDeg);
  REQUIRE(d.interiorEdges > 0);
  CHECK(d.naiveBadFolds == 0); // наив непрерывен по ВЫСОТЕ (C0) — иначе сломана сама метрика
  CHECK(d.geomorphBadFolds > 0); // C0-морщины есть (станет регрессией, доказывающей фикс, когда упадёт к 0)
  CHECK(d.geomorphOkFolds > 0); // стена даёт законный разрыв на своём constrained-ребре
  // C1-линейка: наив P1 — это C0, НЕ C1 → фасетные изломы наклона есть всюду (baseline > 0, метрика
  // ловит излом); текущая geomorph тоже лишь C0 → излом наклона на свободных рёбрах ещё есть.
  CHECK(d.naiveFreeDihedralMeanDeg > 0.0);
  CHECK(d.geomorphFreeDihedralWorstDeg > 0.0);
}

// Сравнение методов реконструкции на C1-линейке (057): какой даёт самые гладкие свободные рёбра.
// Печать в stderr — это и есть сравнительный отчёт (наив-фасеты — общий baseline).
LL_TEST(surface_method_comparison)
{
  const GridSpec spec{101, 101, 0.0, 0.0, 10.0, 10.0};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  Stage4Mesh mesh = buildStage4Mesh(truth);
  const WallField wf = buildWallField(mesh.dcel, mesh.tin);
  const SurfaceMethod methods[] = {SurfaceMethod::MlsC0, SurfaceMethod::TangentBlend, SurfaceMethod::CloughTocher};
  const char *names[] = {"MlsC0       ", "TangentBlend", "CloughTocher"};
  for (int i = 0; i < 3; ++i)
  {
    AnisoParams p;
    p.method = methods[i];
    mesh.af = buildAnisoField(mesh.tin, mesh.dcel, p);
    const SurfaceDiag d = surfaceDiagnostics(mesh, wf, 10.0, 0.02);
    std::fprintf(stderr, "  method=%s: C0-морщины=%d  C1 free-dihedral mean=%.2f° worst=%.1f°  (наив %.2f°)\n",
                 names[i], d.geomorphBadFolds, d.geomorphFreeDihedralMeanDeg, d.geomorphFreeDihedralWorstDeg,
                 d.naiveFreeDihedralMeanDeg);
    CHECK(d.faces > 0);
  }
}

// Детерминизм: один вход -> один отчёт.
LL_TEST(surface_diag_is_deterministic)
{
  const SurfaceDiag a = run();
  const SurfaceDiag b = run();
  CHECK(a.slivers == b.slivers);
  CHECK(a.geomorphBadFolds == b.geomorphBadFolds);
  CHECK(a.worstGeomorphBadFold == b.worstGeomorphBadFold);
  CHECK(a.geomorphFreeDihedralWorstDeg == b.geomorphFreeDihedralWorstDeg);
}
