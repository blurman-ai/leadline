#pragma once

#include <string>
#include <vector>

#include "stage4_mesh.h"

namespace leadline
{

// Dump every TIN face of mesh as a world-coordinate triangle + caller-supplied label + supported
// flag to <dir>/faces.csv (dir must already exist -- see io_util.h makeDirs). labels/supported are
// parallel to mesh.tin.ct.mesh.triangles; the writer itself is decoupled from any one classifier so
// it serves both the #103 --mapdump map (tools/inspect_at.cpp) and the upscale-audit before/after
// dump -- single writer, no copy-paste (#110).
void writeFacesCsv(const std::string &dir, const Stage4Mesh &mesh, const std::vector<std::string> &labels,
                   const std::vector<bool> &supported);

} // namespace leadline
