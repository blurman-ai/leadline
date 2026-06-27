#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "geomorph/confidence.h"
#include "point.h"
#include "test_harness.h"
#include "tin_field.h"

using leadline::buildTinField;
using leadline::CdtInput;
using leadline::cdtInputFromChart;
using leadline::confidenceAt;
using leadline::ConstrainedTriangulation;
using leadline::delaunayConstrained;
using leadline::Point;
using leadline::referenceScale;
using leadline::Sounding;
using leadline::SparseChart;
using leadline::TinField;

namespace
{

TinField triTin()
{
  SparseChart c;
  c.soundings = {Sounding{Point{0, 0}, 10.0}, Sounding{Point{1000, 0}, 20.0}, Sounding{Point{500, 800}, 15.0}};
  CdtInput in = cdtInputFromChart(c);
  const ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
  return buildTinField(ct, in.depth);
}

} // namespace

// At vertex (d=0) confidence = 1; far from nodes at center — noticeably lower; always in (0,1].
LL_TEST(confidence_high_at_node_low_in_gap)
{
  const TinField tin = triTin();
  const double dRef = referenceScale(tin);
  CHECK(confidenceAt(tin, 0, Point{0, 0}, dRef) == 1.0); // at vertex
  const double centre = confidenceAt(tin, 0, Point{500, 267}, dRef);
  CHECK(centre > 0.0 && centre < 1.0);                       // in gap
  CHECK(centre < confidenceAt(tin, 0, Point{20, 16}, dRef)); // near vertex confidence higher
}

// Monotonicity: farther from nearest node → lower confidence; determinism.
LL_TEST(confidence_monotone_and_deterministic)
{
  const TinField tin = triTin();
  const double dRef = referenceScale(tin);
  CHECK(confidenceAt(tin, 0, Point{100, 50}, dRef) > confidenceAt(tin, 0, Point{300, 200}, dRef));
  CHECK(confidenceAt(tin, 0, Point{300, 200}, dRef) == confidenceAt(tin, 0, Point{300, 200}, dRef));
}
