#include "cli/display_mesh.h"

#include "interpolate/aniso_estimator.h"
#include "stage4.h"

namespace leadline::cli
{

// Display/export estimator field = Clough-Tocher (C1 + least-squares gradients + tension against
// ringing, see DECISIONS 2026-06-21). Sampled onto display/export grids, it is not the registry-selected
// product TIN sliced by `leadline densify`; the default mesh (MlsC0) is left for self-test 057.
Stage4Mesh buildDisplayMesh(const leadline::TruthField &truth, double targetScaleDenom)
{
  Stage4Mesh m = buildStage4Mesh(truth, targetScaleDenom); // contours simplified at source -> into naive/CDT
  leadline::AnisoParams p;
  p.method = leadline::SurfaceMethod::CloughTocher;
  m.af = leadline::buildAnisoField(m.tin, m.dcel, p);
  return m;
}

} // namespace leadline::cli
