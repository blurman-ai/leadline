#include <cmath>
#include <vector>

#include "chart.h"
#include "geomorph/contour_morph.h"
#include "geomorph/sounding_constraint.h"
#include "test_harness.h"

using namespace leadline;

namespace
{

SparseChart parallelChart()
{
  SparseChart c;
  c.scaleX = 1.0;
  c.scaleY = 1.0;
  Contour shallow;
  shallow.level = 50.0;
  Contour deep;
  deep.level = 200.0;
  for (int x = 0; x < 10000; x += 1000)
  {
    shallow.segments.push_back(Segment{Point{x, 0}, Point{x + 1000, 0}});
    deep.segments.push_back(Segment{Point{x, 500}, Point{x + 1000, 500}});
  }
  c.contours = {shallow, deep};
  return c;
}

MorphLine oneLine(const MorphResult &r) { return r.lines.empty() ? MorphLine{} : r.lines.front(); }

SoundingConstraintParams testParams()
{
  SoundingConstraintParams p;
  p.zStar = 100.0;
  p.smoothLambda = 0.0;
  p.sweeps = 2;
  return p;
}

double yAt(const MorphLine &line, double x)
{
  for (const auto &p : line.pts)
  {
    if (std::abs(p[0] - x) < 1e-9)
    {
      return p[1];
    }
  }
  return -1.0;
}

} // namespace

// The normalized strip coordinate is shallow-distance over shallow+deep distance. On parallel rungs
// y=200 of a 500 m strip is u=0.4, inside, and the deep direction points from the shallow to deep rung.
LL_TEST(sounding_constraint_strip_geometry_known_answer)
{
  const SparseChart c = parallelChart();
  const StripFrame frame = buildStripFrame(c, 50.0, 200.0);
  const StripGeometry g = stripGeometryAt(frame, {5.0, 200.0});
  REQUIRE(g.ok);
  CHECK(g.inside);
  CHECK(std::abs(g.u - 0.4) < 1e-12);
  CHECK(std::abs(g.deepDir[0]) < 1e-12);
  CHECK(std::abs(g.deepDir[1] - 1.0) < 1e-12);
  CHECK(stripGeometryAt(frame, {5.0, 600.0}).inside == false);
}

// A deep sounding (120 > z*) at u=0.2 forces the 100 m line shallow of it. The scalar constraint moves
// the local vertex to y=100 on parallel rungs; vertices without evidence keep the exact morph backbone.
LL_TEST(sounding_constraint_deep_sounding_moves_line_shallow)
{
  SparseChart c = parallelChart();
  c.soundings.push_back(Sounding{Point{5000, 100}, 120.0, SoundingRole::Cartographic});
  const MorphLine base = oneLine(buildMorphLines(c, 50.0, 200.0, 1.0 / 3.0, CorrMethod::Nearest));
  REQUIRE(base.pts.size() == 11);
  const StripFrame frame = buildStripFrame(c, 50.0, 200.0);
  const SoundingConstraintResult r = deformBySoundings({base}, c, frame, testParams());
  REQUIRE(r.lines.size() == 1);
  CHECK(std::abs(yAt(r.lines.front(), 5000.0) - 100.0) < 1e-6);
  CHECK(std::abs(yAt(r.lines.front(), 0.0) - yAt(base, 0.0)) < 1e-9);
  CHECK(r.stats.assigned == 1);
  CHECK(r.stats.residualViolations == 0);
}

// A shallow sounding (80 < z*) at u=0.6 is the opposite known answer: the line must pass on its deep
// side, so the local parallel-strip coordinate moves to y=300. A sounding inside the depth-epsilon
// band is intentionally evidence-free.
LL_TEST(sounding_constraint_shallow_sounding_moves_line_deep_and_band_ignores)
{
  SparseChart c = parallelChart();
  c.soundings.push_back(Sounding{Point{5000, 300}, 80.0, SoundingRole::Cartographic});
  c.soundings.push_back(Sounding{Point{7000, 0}, 100.5, SoundingRole::Cartographic});
  const MorphLine base = oneLine(buildMorphLines(c, 50.0, 200.0, 1.0 / 3.0, CorrMethod::Nearest));
  const StripFrame frame = buildStripFrame(c, 50.0, 200.0);
  const SoundingConstraintResult r = deformBySoundings({base}, c, frame, testParams());
  CHECK(std::abs(yAt(r.lines.front(), 5000.0) - 300.0) < 1e-6);
  CHECK(std::abs(yAt(r.lines.front(), 7000.0) - yAt(base, 7000.0)) < 1e-9);
  CHECK(r.stats.assigned == 1);
  CHECK(r.stats.ignoredBand == 1);
  CHECK(r.stats.residualViolations == 0);

  const SoundingConstraintResult again = deformBySoundings({base}, c, frame, testParams());
  CHECK(again.lines.front().pts == r.lines.front().pts);
}

// Fallback clipping keeps only the runs outside the backbone radius; it must not duplicate overlapping
// construction, and it must not bridge across the overlapping interval.
LL_TEST(sounding_constraint_fallback_keeps_only_absent_runs)
{
  MorphLine backbone;
  backbone.pts = {{0.0, 0.0}, {10.0, 0.0}};
  MorphLine fallback;
  fallback.pts = {{0.0, 0.2}, {4.0, 0.2}, {5.0, 5.0}, {7.0, 5.0}, {10.0, 5.0}};
  const std::vector<MorphLine> kept = fallbackAwayFromBackbone({fallback}, {backbone}, 1.0);
  REQUIRE(kept.size() == 1);
  REQUIRE(kept.front().pts.size() == 3);
  CHECK(std::abs(kept.front().pts.front()[0] - 5.0) < 1e-12);
  CHECK(std::abs(kept.front().pts.back()[0] - 10.0) < 1e-12);
}
