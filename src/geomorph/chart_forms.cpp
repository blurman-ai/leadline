#include "geomorph/chart_forms.h"

#include "dcel.h"
#include "depare_contour.h"
#include "geomorph/channel_axes_chart.h"
#include "tin_field.h"

namespace leadline
{

ChartForms classifyChart(const TinField &baseTin, const SparseChart &chart)
{
  const SparseChart model = withRestoredIsobaths(chart);
  ChartForms out;
  // First: its grid is the memory peak of a build (#241) and is released before anything else is held.
  out.axes = detectChartChannelAxes(baseTin, model);
  IsobathPairParams params;
  params.channelsOnly = true;
  out.channels = findIsobathPairs(model, params);
  const Dcel dcel = buildDcel(baseTin.ct);
  out.landforms = detectLandformObjects(baseTin, dcel, model);
  out.lifts = detectBankLifts(baseTin, dcel, model);
  return out;
}

} // namespace leadline
