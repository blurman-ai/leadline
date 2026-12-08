#include "cli/display_mesh.h"

#include "interpolate/aniso_estimator.h"

namespace leadline::cli
{

// Display/export surface = Clough-Tocher (product choice: C1 + least-squares gradients + tension
// against ringing, see DECISIONS 2026-06-21). Default mesh (MlsC0) left for self-test 057.
Stage4Mesh buildDisplayMesh(const leadline::TruthField &truth, double targetScaleDenom)
{
  Stage4Mesh m = buildStage4Mesh(truth, targetScaleDenom); // contours simplified at source -> into naive/CDT
  leadline::AnisoParams p;
  p.method = leadline::SurfaceMethod::CloughTocher;
  m.af = leadline::buildAnisoField(m.tin, m.dcel, p);
  return m;
}

} // namespace leadline::cli
