#pragma once

// #243: deterministic RFC 7946 GeoJSON for product isobaths and #238 channel axes.
//
// Coordinates are WGS84 [lon, lat] when the chart carries GEOREF, otherwise chart-local metres with
// an explicit "coord_frame":"chart_local_m" member. Every feature is advisory product geometry.

#include <iosfwd>
#include <vector>

#include "contour_tin.h"
#include "geomorph/channel_axes.h"
#include "georef.h"
#include "params/provenance.h"

namespace leadline
{

class Quantizer;

// Isobath FeatureCollection. Each segment is one LineString feature carrying level, synthetic,
// mean/min confidence and advisory. Throws std::invalid_argument when a segment has no confidence:
// a missing value is never silently written as 1.
void writeIsobathGeoJson(std::ostream &out, const std::vector<IsoLevel> &isobaths, const Quantizer &quant,
                         const ChartGeoref &georef, const OutputProvenance &provenance);

// Channel-axis FeatureCollection: one LineString per axis with mean_width_m,
// supported_sections, total_sections and advisory.
void writeChannelAxesGeoJson(std::ostream &out, const std::vector<channels::ChannelAxis> &axes,
                             const ChartGeoref &georef, const OutputProvenance &provenance);

} // namespace leadline
