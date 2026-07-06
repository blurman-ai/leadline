#include <cstddef>

#include "seabed.h"
#include "stage4.h"
#include "test_harness.h"
#include "truth_field.h"
#include "validate/upscale_audit.h"

using namespace leadline;

namespace
{
Stage4Mesh makeScene()
{
  const GridSpec spec{201, 201, 0.0, 0.0, 5.0, 5.0};
  return buildStage4Mesh(sampleSeabed(SeabedParams{}, spec));
}
} // namespace

// #103 observability contract: the refine step must SPEAK -- counters + snapshot diff wired to a
// real refine() run, not a throwaway. Invariants: zero bracket violations (structural, convex
// barycentric of a strictly-inside centroid), zero moved originals, createdVertices == inserted > 0,
// and every Steiner point stays inside the original mesh's bbox (locality box).
LL_TEST(upscale_audit_counters_and_diff_match)
{
  const Stage4Mesh mesh = makeScene();
  const UpscaleAuditReport report = runUpscaleAudit(mesh);

  REQUIRE(report.stats.inserted > 0); // fixture must actually insert something, else test is moot
  CHECK(report.stats.bracketViolations == 0);
  CHECK(report.diff.movedSourceVertices.empty());
  CHECK(report.diff.createdVertices.size() == static_cast<std::size_t>(report.stats.inserted));
  CHECK(report.steiner.size() == report.diff.createdVertices.size());
  CHECK(!report.diff.outsideLocality);
}

// Determinism: two independent runs on the same mesh -> identical counters and identical Steiner
// points (checked through the audit wrapper -- the same numbers the CLI/gate actually print).
LL_TEST(upscale_audit_deterministic)
{
  const Stage4Mesh mesh = makeScene();
  const UpscaleAuditReport a = runUpscaleAudit(mesh);
  const UpscaleAuditReport b = runUpscaleAudit(mesh);

  CHECK(a.stats.inserted == b.stats.inserted);
  CHECK(a.stats.rejected == b.stats.rejected);
  CHECK(a.stats.bracketViolations == b.stats.bracketViolations);
  REQUIRE(a.steiner.size() == b.steiner.size());
  for (std::size_t i = 0; i < a.steiner.size(); ++i)
  {
    CHECK(a.steiner[i].wx == b.steiner[i].wx);
    CHECK(a.steiner[i].wy == b.steiner[i].wy);
    CHECK(a.steiner[i].z == b.steiner[i].z);
  }
}
