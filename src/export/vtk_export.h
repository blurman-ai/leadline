#pragma once

#include <string>

#include "export/viewer_data.h"

namespace leadline
{

// Записать набор legacy-ASCII .vtk для ParaView в outdir: tin_surface.vtk (рефайнутая
// поверхность + скаляры z_naive/z_geomorph/confidence на одной сетке), tin_edges.vtk (рёбра
// CDT с edge_type), truth.vtk (held-out грид), sparse.vtk (контуры/соундинги/стены).
// Чистая сериализация ViewerData — без реконструкции. Детерминирована.
void writeVtkBundle(const ViewerData &data, const std::string &outdir);

} // namespace leadline
