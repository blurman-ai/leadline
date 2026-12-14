#include <cstddef>

#include "cdt_input.h"
#include "debug/insert_probe_sink.h"
#include "interpolate/refine.h"
#include "seabed.h"
#include "seabed_sampling.h"
#include "stage4.h"
#include "test_harness.h"

using namespace leadline;

namespace
{
const GridSpec kSpec{81, 81, 0.0, 0.0, 10.0, 10.0};
RefineParams forceInsert()
{
  RefineParams p;
  p.maxMeanEdge = 1.0; // tiny threshold -> all non-planar faces candidates (guarantee insertions)
  return p;
}
} // namespace

// Hook (085/040): Steiner-point insertion separated from computation and goes through sink. ProbeInsertSink
// places node AND draws point in probe — EXACTLY inserted points, no more no less. Originals immutable.
LL_TEST(upscale_refine_hook_routes_inserted_to_probe)
{
  const TruthField truth = sampleSeabed(SeabedParams{}, kSpec);
  const Stage4Mesh mesh = buildStage4Mesh(truth);
  const CdtInput base = cdtInputFromChart(mesh.chart);

  SceneProbe sp;
  CdtInput work = base;
  {
    ProbeInsertSink sink(work, mesh.quant, sp, "upscale/refine", "#ff8a3d");
    (void)refine(mesh.tin, forceInsert(), sink); // flush points to probe — in sink destructor
  }
  const std::size_t inserted = work.nodes.size() - base.nodes.size();
  REQUIRE(inserted > 0); // fixture inserts something (else test is pointless)

  // originals unchanged (only append to tail)
  for (std::size_t i = 0; i < base.nodes.size(); ++i)
  {
    CHECK(work.nodes[i] == base.nodes[i]);
  }

  // probe received EXACTLY inserted points in one layer
  std::size_t probePts = 0;
  for (const Primitive &p : sp.scene().prims)
  {
    if (p.layer == "upscale/refine")
    {
      probePts += p.pts.size();
    }
  }
  CHECK(probePts == inserted);
}

// Back-compat overload refine(tin,in,params) inserts same count as hook-variant (same logic).
LL_TEST(upscale_refine_backcompat_matches_hook)
{
  const TruthField truth = sampleSeabed(SeabedParams{}, kSpec);
  const Stage4Mesh mesh = buildStage4Mesh(truth);
  const CdtInput base = cdtInputFromChart(mesh.chart);

  const RefineResult res = refine(mesh.tin, base, forceInsert());
  const std::size_t viaBackcompat = res.input.nodes.size() - base.nodes.size();

  CdtInput work = base;
  InputSink sink(work);
  (void)refine(mesh.tin, forceInsert(), sink);
  CHECK(work.nodes.size() - base.nodes.size() == viaBackcompat);
}
