#include <cmath>
#include <cstdio>
#include <utility>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "chart_reader.h"
#include "dcel.h"
#include "geomorph/landform_objects.h"
#include "test_harness.h"
#include "tin_build.h"

using namespace leadline;

namespace
{

struct Scene
{
  TinField tin;
  Dcel dcel;
  SparseChart chart;
};

Scene sceneFromChart(const SparseChart &chart)
{
  Scene s;
  s.chart = chart;
  const CdtInput in = cdtInputFromChart(chart);
  s.tin = buildTinField(delaunayConstrained(in.nodes, in.constraints), in.depth);
  s.dcel = buildDcel(s.tin.ct);
  return s;
}

Scene sceneFromMesh(Triangulation t, std::vector<double> depth, std::vector<ConstraintSegment> constraints)
{
  Scene s;
  s.tin = buildTinField(ConstrainedTriangulation{std::move(t), std::move(constraints)}, std::move(depth));
  s.dcel = buildDcel(s.tin.ct);
  return s;
}

const LandformObject *firstOfKind(const LandformObjectSet &set, LandformKind kind)
{
  for (const LandformObject &o : set.objects)
  {
    if (o.kind == kind)
    {
      return &o;
    }
  }
  return nullptr;
}

void printSet(const char *name, const LandformObjectSet &set)
{
  std::fprintf(stderr, "  %s: objects=%zu bank=%d pit=%d unknown=%d anchored=%d cand=%d amb=%d supp=%d\n", name,
               set.objects.size(), set.banks, set.pits, set.unknown, set.anchored, set.candidates, set.ambiguous,
               set.suppressed);
}

// Every record must be internally consistent: a measured class only with an anchor, a ring class
// only with a ring, no anchored unknown, and the counters must match the records.
void checkInvariants(const LandformObjectSet &set)
{
  int bank = 0;
  int pit = 0;
  int unknown = 0;
  int anchored = 0;
  for (const LandformObject &o : set.objects)
  {
    bank += o.kind == LandformKind::Bank ? 1 : 0;
    pit += o.kind == LandformKind::Pit ? 1 : 0;
    unknown += o.kind == LandformKind::Unknown ? 1 : 0;
    anchored += o.state == LandformState::Anchored ? 1 : 0;
    if (o.evidence == LandformEvidence::SourceExtremum)
    {
      CHECK(o.hasExtremum);
      CHECK(o.provenance.sounding >= 0);
    }
    if (o.amplitudeKnown)
    {
      CHECK(o.hasExtremum);
    }
    if (o.evidence == LandformEvidence::ClosedContourContainment)
    {
      CHECK(o.hasRing);
    }
    if (o.state == LandformState::Anchored)
    {
      CHECK(o.kind != LandformKind::Unknown);
      CHECK(o.hasExtremum);
    }
    CHECK(o.confidence >= 0.0 && o.confidence <= 1.0);
  }
  CHECK(bank == set.banks);
  CHECK(pit == set.pits);
  CHECK(unknown == set.unknown);
  CHECK(anchored == set.anchored);
}

} // namespace

// A closed isobath with a visible shallow sounding inside: strong bank, extremum anchored.
LL_TEST(landform_bank_ring_anchored_by_shallow_sounding)
{
  const Scene s = sceneFromChart(readChart(LEADLINE_FIXTURES_DIR "/synthetic/landform/bank_ring.chart"));
  const LandformObjectSet set = detectLandformObjects(s.tin, s.dcel, s.chart);
  printSet("bank ring", set);
  checkInvariants(set);
  const LandformObject *bank = firstOfKind(set, LandformKind::Bank);
  REQUIRE(bank != nullptr);
  CHECK(bank->evidence == LandformEvidence::SourceExtremum);
  CHECK(bank->state == LandformState::Anchored);
  CHECK(bank->hasExtremum);
  CHECK(bank->extremumDepth == 4.0);
  CHECK(bank->hasRing);
  CHECK(bank->ringLevel == 10.0);
  CHECK(bank->amplitudeKnown);
  CHECK(std::fabs(bank->ampMax - 6.0) < 1e-9);
  CHECK(bank->provenance.sounding >= 0);
  CHECK(bank->provenance.depareProposed); // DEPARE proposes the area, the sounding disposes
  CHECK(firstOfKind(set, LandformKind::Pit) == nullptr);
}

// Mirror case: a visible deep sounding inside the same ring is a pit, not a bank.
LL_TEST(landform_pit_ring_anchored_by_deep_sounding)
{
  const Scene s = sceneFromChart(readChart(LEADLINE_FIXTURES_DIR "/synthetic/landform/pit_ring.chart"));
  const LandformObjectSet set = detectLandformObjects(s.tin, s.dcel, s.chart);
  printSet("pit ring", set);
  checkInvariants(set);
  const LandformObject *pit = firstOfKind(set, LandformKind::Pit);
  REQUIRE(pit != nullptr);
  CHECK(pit->evidence == LandformEvidence::SourceExtremum);
  CHECK(pit->state == LandformState::Anchored);
  CHECK(pit->extremumDepth == 16.0);
  CHECK(pit->hasRing);
  CHECK(firstOfKind(set, LandformKind::Bank) == nullptr);
}

