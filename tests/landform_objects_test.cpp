#include <cmath>
#include <cstdio>
#include <set>
#include <utility>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "chart_reader.h"
#include "dcel.h"
#include "geomorph/contour_loop.h"
#include "geomorph/landform_objects.h"
#include "predicates.h"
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

const LandformObject *firstRing(const LandformObjectSet &set)
{
  for (const LandformObject &o : set.objects)
  {
    if (o.hasRing)
    {
      return &o;
    }
  }
  return nullptr;
}

Contour squareRing(double level, std::int64_t cx, std::int64_t cy, std::int64_t half)
{
  Contour c;
  c.level = level;
  const Point a{cx - half, cy - half};
  const Point b{cx + half, cy - half};
  const Point d{cx + half, cy + half};
  const Point e{cx - half, cy + half};
  c.segments = {Segment{a, b}, Segment{b, d}, Segment{d, e}, Segment{e, a}};
  return c;
}

bool pointInFace(const TinField &tin, int f, Point p)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(f)];
  const std::vector<Point> &v = tin.ct.mesh.vertices;
  const Point &a = v[static_cast<std::size_t>(t.a)];
  const Point &b = v[static_cast<std::size_t>(t.b)];
  const Point &c = v[static_cast<std::size_t>(t.c)];
  const int d1 = orient2d(a, b, p);
  const int d2 = orient2d(b, c, p);
  const int d3 = orient2d(c, a, p);
  return (d1 >= 0 && d2 >= 0 && d3 >= 0) || (d1 <= 0 && d2 <= 0 && d3 <= 0);
}

bool pointInFaces(const TinField &tin, const std::vector<int> &faces, Point p)
{
  for (const int f : faces)
  {
    if (pointInFace(tin, f, p))
    {
      return true;
    }
  }
  return false;
}

