#include <cstddef>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

#include "seabed.h"
#include "seabed_sampling.h"
#include "stage4.h"
#include "test_harness.h"
#include "test_scratch.h"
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

// The audit artifacts are the actual observability product: before/after face maps, section CSVs,
// Steiner coordinates, and the machine-readable summary must all be written consistently. The
// printed counters are the same report object, not a separately recomputed path.
LL_TEST(upscale_audit_artifacts_and_printout_are_written)
{
  const Stage4Mesh mesh = makeScene();
  const UpscaleAuditReport report = runUpscaleAudit(mesh);
  REQUIRE(report.stats.inserted > 0);

  const std::string dir = lltest::scratchDir("upscale_audit_artifacts");
  const bool sectionsIdentical = writeUpscaleAuditArtifacts(dir, mesh, report);
  for (const char *rel : {"before/faces.csv", "before/sections.csv", "after/faces.csv", "after/sections.csv",
                          "steiner.csv", "summary.txt"})
  {
    std::ifstream in(dir + "/" + rel);
    REQUIRE(in.good());
  }

  std::ifstream summaryIn(dir + "/summary.txt");
  std::stringstream summaryBuf;
  summaryBuf << summaryIn.rdbuf();
  const std::string summary = summaryBuf.str();
  CHECK(summary.find("inserted," + std::to_string(report.stats.inserted) + "\n") != std::string::npos);
  CHECK(summary.find("created_vertices," + std::to_string(report.diff.createdVertices.size()) + "\n") !=
        std::string::npos);
  CHECK(summary.find(std::string("sections_identical,") + (sectionsIdentical ? "1" : "0") + "\n") != std::string::npos);

  std::ifstream steinerIn(dir + "/steiner.csv");
  std::stringstream steinerBuf;
  steinerBuf << steinerIn.rdbuf();
  const std::string steinerCsv = steinerBuf.str();
  CHECK(steinerCsv.find("x,y,z\n") == 0);

  const std::string printPath = lltest::scratchPath("upscale_audit_print.txt");
  std::FILE *out = std::fopen(printPath.c_str(), "w");
  REQUIRE(out != nullptr);
  printUpscaleAuditReport(out, report);
  std::fclose(out);
  std::ifstream printIn(printPath);
  std::stringstream printBuf;
  printBuf << printIn.rdbuf();
  const std::string printed = printBuf.str();
  CHECK(printed.find("inserted=" + std::to_string(report.stats.inserted)) != std::string::npos);
  CHECK(printed.find("snapshot diff") != std::string::npos);
}
