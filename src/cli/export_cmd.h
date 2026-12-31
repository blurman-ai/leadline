#pragma once

// #243: product CLI `leadline export`. Builds one product surface and writes deterministic GIS/3D
// artifacts: GeoJSON isobaths and channel axes, FlatGeobuf isobaths and a GLB surface. Zero external
// libraries (the writers live in src/export/).

#include <cstdint>
#include <string>

#include "chart.h"
#include "densify.h"

namespace leadline::cli
{

enum class ExportFormat : std::uint8_t
{
  All = 0,
  GeoJson = 1,
  Fgb = 2,
  Glb = 3,
  S101 = 4,
  S57 = 5
};

struct ExportOptions
{
  double interval = 1.0;
  double maxDepth = 50.0;
  ExportFormat format = ExportFormat::All;
  surface::SurfaceMethod method = surface::kDefaultSurfaceMethod;
};

// Writes <outPrefix>.isobaths.geojson, <outPrefix>.channels.geojson, <outPrefix>.isobaths.fgb and
// <outPrefix>.surface.glb for the requested formats. Returns 0 on success, non-zero on write error.
int runExport(const SparseChart &chart, const std::string &outPrefix, const ExportOptions &options);

} // namespace leadline::cli
