// #241: product end-to-end contract on the default surface method. The run must preserve every
// original chart node exactly, keep the hard isobath invariants at zero, emit only labelled ISO2
// geometry with confidence in (0, 1], emit well-formed channel axes and be byte-deterministic.

#include <cmath>
#include <cstddef>
#include <sstream>
#include <string>

#include "cdt_input.h"
#include "chart_reader.h"
#include "densify.h"
#include "geomorph/channel_axes_chart.h"
#include "params/param_schema.h"
#include "seabed.h"
#include "seabed_sampling.h"
#include "stage4.h"
#include "stage4_mesh.h"
#include "test_harness.h"
#include "validate/isobath_invariants.h"

namespace
{

using leadline::SurfaceBuild;

SurfaceBuild buildProduct(const leadline::SparseChart &chart)
{
  return leadline::buildSurface(chart, leadline::surface::kDefaultSurfaceMethod, leadline::SurfaceParams{});
}

std::string isoBytes(const SurfaceBuild &surface, const leadline::SparseChart &chart)
{
  const leadline::OutputProvenance provenance =
      leadline::params::makeOutputProvenance(leadline::surface::kDefaultSurfaceMethod, leadline::SurfaceParams{});
  std::ostringstream out;
  leadline::writeIsoV2(out, surface.isobaths, chart, &provenance);
  return out.str();
}

std::string channelBytes(const SurfaceBuild &surface)
{
  std::ostringstream out;
  leadline::writeChannelAxes(out, surface.channelAxes);
  return out.str();
}

void checkOriginals(const SurfaceBuild &surface, const leadline::SparseChart &chart)
{
  const leadline::CdtInput originals = leadline::cdtInputFromChart(chart);
  REQUIRE(surface.originalNodeCount == static_cast<int>(originals.nodes.size()));
  for (int i = 0; i < surface.originalNodeCount; ++i)
  {
    const std::size_t k = static_cast<std::size_t>(i);
    CHECK(surface.input.nodes[k] == originals.nodes[k]);
    CHECK(surface.input.depth[k] == originals.depth[k]);
  }
}

void checkIso2Confidence(const SurfaceBuild &surface)
{
  CHECK(!surface.isobaths.empty());
  for (const leadline::IsoLevel &level : surface.isobaths)
    for (const leadline::IsoSeg &seg : level.segs)
    {
      CHECK(seg.hasConfidence);
      CHECK(std::isfinite(seg.meanConfidence) && seg.meanConfidence > 0.0 && seg.meanConfidence <= 1.0);
      CHECK(std::isfinite(seg.minConfidence) && seg.minConfidence > 0.0 && seg.minConfidence <= 1.0);
      CHECK(seg.minConfidence <= seg.meanConfidence);
    }
}

void checkChannelAxes(const SurfaceBuild &surface)
{
  for (const leadline::channels::ChannelAxis &axis : surface.channelAxes)
  {
    REQUIRE(axis.points.size() == axis.widthM.size());
    REQUIRE(axis.points.size() == axis.evidence.size());
    for (std::size_t k = 0; k < axis.points.size(); ++k)
    {
      CHECK(std::isfinite(axis.points[k][0]) && std::isfinite(axis.points[k][1]));
      CHECK(std::isfinite(axis.widthM[k]) && axis.widthM[k] > 0.0);
      const int status = static_cast<int>(axis.evidence[k].status);
      CHECK(status >= 0 && status <= 3);
    }
  }
}

void checkProductRun(const leadline::SparseChart &chart)
{
  const SurfaceBuild first = buildProduct(chart);
  const SurfaceBuild second = buildProduct(chart);

  checkOriginals(first, chart);
  const leadline::IsobathInvariantStats inv =
      leadline::checkIsobathInvariants(first.tin, chart, first.isobaths, first.landMask);
  CHECK(inv.danglingInteriorEnds == 0);
  CHECK(inv.isobathOnLand == 0);
  checkIso2Confidence(first);
  checkChannelAxes(first);

  const std::string iso = isoBytes(first, chart);
  CHECK(iso.rfind("ISO2 ", 0) == 0);
  CHECK(iso.find(std::string("META method=") +
                 leadline::surfaceMethodInfo(leadline::surface::kDefaultSurfaceMethod).name + " ") !=
        std::string::npos);
  CHECK(iso == isoBytes(second, chart));
  CHECK(channelBytes(first) == channelBytes(second));
}

} // namespace

LL_TEST(product_e2e_analytic_seabed)
{
  const leadline::GridSpec spec{201, 201, 0.0, 0.0, 5.0, 5.0};
  const leadline::TruthField truth = leadline::sampleSeabed(leadline::SeabedParams{}, spec);
  const leadline::Stage4Mesh mesh = leadline::buildStage4Mesh(truth, 3125.0);
  checkProductRun(mesh.chart);
}

LL_TEST(product_e2e_real_enc_fixture)
{
  const leadline::SparseChart chart =
      leadline::readChart(std::string(LEADLINE_FIXTURES_DIR) + "/real/enc_us5ny1cm_sub.chart");
  checkProductRun(chart);
}