void printSet(const char *name, const LandformObjectSet &set)
{
  std::fprintf(
      stderr,
      "  %s: objects=%zu bank=%d pit=%d unknown=%d anchored=%d cand=%d amb=%d supp=%d weakP=%d weakB=%d weakS=%zu\n",
      name, set.objects.size(), set.banks, set.pits, set.unknown, set.anchored, set.candidates, set.ambiguous,
      set.suppressed, set.weakPockets, set.weakBranches, set.weakSoundings.size());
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

// --- adversarial review of #251 (worktree thr_yur5h9k99b-1) ------------------------------------

// Finding 1: a concave U-shaped 10 m ring holds soundings 6, 5 and 2 m. The 2 m mark is hidden
// from the ring seed by the far arm, but it lies inside the ring: containment already establishes
// membership, so the bank's shoal-bias extremum is 2 m, not 5 m.
LL_TEST(landform_u_ring_keeps_hidden_shallowest)
{
  const Scene s = sceneFromChart(readChart(LEADLINE_FIXTURES_DIR "/synthetic/landform/u_ring_hidden_shallowest.chart"));
  const LandformObjectSet set = detectLandformObjects(s.tin, s.dcel, s.chart);
  printSet("u ring shallowest", set);
  checkInvariants(set);
  const LandformObject *bank = firstOfKind(set, LandformKind::Bank);
  REQUIRE(bank != nullptr);
  CHECK(bank->hasExtremum);
  CHECK(bank->extremumDepth == 2.0);
  CHECK(bank->hasRing);
}

// Finding 2: the same U ring holds 5 m and 15 m, one on each side of its 10 m level. The record
// must be ambiguous with no claimed extremum, not an anchored bank.
LL_TEST(landform_u_ring_conflicting_soundings_is_ambiguous)
{
  const Scene s =
      sceneFromChart(readChart(LEADLINE_FIXTURES_DIR "/synthetic/landform/u_ring_conflicting_soundings.chart"));
  const LandformObjectSet set = detectLandformObjects(s.tin, s.dcel, s.chart);
  printSet("u ring conflict", set);
  checkInvariants(set);
  CHECK(set.ambiguous >= 1);
  for (const LandformObject &o : set.objects)
  {
    CHECK(!o.hasExtremum);
    CHECK(o.kind != LandformKind::Bank);
    CHECK(o.kind != LandformKind::Pit);
  }
}

// Finding 2/5: a ring whose interior soundings straddle its level contradicts itself; the record
// stays ambiguous even when only one side is geometrically visible from the seed.
LL_TEST(landform_nesting_contradicting_sounding_is_ambiguous)
{
  const Scene s =
      sceneFromChart(readChart(LEADLINE_FIXTURES_DIR "/synthetic/landform/nest_contradicts_sounding.chart"));
  const LandformObjectSet set = detectLandformObjects(s.tin, s.dcel, s.chart);
  printSet("nest vs sounding", set);
  checkInvariants(set);
  REQUIRE(!set.objects.empty());
  bool sawRing = false;
  for (const LandformObject &o : set.objects)
  {
    if (!o.hasRing)
    {
      continue;
    }
    sawRing = true;
    CHECK(o.state == LandformState::Ambiguous);
    CHECK(!o.hasExtremum);
  }
  CHECK(sawRing);
}

// Finding 3: a 10 m pit ring inside a 5 m ring with 20 m as the next charted level. The outer 5 m
// ring says nothing about how deep the interior can be; the next level in the extremum direction
// (20 m) does. ampMax must be 20 - 10 = 10, not 10 - 5.
LL_TEST(landform_pit_amplitude_bound_uses_inner_level)
{
  const Scene s = sceneFromChart(readChart(LEADLINE_FIXTURES_DIR "/synthetic/landform/pit_amplitude_bracket.chart"));
  const LandformObjectSet set = detectLandformObjects(s.tin, s.dcel, s.chart);
  printSet("pit amplitude bracket", set);
  checkInvariants(set);
  REQUIRE(set.objects.size() == 1);
  const LandformObject &o = set.objects[0];
  CHECK(o.kind == LandformKind::Pit);
  CHECK(!o.hasExtremum);
  CHECK(!o.amplitudeKnown);
  CHECK(std::fabs(o.ampMax - 10.0) < 1e-9);
}

// Finding 3: rings 50/20/10/5 leave no charted level shallower than the innermost 5 m ring. The
// bank's crest could then be arbitrarily shallow, so ampMax is unknown (NaN), not 50 - 5.
LL_TEST(landform_bank_amplitude_unknown_without_shallower_level)
{
  const Scene s = sceneFromChart(readChart(LEADLINE_FIXTURES_DIR "/synthetic/landform/bank_amplitude_bracket.chart"));
  const LandformObjectSet set = detectLandformObjects(s.tin, s.dcel, s.chart);
  printSet("bank amplitude bracket", set);
  checkInvariants(set);
  REQUIRE(set.objects.size() == 1);
  const LandformObject &o = set.objects[0];
  CHECK(o.kind == LandformKind::Bank);
  CHECK(!o.hasExtremum);
  CHECK(std::isnan(o.ampMax));
}

// Finding 6: the 10 m ring owns a 3 m sounding in its annulus and the 5 m ring owns a 4 m one.
// The enclosing ring must keep its sounding and its ring instead of surviving only as a
// ring-less merge-tree object at an interpolated level.
LL_TEST(landform_parent_ring_keeps_its_sounding)
{
  const Scene s =
      sceneFromChart(readChart(LEADLINE_FIXTURES_DIR "/synthetic/landform/parent_ring_with_sounding.chart"));
  const LandformObjectSet set = detectLandformObjects(s.tin, s.dcel, s.chart);
  printSet("parent ring", set);
  checkInvariants(set);
  const LandformObject *shoal = nullptr;
  for (const LandformObject &o : set.objects)
  {
    if (o.hasExtremum && o.extremumDepth == 3.0)
    {
      shoal = &o;
    }
  }
  REQUIRE(shoal != nullptr);
  CHECK(shoal->hasRing);
  CHECK(shoal->ringLevel == 10.0);
}

// Finding 4: one sounding may anchor at most one object, and an anchor must belong to the
// object's own support (its ring, or one of its faces when it has no ring). Checked on both real
// sub-charts the ticket measures.
LL_TEST(landform_anchors_are_unique_and_inside_support)
{
  const char *charts[] = {LEADLINE_FIXTURES_DIR "/real/enc_us5ny1cm_sub.chart",
                          LEADLINE_FIXTURES_DIR "/real/enc_us5ny1cm_wall_sub.chart"};
  for (const char *path : charts)
  {
    const SparseChart chart = readChart(path);
    const Scene s = sceneFromChart(chart);
    const LandformObjectSet set = detectLandformObjects(s.tin, s.dcel, s.chart);
    printSet(path, set);
    checkInvariants(set);
    std::set<int> seen;
    for (const LandformObject &o : set.objects)
    {
      if (!o.hasExtremum)
      {
        continue;
      }
      CHECK(seen.insert(o.provenance.sounding).second);
      if (o.hasRing)
      {
        CHECK(pointInLoop(o.ring, o.extremum));
      }
      else
      {
        CHECK(pointInFaces(s.tin, o.faces, o.extremum));
      }
    }
  }
}

// Finding 7: a 0 m ring inside a 10 m ring reaches the drying line and is not a submerged bank.
// Without charted land it is an intertidal shoal and stays in the output explicitly.
LL_TEST(landform_drying_ring_is_not_a_bank)
{
  const Scene s = sceneFromChart(readChart(LEADLINE_FIXTURES_DIR "/synthetic/landform/drying_ring.chart"));
  const LandformObjectSet set = detectLandformObjects(s.tin, s.dcel, s.chart);
  printSet("drying ring", set);
  checkInvariants(set);
  REQUIRE(set.objects.size() == 1);
  CHECK(set.objects[0].kind == LandformKind::DryingShoal);
  CHECK(!set.objects[0].hasExtremum);
  CHECK(set.objects[0].hasRing);
}

// The same ring with charted land inside is an island, decided from the chart's LAND data.
LL_TEST(landform_drying_ring_with_land_is_an_island)
{
  const Scene s = sceneFromChart(readChart(LEADLINE_FIXTURES_DIR "/synthetic/landform/drying_ring_land.chart"));
  const LandformObjectSet set = detectLandformObjects(s.tin, s.dcel, s.chart);
  printSet("drying ring with land", set);
  checkInvariants(set);
  REQUIRE(set.objects.size() == 1);
  CHECK(set.objects[0].kind == LandformKind::Island);
}

// --- ticket fixture set (#251 §3/§4): positives derived from their construction -----------------

// A 10 m ring inside a 5 m shelf ring with a 14 m sounding: a pit in a shelf, anchored.
LL_TEST(landform_pit_in_shelf)
{
  const Scene s = sceneFromChart(readChart(LEADLINE_FIXTURES_DIR "/synthetic/landform/pit_in_shelf.chart"));
  const LandformObjectSet set = detectLandformObjects(s.tin, s.dcel, s.chart);
  printSet("pit in shelf", set);
  checkInvariants(set);
  const LandformObject *pit = firstOfKind(set, LandformKind::Pit);
  REQUIRE(pit != nullptr);
  CHECK(pit->state == LandformState::Anchored);
  CHECK(pit->extremumDepth == 14.0);
  CHECK(pit->ringLevel == 10.0);
  CHECK(firstOfKind(set, LandformKind::Bank) == nullptr);
}

// A closed 5 m ring on a uniform 10->20 m slope with a 3 m sounding is a bank, not a slope shoulder.
LL_TEST(landform_bank_on_slope)
{
  const Scene s = sceneFromChart(readChart(LEADLINE_FIXTURES_DIR "/synthetic/landform/bank_on_slope.chart"));
  const LandformObjectSet set = detectLandformObjects(s.tin, s.dcel, s.chart);
  printSet("bank on slope", set);
  checkInvariants(set);
  const LandformObject *bank = firstOfKind(set, LandformKind::Bank);
  REQUIRE(bank != nullptr);
  CHECK(bank->state == LandformState::Anchored);
  CHECK(bank->extremumDepth == 3.0);
  CHECK(bank->ringLevel == 5.0);
  CHECK(std::fabs(bank->ampMax - 2.0) < 1e-9);
  CHECK(firstOfKind(set, LandformKind::Pit) == nullptr);
}

// A 10 m ring with a 7 m sounding between two 20 m channel walls is still a bank.
LL_TEST(landform_bank_in_channel)
{
  const Scene s = sceneFromChart(readChart(LEADLINE_FIXTURES_DIR "/synthetic/landform/bank_in_channel.chart"));
  const LandformObjectSet set = detectLandformObjects(s.tin, s.dcel, s.chart);
  printSet("bank in channel", set);
  checkInvariants(set);
  const LandformObject *bank = firstOfKind(set, LandformKind::Bank);
  REQUIRE(bank != nullptr);
  CHECK(bank->state == LandformState::Anchored);
  CHECK(bank->extremumDepth == 7.0);
  CHECK(bank->ringLevel == 10.0);
}

// A curved (octagonal) 10 m ring with a 14 m sounding is a closed basin, anchored.
LL_TEST(landform_curved_basin)
{
  const Scene s = sceneFromChart(readChart(LEADLINE_FIXTURES_DIR "/synthetic/landform/curved_basin.chart"));
  const LandformObjectSet set = detectLandformObjects(s.tin, s.dcel, s.chart);
  printSet("curved basin", set);
  checkInvariants(set);
  const LandformObject *pit = firstOfKind(set, LandformKind::Pit);
  REQUIRE(pit != nullptr);
  CHECK(pit->state == LandformState::Anchored);
  CHECK(pit->extremumDepth == 14.0);
  CHECK(pit->ringLevel == 10.0);
}

// Negative control: a channel crossing a trench has no closed contour and no sounding. Only
// explicit weak merge-tree candidates are allowed, never an anchored extremum.
LL_TEST(landform_channel_through_trench_is_weak)
{
  const Scene s = sceneFromChart(readChart(LEADLINE_FIXTURES_DIR "/synthetic/landform/channel_through_trench.chart"));
  const LandformObjectSet set = detectLandformObjects(s.tin, s.dcel, s.chart);
  printSet("channel through trench", set);
  CHECK(set.anchored == 0);
  for (const LandformObject &o : set.objects)
  {
    CHECK(o.evidence != LandformEvidence::SourceExtremum);
    CHECK(!o.hasExtremum);
  }
}

// Negative control: a partial bend with a sounding on its deep side is an open chain, not
// containment, so no bank extremum may be claimed.
LL_TEST(landform_partial_bend_with_sounding_is_not_a_bank)
{
  const Scene s =
      sceneFromChart(readChart(LEADLINE_FIXTURES_DIR "/synthetic/landform/partial_bend_with_sounding.chart"));
  const LandformObjectSet set = detectLandformObjects(s.tin, s.dcel, s.chart);
  printSet("partial bend + sounding", set);
  for (const LandformObject &o : set.objects)
  {
    CHECK(!o.hasExtremum);
    CHECK(o.kind != LandformKind::Bank);
  }
}

// --- third round (#251): whole-chart defects ---------------------------------------------------
//
// The first whole-chart runs reported thousands of objects along every isobath. The scenes below
// pin the causes: a bend triangle is not a bank or a pit, a flat chord is not a sill, a drying
// hummock is not a submerged bank, and a channel pool is not a closed pit.

// A winding 5 m isobath across a 0->10 m slope is triangulated with flat triangles at its bends.
// Each of them is a flat pocket; a pocket alone may not create an object (ticket: "must not create
// a full extremum object by itself"), so only an explicit weak record may appear - never a
// bank or a pit extremum.
LL_TEST(landform_winding_isobath_on_slope_has_no_objects)
{
  SparseChart chart;
  chart.contours = {Contour{5.0,
                            {Segment{Point{0, 0}, Point{500, 500}}, Segment{Point{500, 500}, Point{1000, 0}},
                             Segment{Point{1000, 0}, Point{1500, 500}}, Segment{Point{1500, 500}, Point{2000, 0}},
                             Segment{Point{2000, 0}, Point{2500, 500}}, Segment{Point{2500, 500}, Point{3000, 0}}}}};
  chart.soundings = {Sounding{Point{-500, 800}, 0.0}, Sounding{Point{3500, 800}, 0.0},
                     Sounding{Point{1500, -800}, 10.0}, Sounding{Point{1500, 1300}, 10.0}};
  const Scene s = sceneFromChart(chart);
  const LandformObjectSet set = detectLandformObjects(s.tin, s.dcel, s.chart);
  printSet("winding isobath", set);
  CHECK(set.anchored == 0);
  for (const LandformObject &o : set.objects)
  {
    CHECK(!o.hasExtremum);
  }
  CHECK(set.weakPockets > 0); // the bend triangles are counted, not silently lost
}

// A strip [0,300]x[0,100] between two charted isobaths at `bank`, framed by the same depth so the
// basins never touch the domain boundary. Vertices 8 and 9 are interior soundings (also in the
// chart); vertex 14 is a bed vertex in the middle when withMiddle. A notch other than `bank`
// changes one bank vertex, which opens the strip to one side.
struct Strip
{
  double bank = 0.0;
  double left = 3.0;
  double right = 3.6;
  double notch = -1.0; // < 0: no notch
  bool withMiddle = false;
  double middle = 3.5;
};

Scene framedStrip(const Strip &cfg)
{
  Triangulation t;
  t.vertices = {{0, 0},   {100, 0},  {200, 0},     {300, 0},    {0, 100},   {100, 100},  {200, 100}, {300, 100},
                {50, 50}, {250, 50}, {-200, -200}, {500, -200}, {500, 300}, {-200, 300}, {150, 50}};
  const double notch = cfg.notch >= 0.0 ? cfg.notch : cfg.bank;
  const std::vector<double> depth = {cfg.bank, cfg.bank,  cfg.bank, cfg.bank, cfg.bank, cfg.bank, cfg.bank,  notch,
                                     cfg.left, cfg.right, cfg.bank, cfg.bank, cfg.bank, cfg.bank, cfg.middle};
  t.triangles = {{0, 1, 8},   {1, 5, 8},   {5, 4, 8},  {4, 0, 8},  {2, 9, 6},   {6, 9, 7},   {7, 9, 3},
                 {3, 9, 2},   {10, 11, 3}, {10, 3, 2}, {10, 2, 1}, {10, 1, 0},  {11, 12, 7}, {11, 7, 3},
                 {12, 13, 4}, {12, 4, 5},  {12, 5, 6}, {12, 6, 7}, {13, 10, 0}, {13, 0, 4}};
  if (cfg.withMiddle)
  {
    t.triangles.insert(t.triangles.end(), {{5, 1, 14}, {1, 2, 14}, {2, 6, 14}, {6, 5, 14}});
  }
  else
  {
    t.triangles.insert(t.triangles.end(), {{5, 1, 6}, {1, 2, 6}});
  }
  // The banks are charted isobaths, so their vertices are contour vertices and the flat middle
  // triangles are chords of the triangulated contour, exactly as on a real chart.
  const std::vector<ConstraintSegment> constraints = {{0, 1, false}, {1, 2, false}, {2, 3, false},
                                                      {4, 5, false}, {5, 6, false}, {6, 7, false}};
  Scene s = sceneFromMesh(t, depth, constraints);
  s.chart.soundings = {Sounding{Point{50, 50}, cfg.left}, Sounding{Point{250, 50}, cfg.right}};
  return s;
}

// The channel pools 3.0 and 3.6 m are joined only by flat 0 m triangles: the "sill" is a chord of
// the triangulated bank contour, not a measured bed ridge, so neither pool is a closed pit.
// (Before the fix both were emitted as anchored or geometry-only pits.) The soundings behind the
// rejection stay recoverable in weakSoundings for the channel consumers.
LL_TEST(landform_channel_pinch_is_not_a_pit)
{
  Strip cfg;
  cfg.left = 3.0;
  cfg.right = 3.6;
  const Scene s = framedStrip(cfg);
  const LandformObjectSet set = detectLandformObjects(s.tin, s.dcel, s.chart);
  printSet("channel pinch", set);
  CHECK(set.pits == 0);
  CHECK(set.weakBranches > 0);
  CHECK(!set.weakSoundings.empty());
}

// Same channel, but the middle carries a bed vertex at 3.5 m and the right pool is 6.0 m: the
// pool is closed by a measured sill and is clearly deeper than the bed around it, so it stays an
// object with its own sounding as the extremum.
LL_TEST(landform_channel_true_hole_is_a_pit)
{
  Strip cfg;
  cfg.left = 10.0;
  cfg.right = 6.0;
  cfg.withMiddle = true;
  const Scene s = framedStrip(cfg);
  const LandformObjectSet set = detectLandformObjects(s.tin, s.dcel, s.chart);
  printSet("channel true hole", set);
  checkInvariants(set);
  const LandformObject *pit = firstOfKind(set, LandformKind::Pit);
  REQUIRE(pit != nullptr);
  CHECK(pit->hasExtremum);
  CHECK(pit->extremumDepth == 6.0);
  CHECK(pit->state == LandformState::Anchored);
}

// A shoal crest at 8 m inside an open tongue of the 10 m isobath, with the deeper 10 m ground on
// every side: the saddle is a chord of the isobath, but the soundings around the crest measure the
// closure. A bank is safety-critical, so it is kept as a bank.
LL_TEST(landform_shoal_in_open_tongue_is_a_bank)
{
  Strip cfg;
  cfg.bank = 10.0;
  cfg.left = 6.4; // root branch: the most extreme crest
  cfg.right = 8.0;
  const Scene s = framedStrip(cfg);
  const LandformObjectSet set = detectLandformObjects(s.tin, s.dcel, s.chart);
  printSet("shoal in tongue", set);
  checkInvariants(set);
  bool kept = false;
  for (const LandformObject &o : set.objects)
  {
    if (o.kind == LandformKind::Bank && o.hasExtremum && o.extremumDepth == 8.0)
    {
      kept = true;
      CHECK(o.state == LandformState::Anchored);
      CHECK(o.evidence == LandformEvidence::SourceExtremum);
    }
  }
  CHECK(kept);
}

// The same shoal with one bank vertex at 5 m: the crest at 8 m no longer has deeper water on
// every side, so it is not a star-closed bank. Only the crest that really is the shoal is kept.
LL_TEST(landform_shoal_open_to_one_side_is_not_a_bank)
{
  Strip cfg;
  cfg.bank = 10.0;
  cfg.left = 6.4;
  cfg.right = 8.0;
  cfg.notch = 5.0;
  const Scene s = framedStrip(cfg);
  const LandformObjectSet set = detectLandformObjects(s.tin, s.dcel, s.chart);
  printSet("shoal open to one side", set);
  checkInvariants(set);
  for (const LandformObject &o : set.objects)
  {
    CHECK(!(o.kind == LandformKind::Bank && o.hasExtremum && o.extremumDepth == 8.0));
  }
}

// The mirror of the shoal: a 12 m pool chord-closed inside a 10 m trench, next to a 13.6 m deeper
// area. Pits are not rescued by the star (every AU5HIN01 river pool is a star maximum), so no pit
// object is claimed; the sounding stays recoverable for the channel consumers.
LL_TEST(landform_pool_chord_closed_is_not_a_pit)
{
  Strip cfg;
  cfg.bank = 10.0;
  cfg.left = 13.6;
  cfg.right = 12.0;
  const Scene s = framedStrip(cfg);
  const LandformObjectSet set = detectLandformObjects(s.tin, s.dcel, s.chart);
  printSet("pool chord-closed", set);
  checkInvariants(set);
  for (const LandformObject &o : set.objects)
  {
    CHECK(!(o.kind == LandformKind::Pit && o.hasExtremum && o.extremumDepth == 12.0));
  }
  bool recoverable = false;
  for (const int si : set.weakSoundings)
  {
    recoverable = recoverable || si == 1; // the 12 m sounding
  }
  CHECK(recoverable);
}

// A ring-less hummock at -1.5 m in drying ground (banks at 0 m) is drying ground, not a submerged
// bank: it is reported as a drying shoal. The -2.5 m hummock keeps the -1.5 m one non-root.
LL_TEST(landform_ringless_hummock_in_drying_ground_is_not_a_bank)
{
  Strip cfg;
  cfg.left = -2.5;
  cfg.right = -1.5;
  const Scene s = framedStrip(cfg);
  const LandformObjectSet set = detectLandformObjects(s.tin, s.dcel, s.chart);
  printSet("drying hummock", set);
  checkInvariants(set);
  CHECK(set.banks == 0);
  for (const LandformObject &o : set.objects)
  {
    CHECK(o.kind != LandformKind::Bank);
  }
  CHECK(set.dryingShoals > 0);
}

// --- second review round (#251): support-first anchoring and drying-line sign ------------------

// A ring-less bank keeps its own measured peak when a more extreme sounding lies nearby but
// outside its support: 3 m and 5 m peaks on a 20 m floor, the 5 m peak supporting the object.
LL_TEST(landform_ringless_bank_anchor_restricted_to_support)
{
  const Scene s = sceneFromChart(readChart(LEADLINE_FIXTURES_DIR "/synthetic/landform/two_peaks_near.chart"));
  const LandformObjectSet set = detectLandformObjects(s.tin, s.dcel, s.chart);
  printSet("two peaks near", set);
  checkInvariants(set);
  const LandformObject *bank = firstOfKind(set, LandformKind::Bank);
  REQUIRE(bank != nullptr);
  CHECK(bank->hasExtremum);
  CHECK(bank->state == LandformState::Anchored);
  CHECK(bank->extremumDepth == 5.0);
}

// Control: the same object with the competing peak far away still anchors at 5 m.
LL_TEST(landform_ringless_bank_anchor_when_other_peak_far)
{
  const Scene s = sceneFromChart(readChart(LEADLINE_FIXTURES_DIR "/synthetic/landform/two_peaks_far.chart"));
  const LandformObjectSet set = detectLandformObjects(s.tin, s.dcel, s.chart);
  printSet("two peaks far", set);
  checkInvariants(set);
  const LandformObject *bank = firstOfKind(set, LandformKind::Bank);
  REQUIRE(bank != nullptr);
  CHECK(bank->hasExtremum);
  CHECK(bank->extremumDepth == 5.0);
}

// Mirror for a pit: 40 m and 35 m on a 20 m floor; the supported object is the 35 m one and the
// nearby 40 m mark lies outside it.
LL_TEST(landform_ringless_pit_anchor_restricted_to_support)
{
  const Scene s = sceneFromChart(readChart(LEADLINE_FIXTURES_DIR "/synthetic/landform/two_pits_near.chart"));
  const LandformObjectSet set = detectLandformObjects(s.tin, s.dcel, s.chart);
  printSet("two pits near", set);
  checkInvariants(set);
  const LandformObject *pit = firstOfKind(set, LandformKind::Pit);
  REQUIRE(pit != nullptr);
  CHECK(pit->hasExtremum);
  CHECK(pit->state == LandformState::Anchored);
  CHECK(pit->extremumDepth == 35.0);
}

// A closed 0 m ring around 3 m of water with -1 m outside is a pool in a drying flat: the sign
// from the interior sounding wins over the drying-line classification, and the 3 m mark anchors
// the pit instead of being dropped.
LL_TEST(landform_pool_in_drying_flat_is_a_pit)
{
  const Scene s = sceneFromChart(readChart(LEADLINE_FIXTURES_DIR "/synthetic/landform/pool_in_drying_flat.chart"));
  const LandformObjectSet set = detectLandformObjects(s.tin, s.dcel, s.chart);
  printSet("pool in drying flat", set);
  checkInvariants(set);
  const LandformObject *ring = firstRing(set);
  REQUIRE(ring != nullptr);
  CHECK(ring->kind == LandformKind::Pit);
  CHECK(ring->hasExtremum);
  CHECK(ring->state == LandformState::Anchored);
  CHECK(ring->extremumDepth == 3.0);
  CHECK(firstOfKind(set, LandformKind::DryingShoal) == nullptr);
  CHECK(firstOfKind(set, LandformKind::Island) == nullptr);
}

// Contradictory interior soundings at the drying line leave the sign undecided: the record is
// ambiguous, neither a drying shoal nor an anchored pool.
LL_TEST(landform_drying_ring_with_conflicting_soundings_is_ambiguous)
{
  SparseChart chart;
  chart.contours = {squareRing(0.0, 1000, 1000, 400)};
  chart.soundings = {Sounding{Point{1000, 1000}, 3.0}, Sounding{Point{900, 900}, -1.0}};
  const Scene s = sceneFromChart(chart);
  const LandformObjectSet set = detectLandformObjects(s.tin, s.dcel, s.chart);
  printSet("drying ring conflict", set);
  checkInvariants(set);
  const LandformObject *ring = firstRing(set);
  REQUIRE(ring != nullptr);
  CHECK(ring->kind == LandformKind::Unknown);
  CHECK(ring->state == LandformState::Ambiguous);
  CHECK(!ring->hasExtremum);
  CHECK(firstOfKind(set, LandformKind::DryingShoal) == nullptr);
}

// A bare 0 m ring with no sounding and no enclosing level has evidence for neither side: it stays
// an unknown ring candidate and does not claim to be a drying shoal.
LL_TEST(landform_bare_drying_ring_is_unknown)
{
  SparseChart chart;
  chart.contours = {squareRing(0.0, 1000, 1000, 400)};
  const Scene s = sceneFromChart(chart);
  const LandformObjectSet set = detectLandformObjects(s.tin, s.dcel, s.chart);
  printSet("bare drying ring", set);
  checkInvariants(set);
  const LandformObject *ring = firstRing(set);
  REQUIRE(ring != nullptr);
  CHECK(ring->kind == LandformKind::Unknown);
  CHECK(ring->state == LandformState::Candidate);
  CHECK(!ring->hasExtremum);
  CHECK(firstOfKind(set, LandformKind::DryingShoal) == nullptr);
}
