#pragma once

#include <string>

#include "export/viewer_data.h"

namespace leadline
{

// Write set of legacy-ASCII .vtk for ParaView in outdir: tin_surface.vtk (refined
// surface + scalars z_naive/z_geomorph/confidence on single grid), tin_edges.vtk (CDT edges
// with edge_type), truth.vtk (held-out grid), sparse.vtk (contours/soundings/walls).
// Pure ViewerData serialization — without reconstruction. Deterministic.
void writeVtkBundle(const ViewerData &data, const std::string &outdir);

} // namespace leadline
