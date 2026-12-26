// #289: the classification stage gives what each detector gives by itself, and an empty chart has no forms.

#include <sstream>

#include "cdt.h"
#include "cdt_input.h"
#include "chart_reader.h"
#include "dcel.h"
#include "densify.h"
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
}

// A flat triangle on the 5 m isobath with deeper water beside it and a sounding of 3 m on it: one bank to lift.
LL_TEST(chart_forms_carry_the_lifts)
{
  Triangulation t;
  t.vertices = {{0, 0}, {1000, 0}, {500, 1000}, {500, -1000}};
  t.triangles = {{0, 1, 2}, {1, 0, 3}};
  const TinField base = buildTinField(ConstrainedTriangulation{std::move(t), {}}, {5.0, 5.0, 5.0, 7.0});
  SparseChart chart;
  chart.contours = {Contour{5.0, {}}};
  chart.soundings = {Sounding{Point{500, 300}, 3.0}};
  const std::vector<BankLift> own = detectBankLifts(base, buildDcel(base.ct), chart);
  const std::vector<BankLift> lifts = classifyChart(base, chart).lifts;
  REQUIRE(own.size() == 1);
  REQUIRE(lifts.size() == 1);
  CHECK(lifts[0].face == own[0].face && lifts[0].isBank == own[0].isBank);
  CHECK(lifts[0].level == 5.0 && own[0].level == 5.0);
  CHECK(lifts[0].target == 3.0 && own[0].target == 3.0);
}

LL_TEST(chart_forms_stay_with_every_surface_that_used_them)
{
  const SparseChart chart = readChart(LEADLINE_FIXTURES_DIR "/real/enc_us5ny1cm_sub.chart");
  const auto formsOf = [&chart](surface::SurfaceMethod method)
  { return buildSurface(chart, method, SurfaceParams{}).forms; };
  const ChartForms product = formsOf(surface::SurfaceMethod::Tension);
  CHECK(!product.axes.empty() && !product.landforms.objects.empty());
  for (const surface::SurfaceMethod method : {surface::SurfaceMethod::Canonical, surface::SurfaceMethod::CloughTocher})
  {
    const ChartForms forms = formsOf(method);
    CHECK(forms.axes.size() == product.axes.size());
    CHECK(forms.channels.size() == product.channels.size());
    CHECK(forms.landforms.objects.size() == product.landforms.objects.size());
    CHECK(forms.lifts.size() == product.lifts.size());
  }
}

namespace
{

void checkNoForms(const SparseChart &chart)
{
  using surface::SurfaceMethod;
  for (const SurfaceMethod method : {SurfaceMethod::Tension, SurfaceMethod::Canonical, SurfaceMethod::CloughTocher})
  {
    const SurfaceBuild built = buildSurface(chart, method, SurfaceParams{});
    CHECK(built.tin.ct.mesh.triangles.empty());
    CHECK(built.forms.axes.empty() && built.forms.channels.empty());
    CHECK(built.forms.landforms.objects.empty() && built.forms.lifts.empty());
  }
}

} // namespace

LL_TEST(chart_forms_of_a_chart_without_data) { checkNoForms(SparseChart{}); }

LL_TEST(chart_forms_of_two_soundings_without_an_isobath)
{
  SparseChart chart;
  chart.soundings = {Sounding{Point{200, 200}, 5.0}, Sounding{Point{800, 800}, 15.0}};
  checkNoForms(chart);
}
