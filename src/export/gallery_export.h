#pragma once

#include <string>
#include <vector>

namespace leadline
{

// Gallery export (106): per chart — probe scene (source + TIN + classifier/uncertain) in
// outDir/gallery/<cell>.js (window.LEADLINE_GALLERY["<cell>"]) + golden vertical profile
// outDir/gallery/<cell>.section.txt; common outDir/manifest.js with list of collected charts. Charts that
// cannot be read or yield < minFaces faces are SKIPPED (logged to stdout). Deterministic (fixed order,
// world coordinates, originals exact). Returns count of actually exported charts.
int exportGallery(const std::vector<std::string> &chartPaths, const std::string &outDir, int minFaces = 50);

} // namespace leadline
