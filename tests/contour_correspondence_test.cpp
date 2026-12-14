#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "dcel.h"
#include "geomorph/contour_correspondence.h"
#include "geomorph/contour_graph.h"
#include "seabed.h"
#include "seabed_sampling.h"
#include "stage4.h"
#include "test_harness.h"

using namespace leadline;

namespace
{

// Horizontal open line at depth `lv`, vertices at x = x0, x0+step, ... x1.
ContourLine hline(double lv, std::int64_t x0, std::int64_t x1, std::int64_t y, std::int64_t step)
{
  ContourLine l{lv, {}, false};
  for (std::int64_t x = x0; x <= x1; x += step)
  {
    l.pts.push_back(Point{x, y});
  }
  return l;
}

int validCount(const std::vector<Corr> &cs)
{
  int n = 0;
  for (const Corr &c : cs)
  {
    n += c.valid ? 1 : 0;
  }
  return n;
}

} // namespace

// Invariant 1: parallel straight contours → every method returns a PERPENDICULAR correspondence
// (the connecting vector is vertical: dx == 0), the known answer.
LL_TEST(corr_perpendicular_on_parallel_contours)
{
  const std::vector<ContourLine> src = {hline(10.0, 0, 1000, 0, 100)};
  const std::vector<ContourLine> tgt = {hline(20.0, 0, 1000, 500, 100)};
  for (CorrMethod m : {CorrMethod::Nearest, CorrMethod::NormalRay, CorrMethod::Mutual})
  {
    const std::vector<Corr> cs = correspondByLines(src, tgt, m);
    REQUIRE(validCount(cs) > 0);
    for (const Corr &c : cs)
    {
      if (!c.valid)
      {
        continue;
      }
      CHECK(std::fabs(c.to[0] - c.from[0]) < 1e-6); // perpendicular: no horizontal component
      CHECK(std::fabs(c.to[1] - c.from[1] - 500.0) < 1e-6);
    }
  }
}

// A normal ray with no target overhead MISSES → the correspondence is marked invalid, not
// fabricated (task 092 "do not fabricate at ambiguity/miss").
LL_TEST(corr_normal_ray_miss_is_marked_invalid)
{
  const std::vector<ContourLine> src = {hline(10.0, 0, 1000, 0, 100)};
  const std::vector<ContourLine> tgt = {hline(20.0, 3000, 4000, 500, 100)}; // offset, not overhead
  const std::vector<Corr> cs = correspondByLines(src, tgt, CorrMethod::NormalRay);
  REQUIRE(!cs.empty());
  bool sawInvalid = false;
  for (const Corr &c : cs)
  {
    sawInvalid = sawInvalid || !c.valid;
  }
  CHECK(sawInvalid); // vertical rays over x in [0,1000] cannot hit a target at x in [3000,4000]
}

// Invariant 3: mutual-nearest is symmetric — a pair (p,q) from source→target reappears as (q,p)
// from target→source (A→B and B→A coincide on the anchors).
LL_TEST(corr_mutual_is_symmetric)
{
  const std::vector<ContourLine> a = {hline(10.0, 0, 900, 0, 150)};
  const std::vector<ContourLine> b = {hline(20.0, 50, 950, 480, 150)};
  const std::vector<Corr> ab = correspondByLines(a, b, CorrMethod::Mutual);
  const std::vector<Corr> ba = correspondByLines(b, a, CorrMethod::Mutual);
  REQUIRE(!ab.empty());
  REQUIRE(ab.size() == ba.size());
  for (const Corr &p : ab)
  {
    bool mirrored = false;
    for (const Corr &q : ba)
    {
      mirrored = mirrored || (std::fabs(q.to[0] - p.from[0]) < 1e-9 && std::fabs(q.to[1] - p.from[1]) < 1e-9 &&
                              std::fabs(q.from[0] - p.to[0]) < 1e-9 && std::fabs(q.from[1] - p.to[1]) < 1e-9);
    }
    CHECK(mirrored);
  }
}

// Invariant 5 + real-data probe (промер): on the synthetic seabed, correspond a level to its ladder
// neighbour with all three methods — deterministic, and nearest always finds a partner.
LL_TEST(corr_on_seabed_deterministic_and_covered)
{
  const GridSpec spec{101, 101, 0.0, 0.0, 10.0, 10.0};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  const Stage4Mesh mesh = buildStage4Mesh(truth);
  const ContourGraph g = buildContourGraph(mesh.chart);
  REQUIRE(g.levels.size() >= 2);
  const double lo = g.levels[0], hi = g.levels[1];

  const std::vector<Corr> nearest = correspond(g, lo, hi, CorrMethod::Nearest);
  const std::vector<Corr> ray = correspond(g, lo, hi, CorrMethod::NormalRay);
  const std::vector<Corr> mutual = correspond(g, lo, hi, CorrMethod::Mutual);
  std::vector<double> len;
  for (const Corr &c : nearest)
  {
    len.push_back(std::hypot(c.to[0] - c.from[0], c.to[1] - c.from[1]) / mesh.quant.scaleX());
  }
  std::sort(len.begin(), len.end());
  std::fprintf(stderr,
               "  corr on seabed %.1f->%.1f: nearest=%d/%zu valid, ray=%d/%zu valid, mutual=%zu anchors, "
               "nearest median len=%.1f m\n",
               lo, hi, validCount(nearest), nearest.size(), validCount(ray), ray.size(), mutual.size(),
               len.empty() ? 0.0 : len[len.size() / 2]);
  CHECK(validCount(nearest) == static_cast<int>(nearest.size())); // nearest always matches
  CHECK(!nearest.empty());
  CHECK(correspond(g, lo, hi, CorrMethod::Nearest).size() == nearest.size()); // determinism

  CHECK(correspond(g, lo, 999.0, CorrMethod::Nearest).empty()); // non-adjacent level → nothing
}

// hLocal v2 known answer: two parallel isobaths 500 grid units apart -> every contour vertex gets
// bandwidth base = the strip spacing (exactly 500); a sounding node stays 0 (estimator fallback).
LL_TEST(corr_hlocal_equals_strip_spacing)
{
  SparseChart chart;
  chart.scaleX = 1000.0;
  Contour c10{10.0, {}};
  Contour c20{20.0, {}};
  for (std::int64_t x = 0; x < 1000; x += 100)
  {
    c10.segments.push_back(Segment{Point{x, 0}, Point{x + 100, 0}});
    c20.segments.push_back(Segment{Point{x, 500}, Point{x + 100, 500}});
  }
  chart.contours = {c10, c20};
  chart.soundings.push_back(Sounding{Point{500, 250}, 15.0, SoundingRole::Cartographic});
  const CdtInput in = cdtInputFromChart(chart);
  const Dcel dcel = buildDcel(delaunayConstrained(in.nodes, in.constraints));
  const std::vector<double> h = hLocalFromCorrespondence(chart, dcel);
  REQUIRE(h.size() == dcel.vertices.size());
  int contourNodes = 0;
  for (std::size_t v = 0; v < h.size(); ++v)
  {
    const bool onContour = dcel.vertices[v].y == 0 || dcel.vertices[v].y == 500;
    if (onContour)
    {
      ++contourNodes;
      CHECK(h[v] == 500.0); // the strip spacing, exact
    }
    else
    {
      CHECK(h[v] == 0.0); // sounding: no pin, estimator falls back to mean incident edge
    }
  }
  CHECK(contourNodes == 22); // 11 vertices per line
}
