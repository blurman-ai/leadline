#pragma once

#include <string>
#include <vector>

#include "export/viewer_data.h"

namespace leadline
{

// Write `window.<varName> = {...};` (valid JSON inside JS wrapper) for viewer.html. JS wrapper,
// not .json: browser blocks fetch from file://, but <script> loads directly. varName allows
// putting multiple datasets in one file (baseline + DDT for toggle); append=true appends at end
// (doesn't overwrite). Pure ViewerData serialization. Deterministic.
void writeViewerJs(const ViewerData &data, const std::string &path, const char *varName = "LEADLINE_VIEWER_DATA",
                   bool append = false);

// Golden isobaths on display mesh via production face-marching (contourLevel) — parity reference
// for JS slicing. For each level — segments of both surfaces (naive/geomorph) in world.
void writeSectionGolden(const Stage4Mesh &mesh, const ViewerData &data, const std::vector<double> &levels,
                        const std::string &path);

} // namespace leadline
