#include <vector>

#include "test_harness.h"
#include "validate/kink_audit.h"

using namespace leadline;

namespace
{

constexpr double kGrid = 100.0; // fixture quad side, metres

// Two-face quad (0,0)-(100,0)-(100,100)-(0,100) split along the diagonal (0,0)-(100,100).
// depths: corner depths so both faces have non-zero, differing gradients.
TinField bendTin(double zDiagonal)
{
  Triangulation mesh;
  mesh.vertices = {Point{0, 0}, Point{100, 0}, Point{100, 100}, Point{0, 100}};
  mesh.triangles = {Triangle{0, 1, 2}, Triangle{0, 2, 3}};
  // plane 1: z = 0.10x + 0.05y -> depths 0, 10, 10+15, 5; diagonal corner lifted by zDiagonal
  return buildTinField(ConstrainedTriangulation{mesh, {}}, {0.0, 10.0, 15.0 + zDiagonal, 5.0 + 0.0 * zDiagonal});
}

// Chart carrying one stitched polyline with a 90 deg turn at the shared edge's midpoint (50,50),
// charted at `level` (also the audit's ladder).
SparseChart turnChart(double level)
{
  SparseChart chart;
  chart.scaleX = 1.0;
  chart.scaleY = 1.0;
  Contour c;
  c.level = level;
  // chained segments: (0,50) -> (50,50) -> (50,110) — 90 deg direction change at (50,50)
  c.segments.push_back(Segment{Point{0, 50}, Point{50, 50}});
  c.segments.push_back(Segment{Point{50, 50}, Point{50, 110}});
  chart.contours.push_back(c);
  return chart;
}

} // namespace

LL_TEST(kink_audit_plane_is_zero)
{
  // Perfect plane: both faces share one gradient -> no kink tension anywhere.
  Triangulation mesh;
  mesh.vertices = {Point{0, 0}, Point{100, 0}, Point{100, 100}, Point{0, 100}};
  mesh.triangles = {Triangle{0, 1, 2}, Triangle{0, 2, 3}};
  const TinField tin = buildTinField(ConstrainedTriangulation{mesh, {}}, {0.0, 10.0, 15.0, 5.0});
  const SparseChart chart = turnChart(7.0);
  const KinkAuditResult res = kinkAudit(tin, Quantizer(1.0, 0.0, 0.0), chart, KinkAuditParams{});
  // parallel gradients give phi == 0 up to floating rounding of the two gradient expressions
  CHECK(res.energy < 1e-12);
}

LL_TEST(kink_audit_bend_has_energy_and_turn)
{
  // Lift the diagonal corner: the two face gradients turn; the shared edge spans depths
  // 0 -> 15+z, so the ladder levels 5/10/20 of the chart all cross it.
  const TinField tin = bendTin(25.0);
  SparseChart chart = turnChart(7.0);
  Contour extra;
  extra.level = 20.0;
  extra.segments.push_back(Segment{Point{0, 60}, Point{40, 60}});
  chart.contours.push_back(extra);
  const KinkAuditResult res = kinkAudit(tin, Quantizer(1.0, 0.0, 0.0), chart, KinkAuditParams{});
  REQUIRE(res.kinked == 1); // exactly the diagonal carries tension (outer edges are boundary)
  CHECK(res.energy > 0.0);
  REQUIRE(res.worst.size() == 1);
  CHECK(res.worst[0].phiDeg > 20.0); // real plan turn, not numeric noise
  CHECK(res.maxTau == res.worst[0].tau);
}

LL_TEST(kink_audit_allowance_exempts_source_turns)
{
  // The same bend, but the chart itself turns 90 deg at the edge midpoint: with the allowance on,
  // the tension must vanish (the reconstruction may bend where the source bends).
  const TinField tin = bendTin(25.0);
  const SparseChart chart = turnChart(7.0);
  KinkAuditParams p;
  p.allowA = 1.0;
  const KinkAuditResult exempt = kinkAudit(tin, Quantizer(1.0, 0.0, 0.0), chart, p);
  CHECK(exempt.energy == 0.0);
  CHECK(exempt.kinked == 0);
  const KinkAuditResult raw = kinkAudit(tin, Quantizer(1.0, 0.0, 0.0), chart, KinkAuditParams{});
  CHECK(raw.energy > 0.0);
}

LL_TEST(kink_audit_half_open_crossing_span)
{
  // Edge depths 0 -> 40 (bendTin(25) diagonal spans 0..40): the level-7 card counts the crossing;
  // a level AT the deep endpoint must NOT (half-open span), and u45m needs a mid-edge crossing.
  const TinField tin = bendTin(25.0);
  SparseChart chart = turnChart(7.0);
  Contour deep;
  deep.level = 40.0;
  deep.segments.push_back(Segment{Point{0, 10}, Point{10, 10}});
  chart.contours.push_back(deep);
  const KinkAuditResult res = kinkAudit(tin, Quantizer(1.0, 0.0, 0.0), chart, KinkAuditParams{});
  REQUIRE(res.cards.size() == 2);
  CHECK(res.cards[0].level == 7.0);
  CHECK(res.cards[0].crossed == 1);
  CHECK(res.cards[1].level == 40.0);
  CHECK(res.cards[1].crossed == 0); // level == zhi: the isobath never crosses the edge
}

LL_TEST(kink_audit_deterministic)
{
  const TinField tin = bendTin(25.0);
  const SparseChart chart = turnChart(7.0);
  KinkAuditParams p;
  p.allowA = 0.5;
  const KinkAuditResult a = kinkAudit(tin, Quantizer(1.0, 0.0, 0.0), chart, p);
  const KinkAuditResult b = kinkAudit(tin, Quantizer(1.0, 0.0, 0.0), chart, p);
  CHECK(a.energy == b.energy);
  CHECK(a.kinked == b.kinked);
  REQUIRE(a.cards.size() == b.cards.size());
  for (std::size_t i = 0; i < a.cards.size(); ++i)
  {
    CHECK(a.cards[i].crossed == b.cards[i].crossed);
    CHECK(a.cards[i].u45m == b.cards[i].u45m);
    CHECK(a.cards[i].meanTurnDeg == b.cards[i].meanTurnDeg);
  }
}
