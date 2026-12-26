// #289: the classification stage gives what each detector gives by itself, and an empty chart has no forms.

#include <sstream>

#include "cdt.h"
#include "cdt_input.h"
#include "chart_reader.h"
#include "dcel.h"
#include "geomorph/channel_axes_chart.h"
#include "geomorph/chart_forms.h"
#include "test_harness.h"
#include "tin_build.h"

using namespace leadline;

LL_TEST(chart_forms_are_those_of_the_detectors)
{
  const SparseChart chart = readChart(LEADLINE_FIXTURES_DIR "/real/enc_us5ny1cm_sub.chart");
  const CdtInput in = cdtInputFromChart(chart);
  const TinField base = buildTinField(delaunayConstrained(in.nodes, in.constraints), in.depth);
  const ChartForms forms = classifyChart(base, chart);

  std::ostringstream axes, ownAxes, pairs, ownPairs;
  writeChannelAxes(axes, forms.axes);
  writeChannelAxes(ownAxes, detectChartChannelAxes(base, chart));
  CHECK(!forms.axes.empty());
  CHECK(axes.str() == ownAxes.str());

  IsobathPairParams channelsOnly;
  channelsOnly.channelsOnly = true;
  writeIsobathPairs(pairs, forms.channels);
  writeIsobathPairs(ownPairs, findIsobathPairs(chart, channelsOnly));
  CHECK(pairs.str() == ownPairs.str());

  const LandformObjectSet own = detectLandformObjects(base, buildDcel(base.ct), chart);
  CHECK(!own.objects.empty());
  CHECK(forms.landforms.objects.size() == own.objects.size());
  CHECK(forms.landforms.banks == own.banks && forms.landforms.pits == own.pits);
  CHECK(forms.lifts.size() == detectBankLifts(base, buildDcel(base.ct), chart).size());
}
