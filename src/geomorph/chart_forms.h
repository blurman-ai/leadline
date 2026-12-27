#pragma once

// #289, rule S7 of docs/SURFACE_RULES.md: classification is a stage of its own, between the triangulation of the chart
// and the surface. It alone calls the detectors; whoever needs a form takes it from here.

#include <vector>

#include "geomorph/bank_pit.h"
#include "geomorph/channel_axes.h"
#include "geomorph/isobath_channels.h"
#include "geomorph/landform_objects.h"

namespace leadline
{

struct SparseChart;
struct TinField;

// The forms of one chart. Channels are found by two detectors that do not agree everywhere; both answers are kept.
struct ChartForms
{
  std::vector<channels::ChannelAxis> axes; // #238 from depths on the analysis grid: exports and reports
  std::vector<IsobathPair> channels;       // #255 from the lines of the chart: beds and thalwegs
  LandformObjectSet landforms;             // #251 banks and pits; nobody reads them yet
  std::vector<BankLift> lifts;             // soft guidance of the opt-in bank and thalweg weights
};

// `baseTin` is the triangulation of the chart as charted. Deterministic; writes no depth, vertex or isobath.
[[nodiscard]] ChartForms classifyChart(const TinField &baseTin, const SparseChart &chart);

} // namespace leadline
