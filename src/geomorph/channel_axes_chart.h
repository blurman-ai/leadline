#pragma once

// #238: channel axes of a chart from its base TIN (product entry of geomorph/channel_axes).

#include <iosfwd>
#include <vector>

#include "geomorph/channel_axes.h"

namespace leadline
{
struct TinField;
struct SparseChart;

// Samples the base TIN P1 depth onto an internal analysis grid (AGENTS.md rule 2 exception,
// DECISIONS 2026-12-21; the grid never becomes output), collects the chart's soundings and contour
// segments in world metres and runs the tiled source-evidence detector. The grid step is chosen from
// the chart extent: about 8 M cells, clamped to 15-60 m.
[[nodiscard]] std::vector<channels::ChannelAxis> detectChartChannelAxes(const TinField &baseTin,
                                                                        const SparseChart &chart);

// Text output: a header, then per axis "AXIS n" and n lines "x y width_m status" (world metres of the
// chart's META frame; status 0 supported, 1 weak, 2 absent, 3 insufficient).
void writeChannelAxes(std::ostream &out, const std::vector<channels::ChannelAxis> &axes);

} // namespace leadline