// Contract case: a closed contour with no sounding inside is a geometry-only candidate. It must
// not invent an extremum, a depth or an amplitude, and a lone ring cannot even fix the sign.
LL_TEST(landform_empty_ring_is_geometry_only)
{
  const Scene s = sceneFromChart(readChart(LEADLINE_FIXTURES_DIR "/synthetic/landform/empty_ring.chart"));
  const LandformObjectSet set = detectLandformObjects(s.tin, s.dcel, s.chart);
  printSet("empty ring", set);
  checkInvariants(set);
  REQUIRE(set.objects.size() == 1);
  const LandformObject &o = set.objects[0];
  CHECK(o.kind == LandformKind::Unknown);
  CHECK(o.evidence == LandformEvidence::ClosedContourContainment);
  CHECK(o.state == LandformState::Candidate);
  CHECK(o.hasRing);
  CHECK(!o.hasExtremum);
  CHECK(!o.amplitudeKnown);
  CHECK(std::isnan(o.ampMax)); // unknown, not zero
}

// Nested rings alone fix the sign (inward shallower = bank), still without a measured extremum.
// The enclosing 20 m level is sign evidence, not an amplitude bound: nothing bounds how shallow
// the crest can be, and no charted level is shallower than the 10 m ring, so ampMax is unknown.
LL_TEST(landform_nested_rings_give_sign)
{
  const Scene s = sceneFromChart(readChart(LEADLINE_FIXTURES_DIR "/synthetic/landform/nested_rings.chart"));
  const LandformObjectSet set = detectLandformObjects(s.tin, s.dcel, s.chart);
  printSet("nested rings", set);
  checkInvariants(set);
  const LandformObject *bank = firstOfKind(set, LandformKind::Bank);
  REQUIRE(bank != nullptr);
  CHECK(bank->evidence == LandformEvidence::ClosedContourContainment);
  CHECK(!bank->hasExtremum);
  CHECK(!bank->amplitudeKnown);
  CHECK(std::isnan(bank->ampMax));
}

// Opposite nesting is a pit by the same rule (inward deeper).
LL_TEST(landform_nested_rings_pit_sign)
{
  const Scene s = sceneFromChart(readChart(LEADLINE_FIXTURES_DIR "/synthetic/landform/nested_rings_pit.chart"));
  const LandformObjectSet set = detectLandformObjects(s.tin, s.dcel, s.chart);
  printSet("nested pit rings", set);
  checkInvariants(set);
  const LandformObject *pit = firstOfKind(set, LandformKind::Pit);
  REQUIRE(pit != nullptr);
  CHECK(!pit->hasExtremum);
  CHECK(pit->evidence == LandformEvidence::ClosedContourContainment);
}

// A flat triangle at one contour level with a visible shallow sounding: flat-pocket support plus a
// measured anchor. Removing the sounding must drop the anchor (no invented extremum).
LL_TEST(landform_flat_pocket_anchor_requires_sounding)
{
  Triangulation t;
  t.vertices = {{0, 0}, {1000, 0}, {500, 1000}, {500, -1000}};
  t.triangles = {{0, 1, 2}, {1, 0, 3}};
  // AB is the pocket rim: floodFlatClass reads the environment across constrained edges only.
  const Scene base = sceneFromMesh(t, {5.0, 5.0, 5.0, 7.0}, {{0, 1, false}});
  SparseChart chart;
  chart.contours = {Contour{5.0, {}}};
  chart.soundings = {Sounding{Point{500, 300}, 3.0}};
  const LandformObjectSet anchored = detectLandformObjects(base.tin, base.dcel, chart);
  printSet("flat pocket + sounding", anchored);
  checkInvariants(anchored);
  const LandformObject *bank = firstOfKind(anchored, LandformKind::Bank);
  REQUIRE(bank != nullptr);
  CHECK(bank->hasExtremum);
  CHECK(bank->extremumDepth == 3.0);

  SparseChart bare;
  bare.contours = {Contour{5.0, {}}};
  const LandformObjectSet noAnchor = detectLandformObjects(base.tin, base.dcel, bare);
  printSet("flat pocket, no sounding", noAnchor);
  checkInvariants(noAnchor);
  for (const LandformObject &o : noAnchor.objects)
  {
    CHECK(!o.hasExtremum);
    CHECK(!o.amplitudeKnown);
  }
}

