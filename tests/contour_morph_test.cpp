#include <cmath>
#include <vector>

#include "chart.h"
#include "geomorph/contour_morph.h"
#include "test_harness.h"
#include "validate/strip_bench.h"

using namespace leadline;

namespace
{

SparseChart parallelChart(bool gap = false)
{
  SparseChart c;
  c.scaleX = 1.0;
  c.scaleY = 1.0;
  Contour shallow;
  shallow.level = 50.0;
  Contour deep;
  deep.level = 200.0;
  for (int x = 0; x <= 10000; x += 1000)
  {
    shallow.segments.push_back(Segment{Point{x, 0}, Point{x + 1000, 0}});
    if (!gap || (x >= 3000 && x < 7000))
    {
      deep.segments.push_back(Segment{Point{x, 500}, Point{x + 1000, 500}});
    }
  }
  shallow.segments.pop_back();
  deep.segments.pop_back();
  c.contours = {shallow, deep};
  return c;
}

double meanY(const MorphLine &line)
{
  double sum = 0.0;
  for (const auto &p : line.pts)
  {
    sum += p[1];
  }
  return sum / static_cast<double>(line.pts.size());
}

} // namespace

// Christiansen-Sederberg nearest-point correspondence: on parallel rungs the t=1/3 morph is the
// exact parallel hidden-line answer, 500/3 m above the shallow rung.
LL_TEST(contour_morph_parallel_known_answer_all_methods)
{
  const SparseChart c = parallelChart();
  const double want = 500.0 / 3.0;
  for (const CorrMethod method : {CorrMethod::Nearest, CorrMethod::NormalRay, CorrMethod::Mutual})
  {
    const MorphResult r = buildMorphLines(c, 50.0, 200.0, 1.0 / 3.0, method);
    REQUIRE(!r.lines.empty());
    CHECK(std::abs(meanY(r.lines.front()) - want) < 1e-6);
    CHECK(r.stats.dropped == 0);
    CHECK(r.stats.branchBreaks == 0);
    const MorphResult again = buildMorphLines(c, 50.0, 200.0, 1.0 / 3.0, method);
    CHECK(r.lines.front().pts == again.lines.front().pts);
  }
}

// Partial correspondence stays partial: unsupported source tails are dropped instead of extended.
LL_TEST(contour_morph_drops_unsupported_open_tails)
{
  const SparseChart c = parallelChart(true);
  const MorphResult r = buildMorphLines(c, 50.0, 200.0, 1.0 / 3.0, CorrMethod::NormalRay);
  REQUIRE(!r.lines.empty());
  double minX = 1e100;
  double maxX = -1e100;
  for (const MorphLine &line : r.lines)
  {
    for (const auto &p : line.pts)
    {
      minX = std::min(minX, p[0]);
      maxX = std::max(maxX, p[0]);
    }
  }
  CHECK(minX >= 2999.0);
  CHECK(maxX <= 7001.0);
  CHECK(r.stats.dropped > 0);
}

// Sounding fusion on parallel rungs: a shallower-than-z* sounding inside the strip forces the line
// onto its deep side. The strip-linear depth estimate places z* at 266 2/3 m here, beyond the minimum
// 20 m clearance; consistent dense evidence migrates the whole reach there instead of oscillating.
LL_TEST(contour_morph_fusion_migrates_deep_of_shallow_soundings)
{
  SparseChart c = parallelChart();
  for (int x = 0; x <= 10000; x += 1000)
  {
    c.soundings.push_back(Sounding{Point{x, 200}, 80.0, SoundingRole::Cartographic});
  }
  const MorphResult backbone = buildMorphLines(c, 50.0, 200.0, 1.0 / 3.0, CorrMethod::Nearest);
  SoundingFusionParams params;
  params.shallowLevel = 50.0;
  params.deepLevel = 200.0;
  params.targetLevel = 100.0;
  params.influenceM = 1000.0;
  params.clearanceM = 20.0;
  const FusedMorphResult fused = fuseMorphWithSoundings(c, backbone, params);
  REQUIRE(!fused.morph.lines.empty());
  CHECK(fused.fusion.insideSoundings == 11);
  CHECK(fused.fusion.shallowEvidence == 11);
  CHECK(fused.fusion.deepEvidence == 0);
  CHECK(fused.fusion.shiftedVertices == static_cast<int>(fused.morph.lines.front().pts.size()));
  for (const auto &p : fused.morph.lines.front().pts)
  {
    CHECK(std::abs(p[1] - 266.6666666667) < 1e-6);
  }
  CHECK(fused.fusion.violationsBefore == 11);
  CHECK(fused.fusion.violationsAfter == 0);

  const FusedMorphResult again = fuseMorphWithSoundings(c, backbone, params);
  CHECK(again.morph.lines.front().pts == fused.morph.lines.front().pts);
  CHECK(again.fusion.violationsAfter == fused.fusion.violationsAfter);
}

// Opposite side rule: a deeper-than-z* sounding forces the line onto its shallow side. Here the
// strip-linear depth estimate places z* at 53 1/3 m, so fusion moves beyond the minimum clearance.
LL_TEST(contour_morph_fusion_moves_shallow_of_deep_soundings)
{
  SparseChart c = parallelChart();
  for (int x = 0; x <= 10000; x += 1000)
  {
    c.soundings.push_back(Sounding{Point{x, 120}, 120.0, SoundingRole::Cartographic});
  }
  const MorphResult backbone = buildMorphLines(c, 50.0, 200.0, 1.0 / 3.0, CorrMethod::Nearest);
  SoundingFusionParams params;
  params.shallowLevel = 50.0;
  params.deepLevel = 200.0;
  params.targetLevel = 100.0;
  params.influenceM = 1000.0;
  params.clearanceM = 20.0;
  const FusedMorphResult fused = fuseMorphWithSoundings(c, backbone, params);
  REQUIRE(!fused.morph.lines.empty());
  CHECK(fused.fusion.insideSoundings == 11);
  CHECK(fused.fusion.shallowEvidence == 0);
  CHECK(fused.fusion.deepEvidence == 11);
  for (const auto &p : fused.morph.lines.front().pts)
  {
    CHECK(std::abs(p[1] - 53.3333333333) < 1e-6);
  }
  CHECK(fused.fusion.violationsBefore == 11);
  CHECK(fused.fusion.violationsAfter == 0);
}

// Synthetic curvy valley (#145 fixture): construction is deterministic and reports honest partial
// support rather than assuming one-component complete coverage.
LL_TEST(contour_morph_curvy_scene_deterministic)
{
  const CurvyScene scene = buildCurvyScene();
  const MorphResult a = buildMorphLines(scene.chart, 5.0, 15.0, 0.5, CorrMethod::Nearest);
  const MorphResult b = buildMorphLines(scene.chart, 5.0, 15.0, 0.5, CorrMethod::Nearest);
  REQUIRE(!a.lines.empty());
  CHECK(a.lines.size() == b.lines.size());
  CHECK(a.stats.sourceVertices == b.stats.sourceVertices);
  CHECK(a.stats.anchored == b.stats.anchored);
  CHECK(a.stats.interpolated == b.stats.interpolated);
  CHECK(a.stats.dropped == b.stats.dropped);
  CHECK(a.stats.lengthM == b.stats.lengthM);
  CHECK(a.stats.lengthM > 0.0);
}
