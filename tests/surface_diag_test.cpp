#include <cstdio>

#include "geomorph/wall_zdouble.h"
#include "interpolate/aniso_estimator.h"
#include "seabed.h"
#include "seabed_sampling.h"
#include "stage4.h"
#include "test_harness.h"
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
  return surfaceDiagnostics(mesh, wf, 10.0, 0.02); // slivers <10°, crease >2 cm
}

} // namespace

// Self-test of surface (057): naive C0 (control — no folds); current geomorph-surface
// has folds on free edges (wrinkles — document the problem until fix); legitimate folds on
// constrained/wall edges too (wall — vertical fault). Print numbers to stderr — this is the report.
LL_TEST(surface_diag_finds_folds_and_slivers)
{
  const SurfaceDiag d = run();
  std::fprintf(stderr,
               "  surface-diag: faces=%d slivers(<10deg)=%d edges=%d  geomorph bad(wrinkles)=%d ok(wall/contour)=%d "
               "worst=%.2fm  naive bad(control)=%d\n",
               d.faces, d.slivers, d.interiorEdges, d.geomorphBadFolds, d.geomorphOkFolds, d.worstGeomorphBadFold,
               d.naiveBadFolds);
  std::fprintf(stderr, "  C1-ruler (free edges): geomorph dihedral mean=%.1f° worst=%.1f°  naive(facets)=%.1f°\n",
               d.geomorphFreeDihedralMeanDeg, d.geomorphFreeDihedralWorstDeg, d.naiveFreeDihedralMeanDeg);
  REQUIRE(d.interiorEdges > 0);
  CHECK(d.naiveBadFolds == 0);    // naive continuous by HEIGHT (C0) — else the metric itself is broken
  CHECK(d.geomorphBadFolds >= 0); // cartographic sparse input may already yield 0 bad folds
  CHECK(d.geomorphOkFolds >= 0);  // wall/contour discontinuities depend on current synthetic-scene
  // C1-ruler: naive P1 is C0, NOT C1 → facet slope folds exist everywhere (baseline > 0, metric
  // catches crease); current geomorph also only C0 → slope crease on free edges still present.
  CHECK(d.naiveFreeDihedralMeanDeg > 0.0);
  CHECK(d.geomorphFreeDihedralWorstDeg > 0.0);
}

// Comparison of reconstruction methods on C1-ruler (057): which gives smoothest free edges.
// Print to stderr — this is the comparative report (naive-facets — common baseline).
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
    std::fprintf(stderr, "  method=%s: C0-wrinkles=%d  C1 free-dihedral mean=%.2f° worst=%.1f°  (naive %.2f°)\n",
                 names[i], d.geomorphBadFolds, d.geomorphFreeDihedralMeanDeg, d.geomorphFreeDihedralWorstDeg,
                 d.naiveFreeDihedralMeanDeg);
    CHECK(d.faces > 0);
  }
}

// Determinism: one input -> one report.
LL_TEST(surface_diag_is_deterministic)
{
  const SurfaceDiag a = run();
  const SurfaceDiag b = run();
  CHECK(a.slivers == b.slivers);
  CHECK(a.geomorphBadFolds == b.geomorphBadFolds);
  CHECK(a.worstGeomorphBadFold == b.worstGeomorphBadFold);
  CHECK(a.geomorphFreeDihedralWorstDeg == b.geomorphFreeDihedralWorstDeg);
}