// Negative control: an open uniform slope has no closed ring, no flat pocket and no persistent
// extremum, so it must not produce any object.
LL_TEST(landform_open_slope_has_no_object)
{
  Triangulation t;
  t.vertices = {{0, 0}, {1000, 0}, {500, 1000}};
  t.triangles = {{0, 1, 2}};
  const Scene s = sceneFromMesh(t, {5.0, 15.0, 10.0}, {});
  const LandformObjectSet set = detectLandformObjects(s.tin, s.dcel, s.chart);
  printSet("open slope", set);
  CHECK(set.objects.empty());
}

// Negative control: a featureless flat shelf has no bounding environment and no persistence.
// A DEPARE area over it proposes nothing: depth areas are not landform evidence.
LL_TEST(landform_flat_shelf_has_no_object)
{
  const Scene s = sceneFromChart(readChart(LEADLINE_FIXTURES_DIR "/synthetic/landform/flat_shelf.chart"));
  const LandformObjectSet set = detectLandformObjects(s.tin, s.dcel, s.chart);
  printSet("flat shelf", set);
  CHECK(set.objects.empty()); // the DEPARE area alone proposes nothing
}

// Negative control: a partial contour bend is an open chain, not containment. Without a sounding
// it must not become an extremum object.
LL_TEST(landform_partial_bend_is_not_an_extremum)
{
  const Scene s = sceneFromChart(readChart(LEADLINE_FIXTURES_DIR "/synthetic/landform/partial_bend.chart"));
  const LandformObjectSet set = detectLandformObjects(s.tin, s.dcel, s.chart);
  printSet("partial bend", set);
  for (const LandformObject &o : set.objects)
  {
    CHECK(!o.hasExtremum);
    CHECK(o.kind != LandformKind::Bank || o.evidence != LandformEvidence::SourceExtremum);
  }
}

// Wall-base terrace: the flat pocket is severed by the wall, so its "pit" verdict is suppressed
// explicitly instead of becoming a confident channel-bottom pit.
LL_TEST(landform_wall_base_terrace_is_suppressed)
{
  Triangulation t;
  t.vertices = {{0, 0}, {0, 1000}, {500, 500}, {1000, 0}, {1000, 1000}};
  t.triangles = {{0, 1, 2}, {0, 2, 3}, {1, 2, 4}, {2, 3, 4}};
  const std::vector<ConstraintSegment> constraints = {{0, 1, true}, {0, 2, false}, {1, 2, false}};
  const Scene s = sceneFromMesh(t, {10.0, 10.0, 10.0, 5.0, 5.0}, constraints);
  const LandformObjectSet set = detectLandformObjects(s.tin, s.dcel, s.chart);
  printSet("wall terrace", set);
  checkInvariants(set);
  REQUIRE(set.objects.size() == 1);
  const LandformObject &o = set.objects[0];
  CHECK(o.kind == LandformKind::Pit); // pocket verdict, kept explicit
  CHECK(o.wallAdjacent);
  CHECK(o.state == LandformState::Suppressed);
  CHECK(!o.hasExtremum);
  CHECK(o.evidence == LandformEvidence::PartialContourOrFlatPocket);
}

// Overlapping evidence: the ring contains both a shallow and a deep sounding, and the merge tree
// has both a crest and a basin in it. The record stays ambiguous with no claimed extremum.
LL_TEST(landform_ambiguous_overlapping_evidence)
{
  const Scene s = sceneFromChart(readChart(LEADLINE_FIXTURES_DIR "/synthetic/landform/ambiguous_ring.chart"));
  const LandformObjectSet set = detectLandformObjects(s.tin, s.dcel, s.chart);
  printSet("ambiguous", set);
  checkInvariants(set);
  REQUIRE(!set.objects.empty());
  const LandformObject &o = set.objects[0];
  CHECK(o.kind == LandformKind::Unknown);
  CHECK(o.state == LandformState::Ambiguous);
  CHECK(!o.hasExtremum);
}

// Real chart smoke test: deterministic, invariant-consistent, and every anchored object carries a
// real sounding provenance.
LL_TEST(landform_real_chart_deterministic)
{
  const SparseChart chart = readChart(LEADLINE_FIXTURES_DIR "/real/enc_us5ny1cm_sub.chart");
  const Scene s = sceneFromChart(chart);
  const LandformObjectSet a = detectLandformObjects(s.tin, s.dcel, s.chart);
  const LandformObjectSet b = detectLandformObjects(s.tin, s.dcel, s.chart);
  printSet("real chart", a);
  checkInvariants(a);
  REQUIRE(a.objects.size() == b.objects.size());
  for (std::size_t i = 0; i < a.objects.size(); ++i)
  {
    CHECK(a.objects[i].id == static_cast<int>(i));
    CHECK(a.objects[i].kind == b.objects[i].kind);
    CHECK(a.objects[i].evidence == b.objects[i].evidence);
    CHECK(a.objects[i].state == b.objects[i].state);
    CHECK(a.objects[i].seed == b.objects[i].seed);
  }
}
