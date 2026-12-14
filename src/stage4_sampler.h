#pragma once

#include "point.h"
#include "stage4_mesh.h"

namespace leadline
{

struct WallField;

// Stage-4 geomorph depth at face in point q: for faces incident to wall, maintains depth to wall
// (vertical fault, 054 — sharp discontinuity is physical, seam = wall itself), else anisotropic estimate.
// Single sampler for grid export (CLI stage4) and viewer — displayed and measured surfaces match.
// wf = buildWallField(mesh.dcel, mesh.tin) (build once).
[[nodiscard]] double geomorphDepthAt(const Stage4Mesh &mesh, const WallField &wf, int face, Point q);

} // namespace leadline
