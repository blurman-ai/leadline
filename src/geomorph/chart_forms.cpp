#include "geomorph/chart_forms.h"

#include "dcel.h"
#include "geomorph/channel_axes_chart.h"
#include "tin_field.h"

namespace leadline
{

ChartForms classifyChart(const TinField &baseTin, const SparseChart &chart)
{
  ChartForms out;
  // First: its grid is the memory peak of a build (#241) and is released before anything else is held.
  out.axes = detectChartChannelAxes(baseTin, chart);
  IsobathPairParams params;
  params.channelsOnly = true;
  out.channels = findIsobathPairs(chart, params);
  const Dcel dcel = buildDcel(baseTin.ct);
  out.landforms = detectLandformObjects(baseTin, dcel, chart);
  out.lifts = detectBankLifts(baseTin, dcel, chart);
  return out;
}

} // namespace leadline
