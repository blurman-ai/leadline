// #153 — the canonical adaptive insertion scheduler: falsification tests.
//
// Two layers. The scheduler's mechanics (stale owner, regeneration, group rule) run against scripted
// sources on hand-built meshes, so every event is forced by construction. The ported evidence sources
// (coarse face, flat ear) run on a chart whose one ear collapses under an independent coarse-face
// insertion, and on the real ENC fixture for determinism and invariants.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <map>
#include <memory>
#include <random>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart_reader.h"
#include "dcel.h"
#include "densify.h"
#include "geomorph/skeleton.h"
#include "interpolate/correction_loop.h"
#include "interpolate/insert_generators.h"
#include "interpolate/insert_scheduler.h"
#include "interpolate/sample.h"
#include "land_mask.h"
#include "predicates.h"
#include "quantizer.h"
#include "test_harness.h"
#include "tin_build.h"
#include "tin_face.h"
#include "validate/geometry_check.h"
#include "validate/isobath_invariants.h"

#ifndef LEADLINE_FIXTURES_DIR
#define LEADLINE_FIXTURES_DIR "tests/fixtures"
#endif

using namespace leadline;

namespace
{

using EdgeKey = std::pair<int, int>;
using FaceKey = std::array<int, 3>;

// --- scripted evidence -------------------------------------------------------------------------------
//
// One scripted entry: a fixed point with a height and a benefit, optionally leading a group. The source
// proposes the first entry whose point lies strictly inside the face it is asked about. Because the rule
// is geometric, a point re-proposed on a rewritten face is a fresh proposal — exactly what the
// regeneration and group tests need to observe.

struct Scripted
{
  Point p{};
  double z = 0.0;
  double benefitM = 0.0;
  std::vector<InsertPoint> group;
  double meanEdgeM = 0.0; // #204 need payload: the owner face's own size and local target
  double targetM = 0.0;
};

InsertCandidate candidateAt(const Scripted &s, int face, std::uint64_t version)
{
  InsertCandidate cand;
  cand.owner = face;
  cand.ownerVersion = version;
  cand.point = InsertPoint{s.p, s.z};
  cand.group = s.group;
  cand.bracketLo = s.z;
  cand.bracketHi = s.z;
  cand.benefitM = s.benefitM;
  cand.meanEdgeM = s.meanEdgeM;
  cand.targetM = s.targetM;
  cand.spacingM = 1.0;
  return cand;
}

RejectReason acceptAll(const InsertCandidate &) { return RejectReason::None; }

EvidenceSource scriptedSource(std::vector<Scripted> script)
{
  const auto propose = [script = std::move(script)](const LiveCdt &tin, int face, const CandidateGate &)
  {
    Proposal out;
    const Triangle t = tin.face(face);
    for (const Scripted &s : script)
    {
      if (strictlyInsideTriangle(tin.vertex(t.a), tin.vertex(t.b), tin.vertex(t.c), s.p))
      {
        out.candidate = candidateAt(s, face, tin.version(face));
        break;
      }
    }
    return out;
  };
  return EvidenceSource{InsertKind::CoarseFace, propose};
}

// --- journal and mesh readers -----------------------------------------------------------------------

std::vector<AuditRow> rowsOf(const std::vector<AuditRow> &audit, AuditEvent event)
{
  std::vector<AuditRow> out;
  for (const AuditRow &r : audit)
  {
    if (r.event == event)
    {
      out.push_back(r);
    }
  }
  return out;
}

Point identityOf(const AuditRow &r) { return Point{static_cast<std::int64_t>(r.x), static_cast<std::int64_t>(r.y)}; }

bool hasIdentity(const std::vector<AuditRow> &rows, const Point &p)
{
  for (const AuditRow &r : rows)
  {
    if (identityOf(r) == p)
    {
      return true;
    }
  }
  return false;
}

bool isNode(const CdtInput &in, const Point &p)
{
  return std::find(in.nodes.begin(), in.nodes.end(), p) != in.nodes.end();
}

// First live face that strictly contains p, -1 when none does.
int faceContaining(const LiveCdt &tin, const Point &p)
{
  for (int f = 0; f < tin.faceCount(); ++f)
  {
    const Triangle t = tin.face(f);
    if (strictlyInsideTriangle(tin.vertex(t.a), tin.vertex(t.b), tin.vertex(t.c), p))
    {
      return f;
    }
  }
  return -1;
}

std::set<EdgeKey> constraintEdges(const ConstrainedTriangulation &ct)
{
  std::set<EdgeKey> out;
  for (const ConstraintSegment &c : ct.constrained)
  {
    out.insert(EdgeKey{std::min(c.u, c.v), std::max(c.u, c.v)});
  }
  return out;
}

bool flatFace(const P1Triangle &t) { return t.za == t.zb && t.zb == t.zc; }

// --- the quad mesh of the mechanic tests ---------------------------------------------------------------
//
//   D(0,120)           C(190,100)
//        o-------------o
//        |            / |
//        |   T2     /   |
//        |        /     |
//        o-----o-------o
//   A(0,0)   (diagonal)  B(200,0)
//
// AC is the Delaunay diagonal (D lies outside circumcircle(A,B,C)); T1 = ABC, T2 = ACD. Inserting the
// centroid P of T1 puts D strictly inside circumcircle(C,A,P), so legalization flips AC to PD and
// rewrites BOTH slots. Q, the centroid of T2, stays strictly inside the newborn face APD.

CdtInput quadInput()
{
  CdtInput in;
  in.nodes = {Point{0, 0}, Point{200, 0}, Point{190, 100}, Point{0, 120}};
  in.depth = {10.0, 10.0, 20.0, 30.0};
  return in;
}

SparseChart blankChart()
{
  SparseChart chart;
  chart.scaleX = 1.0;
  chart.scaleY = 1.0;
  return chart;
}

constexpr Point kP{130, 33}; // centroid of T1
constexpr Point kQ{63, 73};  // centroid of T2

// The scripted pair: P wins (benefit 10), Q waits (benefit 5) on the face the flip rewrites.
std::vector<Scripted> quadScript() { return {Scripted{kP, 13.0, 10.0, {}}, Scripted{kQ, 20.0, 5.0, {}}}; }

// --- the ear-collapse chart ------------------------------------------------------------------------------
//
//   5 m  o-o-o-o-o-o-o-o-o-o-o-o-o-o-o-o-o   y=300, links 20 m -> median link 20 m
//   10 m ----------o       o---------o------   a(-100,0)  b(30,120)  c(100,0)
//                  \     /
//                   \   /        <- the flat ear (a,b,c), all on the 10 m rung
//                    \ /
//   20 m --------------o-------------------   d(0,-150): deeper apex across the ear's free chord a-c
//
// The chord face N = (a,c,d) is coarse against the 20 m link (mean edge 187 m). Its centroid (0,-50)
// is close enough to the chord for b to fall strictly inside circumcircle(a,c,centroid): legalizing N's
// insertion flips the chord and rewrites the ear's slot.

SparseChart earCollapseChart()
{
  SparseChart chart;
  Contour five;
  five.level = 5.0;
  for (int x = -300; x < 300; x += 20)
  {
    five.segments.push_back(Segment{Point{x, 300}, Point{x + 20, 300}});
  }
  Contour ten;
  ten.level = 10.0;
  const Point rung[] = {Point{-300, 0}, Point{-100, 0}, Point{30, 120}, Point{100, 0}, Point{300, 0}};
  for (int i = 0; i < 4; ++i)
  {
    ten.segments.push_back(Segment{rung[i], rung[i + 1]});
  }
  Contour twenty;
  twenty.level = 20.0;
  twenty.segments = {Segment{Point{-300, -150}, Point{0, -150}}, Segment{Point{0, -150}, Point{300, -150}}};
  chart.contours = {five, ten, twenty};
  chart.scaleX = 1.0;
  chart.scaleY = 1.0;
  return chart;
}

struct EarFixture
{
  int ear = -1;
  int chordFace = -1;
};

int faceWithVertices(const LiveCdt &tin, int u, int v, int w)
{
  for (int f = 0; f < tin.faceCount(); ++f)
  {
    const std::array<int, 3> verts{tin.face(f).a, tin.face(f).b, tin.face(f).c};
    if (std::find(verts.begin(), verts.end(), u) != verts.end() &&
        std::find(verts.begin(), verts.end(), v) != verts.end() &&
        std::find(verts.begin(), verts.end(), w) != verts.end())
    {
      return f;
    }
  }
  return -1;
}

// The one flat face on the 10 m rung whose free chord has the deeper apex, and the face behind it.
EarFixture locateEar(const LiveCdt &tin)
{
  for (int f = 0; f < tin.faceCount(); ++f)
  {
    const P1Triangle t = tin.faceP1(f);
    if (!flatFace(t) || t.za != 10.0)
    {
      continue;
    }
    for (int k = 0; k < 3; ++k)
    {
      const int apex = tin.edgeFree(f, k) ? tin.apexAcross(f, k) : -1;
      if (apex >= 0 && tin.depth(apex) == 20.0)
      {
        const Triangle tri = tin.face(f);
        const int ends[3] = {tri.a, tri.b, tri.c};
        return EarFixture{f, faceWithVertices(tin, apex, ends[(k + 1) % 3], ends[(k + 2) % 3])};
      }
    }
  }
  return EarFixture{};
}

// The independent coarse-face candidate: the centroid of the chord face, carrying a benefit above the
// ear's. A P1 face carries no height evidence, so its benefit is 0; any surface-changing source outranks it.
EvidenceSource winningChordSource(int face)
{
  const auto propose = [face](const LiveCdt &tin, int f, const CandidateGate &)
  {
    Proposal out;
    if (f == face && tin.version(f) == 0)
    {
      const P1Triangle t = tin.faceP1(f);
      Scripted s;
      s.p = centroid(t);
      s.z = baryDepth(t, s.p);
      s.benefitM = 1e9;
      out.candidate = candidateAt(s, f, 0);
    }
    return out;
  };
  return EvidenceSource{InsertKind::CoarseFace, propose};
}

// --- LiveCdt random mesh ----------------------------------------------------------------------------------

CdtInput randomNodesInput(std::mt19937_64 &rng)
{
  CdtInput in;
  constexpr std::int64_t kSpan = 400000000; // inside kGridMax: the predicates stay exact
  for (int i = 0; i < 2000; ++i)
  {
    const auto ux = static_cast<std::int64_t>(rng() % (2 * kSpan)) - kSpan;
    const auto uy = static_cast<std::int64_t>(rng() % (2 * kSpan)) - kSpan;
    in.nodes.push_back(Point{ux, uy});
    in.depth.push_back(10.0);
  }
  return in;
}

std::vector<int> vertexOrder(const CdtInput &in)
{
  std::vector<int> order(in.nodes.size());
  for (std::size_t i = 0; i < order.size(); ++i)
  {
    order[i] = static_cast<int>(i);
  }
  return order;
}

void appendXOrderedChain(CdtInput &in, std::vector<int> order)
{
  const auto &nodes = in.nodes;
  std::sort(order.begin(), order.end(), [&nodes](int a, int b)
            { return nodes[static_cast<std::size_t>(a)].x < nodes[static_cast<std::size_t>(b)].x; });
  for (std::size_t i = 0; i + 1 < order.size(); ++i)
  {
    in.constraints.push_back(ConstraintSegment{order[i], order[i + 1], false});
  }
}

CdtInput randomInput(std::mt19937_64 &rng)
{
  CdtInput in = randomNodesInput(rng);
  // One non-crossing interior constraint family: the 30 points nearest the centre, chained in x order
  // (x-ordered segments have disjoint x ranges). It must stay clear of the hull: the unconstrained
  // mesh has a scalloped boundary, and a constraint running along it leaves the triangulated region.
  std::vector<int> order = vertexOrder(in);
  const auto &nodes = in.nodes;
  const auto nearCentre = [&nodes](int a, int b)
  {
    const Point &pa = nodes[static_cast<std::size_t>(a)];
    const Point &pb = nodes[static_cast<std::size_t>(b)];
    return pa.x * pa.x + pa.y * pa.y < pb.x * pb.x + pb.y * pb.y;
  };
  std::sort(order.begin(), order.end(), nearCentre);
  order.resize(30);
  appendXOrderedChain(in, order);
  return in;
}

// Reconstruction of the first #153 LiveCdt fixture from its session log: the same seeded point stream,
// but the chain selects the 31 leftmost vertices, making 30 constraints. The zig-zag chain follows the
// scalloped hull band.
CdtInput hullChainInput()
{
  std::mt19937_64 rng(153u);
  CdtInput in = randomNodesInput(rng);
  std::vector<int> order = vertexOrder(in);
  const auto &nodes = in.nodes;
  std::sort(order.begin(), order.end(), [&nodes](int a, int b)
            { return nodes[static_cast<std::size_t>(a)].x < nodes[static_cast<std::size_t>(b)].x; });
  order.resize(31);
  appendXOrderedChain(in, order);
  return in;
}

FaceKey faceKey(const Triangle &t)
{
  FaceKey k{t.a, t.b, t.c};
  std::sort(k.begin(), k.end());
  return k;
}

// Vertices on the hull of a triangulation plus their one-ring: the band a rebuild may legally re-triangulate.
std::set<int> hullBand(const ConstrainedTriangulation &ct)
{
  std::map<EdgeKey, int> uses;
  std::set<int> band;
  const auto &tris = ct.mesh.triangles;
  for (const Triangle &t : tris)
  {
    const int cyc[3][2] = {{t.a, t.b}, {t.b, t.c}, {t.c, t.a}};
    for (const auto &e : cyc)
    {
      uses[EdgeKey{std::min(e[0], e[1]), std::max(e[0], e[1])}] += 1;
    }
  }
  for (const auto &kv : uses)
  {
    if (kv.second == 1)
    {
      band.insert(kv.first.first);
      band.insert(kv.first.second);
    }
  }
  std::set<int> wide = band;
  for (const Triangle &t : tris)
  {
    const int v[3] = {t.a, t.b, t.c};
    for (int k = 0; k < 3; ++k)
    {
      if (band.count(v[k]) != 0)
      {
        wide.insert(v[0]);
        wide.insert(v[1]);
        wide.insert(v[2]);
      }
    }
  }
  return wide;
}

// Triangles clear of a hull band. The caller passes the UNION of both meshes' bands: a rebuilt mesh
// scallops its own boundary, so each mesh must be judged against the wider of the two.
std::set<FaceKey> interiorFaces(const ConstrainedTriangulation &ct, const std::set<int> &band)
{
  std::set<FaceKey> out;
  for (const Triangle &t : ct.mesh.triangles)
  {
    if (band.count(t.a) == 0 && band.count(t.b) == 0 && band.count(t.c) == 0)
    {
      out.insert(faceKey(t));
    }
  }
  return out;
}

// Centroid insertions at random faces; returns how many were strictly inside their face.
int insertRandomly(LiveCdt &mesh, std::mt19937_64 &rng, int steps)
{
  int inserted = 0;
  for (int i = 0; i < steps; ++i)
  {
    const int face = static_cast<int>(rng() % static_cast<std::uint64_t>(mesh.faceCount()));
    const P1Triangle t = mesh.faceP1(face);
    const Point p = centroid(t);
    TopologyChange change;
    inserted += mesh.insert(p, baryDepth(t, p), face, change) >= 0 ? 1 : 0;
  }
  return inserted;
}

CdtLegality legalityOf(const LiveCdt &mesh) { return cdtLegality(mesh.snapshot().ct); }

// Rectangle boundary subdivided into short axis-aligned pieces: long vertical/horizontal coastlines
// are the degenerate case the land index must answer exactly like the linear scan.
LandArea subdividedRect(std::int64_t x0, std::int64_t y0, std::int64_t x1, std::int64_t y1, std::int64_t step)
{
  LandArea out;
  for (std::int64_t x = x0; x < x1; x += step)
  {
    out.boundary.push_back(Segment{Point{x, y0}, Point{x + step, y0}});
    out.boundary.push_back(Segment{Point{x, y1}, Point{x + step, y1}});
  }
  for (std::int64_t y = y0; y < y1; y += step)
  {
    out.boundary.push_back(Segment{Point{x0, y}, Point{x0, y + step}});
    out.boundary.push_back(Segment{Point{x1, y}, Point{x1, y + step}});
  }
  return out;
}

} // namespace

// Stale owner: a candidate whose face was rewritten by another insertion cannot fire, even though its
// (x, y) still lies strictly inside a live face. The version test is what stops it: a candidate built on
// the rewritten slot with the old version is refused as stale before geometry is even looked at.
LL_TEST(insert_scheduler_stale_owner_never_fires)
{
  InsertScheduler sched(quadInput(), {scriptedSource(quadScript())}, blankChart(), SchedulerParams{});
  const auto first = sched.next();
  REQUIRE(first.has_value() && first->point.p == kP);
  REQUIRE(sched.validate(*first) == RejectReason::None);
  sched.insert(*first);

  const int slot = faceContaining(sched.mesh(), kQ); // the rewritten slot, now holding APD
  REQUIRE(slot >= 0);
  CHECK(sched.mesh().version(slot) == 1);
  InsertCandidate stale; // a point valid on the rewritten face, proposed on the version before it
  stale.owner = slot;
  stale.ownerVersion = 0;
  const P1Triangle live = sched.mesh().faceP1(slot);
  stale.point.p = centroid(live);
  stale.point.z = baryDepth(live, stale.point.p);
  stale.bracketLo = stale.point.z;
  stale.bracketHi = stale.point.z;
  stale.spacingM = 1.0;
  CHECK(sched.validate(stale) == RejectReason::StaleOwner); // the version test, not geometry
  const int before = sched.mesh().vertexCount();
  sched.insert(stale);
  CHECK(sched.mesh().vertexCount() == before); // refused, not inserted
  CHECK(sched.stats().inserted == 1);
  const std::vector<AuditRow> refused = rowsOf(sched.audit(), AuditEvent::Rejected);
  CHECK(refused.size() == 1 && refused[0].reason == RejectReason::StaleOwner);
}

// Regeneration: Q's need survives the flip as a geometric fact, so the scripted source re-proposes it on
// the face that now holds it. That is a NEW candidate — new serial, current owner version — journaled as
// Regenerated with a link to the invalidated one; and it can fire.
LL_TEST(insert_scheduler_regenerates_a_fresh_candidate)
{
  SchedulerParams params;
  params.budget = 2;
  InsertScheduler sched(quadInput(), {scriptedSource(quadScript())}, blankChart(), params);
  const std::vector<AuditRow> generated = rowsOf(sched.audit(), AuditEvent::Generated);
  REQUIRE(generated.size() == 2);
  std::optional<AuditRow> oldQ;
  for (const AuditRow &r : generated)
  {
    if (identityOf(r) == kQ)
    {
      oldQ = r;
    }
  }
  REQUIRE(oldQ.has_value());

  sched.run();

  const std::vector<AuditRow> regenerated = rowsOf(sched.audit(), AuditEvent::Regenerated);
  REQUIRE(regenerated.size() == 1);
  CHECK(identityOf(regenerated[0]) == kQ);
  CHECK(regenerated[0].link == oldQ->serial);
  CHECK(regenerated[0].serial > oldQ->serial);
  CHECK(regenerated[0].ownerVersion != oldQ->ownerVersion);
  const std::vector<AuditRow> invalidated = rowsOf(sched.audit(), AuditEvent::Invalidated);
  CHECK(invalidated.size() == 1 && invalidated[0].serial == oldQ->serial);
  CHECK(sched.stats().inserted == 2);
  CHECK(sched.stats().regenerated == 1);
  CHECK(isNode(sched.input(), kQ));
}

// Group semantics: only the leading point is inserted; the rest of the group is journalled GroupDropped,
// never executed, and re-proposed as fresh candidates on the new TIN.
LL_TEST(insert_scheduler_group_is_not_executed_stale)
{
  const Point m2{100, 10}; // inside ABP once P is inserted
  const Point m3{170, 40}; // inside BCP once P is inserted
  std::vector<Scripted> script;
  Scripted lead;
  lead.p = kP;
  lead.z = 13.0;
  lead.benefitM = 10.0;
  lead.group = {InsertPoint{m2, 12.0}, InsertPoint{m3, 14.0}};
  script.push_back(lead);
  script.push_back(Scripted{m2, 12.0, 1.0, {}});
  script.push_back(Scripted{m3, 14.0, 1.0, {}});
  SchedulerParams params;
  params.budget = 3;
  InsertScheduler sched(quadInput(), {scriptedSource(script)}, blankChart(), params);
  sched.run();

  const std::vector<AuditRow> inserted = rowsOf(sched.audit(), AuditEvent::Inserted);
  REQUIRE(inserted.size() == 3);
  CHECK(inserted[0].step == 0 && identityOf(inserted[0]) == kP);
  const std::vector<AuditRow> dropped = rowsOf(sched.audit(), AuditEvent::GroupDropped);
  CHECK(dropped.size() == 2);
  CHECK(hasIdentity(dropped, m2) && hasIdentity(dropped, m3));
  for (const AuditRow &d : dropped)
  {
    CHECK(d.serial == inserted[0].serial); // journalled under the leader's serial
    CHECK(d.step == inserted[0].step + 1); // by its insertion (events a step causes carry step + 1)
  }
  for (const AuditRow &r : inserted)
  {
    if (identityOf(r) != kP)
    {
      CHECK(r.serial != inserted[0].serial); // fresh candidates, never the dropped members
    }
  }
  CHECK(sched.stats().groupDropped == 2);
  CHECK(isNode(sched.input(), m2) && isNode(sched.input(), m3));
}

// Ear collapse: the flat ear is a live candidate when an independent coarse-face candidate wins. The
// coarse insertion legalizes the chord and rewrites the ear's slot; the ear candidate is Invalidated and
// never fires, although nothing but its owner version changed about its point.
LL_TEST(insert_scheduler_ear_collapses_under_a_coarse_insertion)
{
  const SparseChart chart = earCollapseChart();
  const CdtInput in = cdtInputFromChart(chart);
  const EarFixture fix = locateEar(LiveCdt(in));
  REQUIRE(fix.ear >= 0 && fix.chordFace >= 0);
  ChartEvidence evidence(chart, in, SchedulerParams{});
  std::vector<EvidenceSource> sources{winningChordSource(fix.chordFace)};
  for (const EvidenceSource &s : evidence.sources())
  {
    sources.push_back(s);
  }
  SchedulerParams params;
  params.budget = 3;
  InsertScheduler sched(in, sources, chart, params);
  std::optional<AuditRow> earRow;
  for (const AuditRow &r : rowsOf(sched.audit(), AuditEvent::Generated))
  {
    if (r.kind == InsertKind::FlatEar)
    {
      earRow = r;
    }
  }
  REQUIRE(earRow.has_value()); // the ear is a live candidate before anything is inserted
  const Point earPoint = identityOf(*earRow);

  const auto winner = sched.next(); // the independent coarse face outranks the ear
  REQUIRE(winner.has_value() && winner->owner == fix.chordFace);
  sched.insert(*winner);
  bool earInvalidated = false;
  for (const AuditRow &r : rowsOf(sched.audit(), AuditEvent::Invalidated))
  {
    earInvalidated = earInvalidated || (r.serial == earRow->serial && r.step == 1); // by the first insertion
  }
  CHECK(earInvalidated);
  CHECK(sched.mesh().version(fix.ear) == 1); // the flip rewrote the ear's slot
  CHECK(!flatFace(sched.mesh().faceP1(fix.ear)));
  CHECK(faceContaining(sched.mesh(), earPoint) >= 0); // its point still lies inside a live face

  sched.run(); // the loop goes on: the stale ear must never fire
  CHECK(sched.stats().inserted == 3);
  CHECK(sched.stats().insertedEars == 0);
  CHECK(!isNode(sched.input(), earPoint));
  const CdtLegality legal = cdtLegality(sched.tin().ct);
  CHECK(legal.inverted == 0 && legal.badIncidence == 0 && legal.nonDelaunay == 0 && legal.missingConstraints == 0);
}

// Determinism: identical input gives byte-identical insertion order, coordinates, heights and final TIN.

bool sameAudit(const std::vector<AuditRow> &a, const std::vector<AuditRow> &b)
{
  if (a.size() != b.size())
  {
    return false;
  }
  for (std::size_t i = 0; i < a.size(); ++i)
  {
    const AuditRow &x = a[i];
    const AuditRow &y = b[i];
    if (x.step != y.step || x.serial != y.serial || x.kind != y.kind || x.owner != y.owner ||
        x.ownerVersion != y.ownerVersion || x.x != y.x || x.y != y.y || x.z != y.z || x.bracketLo != y.bracketLo ||
        x.bracketHi != y.bracketHi || x.benefitM != y.benefitM || x.stripWarpedHeight != y.stripWarpedHeight ||
        x.priority != y.priority || x.meanEdgeM != y.meanEdgeM || x.targetM != y.targetM || x.event != y.event ||
        x.reason != y.reason || x.link != y.link)
    {
      return false;
    }
  }
  return true;
}

bool sameMesh(const LiveCdt &a, const LiveCdt &b)
{
  if (a.faceCount() != b.faceCount() || a.vertexCount() != b.vertexCount())
  {
    return false;
  }
  for (int f = 0; f < a.faceCount(); ++f)
  {
    const Triangle x = a.face(f);
    const Triangle y = b.face(f);
    if (x.a != y.a || x.b != y.b || x.c != y.c || a.version(f) != b.version(f))
    {
      return false;
    }
  }
  return true;
}

std::unique_ptr<InsertScheduler> runChart(const SparseChart &chart, int budget)
{
  const CdtInput in = cdtInputFromChart(chart);
  ChartEvidence evidence(chart, in, SchedulerParams{});
  SchedulerParams params;
  params.budget = budget;
  return std::make_unique<InsertScheduler>(in, evidence.sources(), chart, params);
}

LL_TEST(insert_scheduler_deterministic)
{
  const SparseChart real = readChart(std::string(LEADLINE_FIXTURES_DIR) + "/real/enc_us5ny1cm_sub.chart");
  const SparseChart ear = earCollapseChart();
  const std::vector<const SparseChart *> charts{&real, &ear};
  for (const SparseChart *chart : charts)
  {
    std::unique_ptr<InsertScheduler> a = runChart(*chart, 60);
    std::unique_ptr<InsertScheduler> b = runChart(*chart, 60);
    a->run();
    b->run();
    CHECK(a->stats().inserted >= 1);
    CHECK(sameAudit(a->audit(), b->audit()));
    CHECK(a->input().nodes == b->input().nodes && a->input().depth == b->input().depth);
    CHECK(sameMesh(a->mesh(), b->mesh()));
  }
}

// Invariants on real data: originals exact, every inserted height inside its bracket, no inverted
// triangle, constraints untouched, the mesh a constrained Delaunay triangulation, and the product's
// isobath invariants (#151) on the refined surface.

void checkOriginalsExact(const InsertScheduler &sched, const CdtInput &in)
{
  const CdtInput out = sched.input();
  for (std::size_t i = 0; i < in.nodes.size(); ++i)
  {
    if (out.nodes[i] != in.nodes[i] || out.depth[i] != in.depth[i])
    {
      CHECK(false);
      return;
    }
  }
  CHECK(out.nodes.size() == in.nodes.size() + static_cast<std::size_t>(sched.stats().inserted));
}

void checkBrackets(const std::vector<AuditRow> &audit)
{
  for (const AuditRow &r : rowsOf(audit, AuditEvent::Inserted))
  {
    CHECK(r.z >= r.bracketLo && r.z <= r.bracketHi);
  }
}

void checkTopology(const InsertScheduler &sched, const CdtInput &in)
{
  const TinField tin = sched.tin();
  const CdtLegality legal = cdtLegality(tin.ct);
  CHECK(legal.inverted == 0 && legal.badIncidence == 0 && legal.nonDelaunay == 0 && legal.missingConstraints == 0);
  const ConstrainedTriangulation base = delaunayConstrained(in.nodes, in.constraints);
  CHECK(constraintEdges(tin.ct) == constraintEdges(base));
}

LL_TEST(insert_scheduler_invariants_hold_on_real_chart)
{
  const SparseChart chart = readChart(std::string(LEADLINE_FIXTURES_DIR) + "/real/enc_us5ny1cm_sub.chart");
  const CdtInput in = cdtInputFromChart(chart);
  std::unique_ptr<InsertScheduler> sched = runChart(chart, 150);
  sched->run();
  REQUIRE(sched->stats().inserted > 50);
  checkOriginalsExact(*sched, in);
  checkBrackets(sched->audit());
  checkTopology(*sched, in);
  const TinField tin = sched->tin();
  const std::vector<double> levels = densifiedLevels(chart, DensifyParams{});
  const std::vector<IsoLevel> isos =
      densifyAdaptive(tin, chart.scaleX, DensifyParams{}, levels, landFaceMask(tin, chart));
  const IsobathInvariantStats iso = checkIsobathInvariants(tin, chart, isos);
  CHECK(iso.danglingInteriorEnds == 0);
  CHECK(iso.isobathOnLand == 0);
}

// The `densify` default (DECISIONS 2026-12-04): the canonical pipeline puts its insertions on the
// chart's own mesh. Originals keep exact coordinates and the depths the naive build gives them, and
// the isobaths pass the #151 invariants. Budget 0 is the naive mesh without a point added.
LL_TEST(densify_canonical_is_the_chart_plus_insertions)
{
  const SparseChart chart = readChart(std::string(LEADLINE_FIXTURES_DIR) + "/real/enc_us5ny1cm_sub.chart");
  CdtInput naive = cdtInputFromChart(chart);
  CanonicalSurface surface;
  const std::vector<IsoLevel> isos = densifyChartCanonical(chart, DensifyParams{}, true, surface);
  CHECK(surface.originalNodeCount == static_cast<int>(naive.nodes.size()));
  CHECK(surface.stats.inserted > 50);
  CHECK(surface.stats.insertedCoarse + surface.stats.insertedEars + surface.stats.insertedPockets ==
        surface.stats.inserted);
  CHECK(static_cast<int>(surface.input.nodes.size()) == surface.originalNodeCount + surface.stats.inserted);
  int coarseEvidence = 0;
  int deanEvidence = 0;
  int stripEvidence = 0;
  int pocketEvidence = 0;
  int unclassified = 0;
  for (std::size_t i = static_cast<std::size_t>(surface.originalNodeCount); i < surface.heightEvidence.size(); ++i)
  {
    coarseEvidence += (surface.heightEvidence[i] & height_evidence::kCoarseP1) != 0 ? 1 : 0;
    deanEvidence += (surface.heightEvidence[i] & height_evidence::kDeanStripProfile) != 0 ? 1 : 0;
    stripEvidence += (surface.heightEvidence[i] & height_evidence::kHormannStrip) != 0 ? 1 : 0;
    pocketEvidence += (surface.heightEvidence[i] & height_evidence::kClosedContourDerivative) != 0 ? 1 : 0;
    unclassified += surface.heightEvidence[i] == 0 ? 1 : 0;
  }
  CHECK(deanEvidence > 0);
  CHECK(coarseEvidence + deanEvidence == surface.stats.insertedCoarse);
  CHECK(stripEvidence == surface.stats.insertedEars);
  CHECK(pocketEvidence == surface.stats.insertedPockets);
  CHECK(unclassified == 0);
  CHECK(std::equal(naive.nodes.begin(), naive.nodes.end(), surface.input.nodes.begin()));
  CHECK(std::equal(naive.depth.begin(), naive.depth.end(), surface.input.depth.begin()));
  const IsobathInvariantStats iso = checkIsobathInvariants(surface.tin, chart, isos);
  CHECK(iso.danglingInteriorEnds == 0);
  CHECK(iso.isobathOnLand == 0);
  SchedulerParams none;
  none.budget = 0;
  const CanonicalSurface raw = buildCanonicalSurface(chart, none);
  CHECK(raw.stats.inserted == 0);
  CHECK(raw.input.nodes == naive.nodes && raw.input.depth == naive.depth);
}

// #154 evidence filter: the corpus ablations route through ONE surface builder. Filtering to one
// source must leave the other source's counter at zero, and both filters keep the original nodes.
LL_TEST(densify_canonical_evidence_filter_selects_one_source)
{
  const SparseChart chart = readChart(std::string(LEADLINE_FIXTURES_DIR) + "/real/enc_us5ny1cm_sub.chart");
  SchedulerParams ears;
  ears.earsOnly = true;
  const CanonicalSurface earSurface = buildCanonicalSurface(chart, ears);
  CHECK(earSurface.stats.insertedCoarse == 0); // this fixture's budget goes to coarse faces, not ears
  CHECK(earSurface.stats.inserted == earSurface.stats.insertedEars);
  SchedulerParams coarse;
  coarse.coarseOnly = true;
  const CanonicalSurface coarseSurface = buildCanonicalSurface(chart, coarse);
  CHECK(coarseSurface.stats.insertedCoarse > 0);
  CHECK(coarseSurface.stats.insertedEars == 0);
  CHECK(earSurface.originalNodeCount == coarseSurface.originalNodeCount);
  // The probe mesh is the scheduler's own TIN, not a rebuild of the densified input.
  const Stage4Mesh mesh = canonicalMesh(chart, earSurface);
  CHECK(mesh.tin.ct.mesh.vertices == earSurface.tin.ct.mesh.vertices);
  CHECK(mesh.tin.depth == earSurface.tin.depth);
  CHECK(mesh.quant.scaleX() == chart.scaleX);
}

// #141/#153 regression: the left-edge chain runs outside the scalloped hull of the scale-1 mesh. The
// shared batch constraint phase must rescue or reject it in bounded memory; LiveCdt inherits that path.
LL_TEST(live_cdt_hull_chain_construction_is_bounded)
{
  const CdtInput in = hullChainInput();
  REQUIRE(in.nodes.size() == 2000);
  REQUIRE(in.constraints.size() == 30);
  REQUIRE(in.constraints.front().u == 945);
  REQUIRE(in.constraints.front().v == 1139);
  const ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
  CHECK(ct.mesh.triangles.size() == 3978); // full hull: 2n-2-h for n=2000, h=20
  CHECK(ct.constrained.size() == in.constraints.size());
  const CdtLegality batch = cdtLegality(ct);
  CHECK(batch.inverted == 0 && batch.badIncidence == 0 && batch.nonDelaunay == 0 && batch.missingConstraints == 0);
  LiveCdt mesh(in);
  CHECK(mesh.faceCount() == static_cast<int>(ct.mesh.triangles.size()));
  const CdtLegality live = legalityOf(mesh);
  CHECK(live.inverted == 0 && live.badIncidence == 0 && live.nonDelaunay == 0 && live.missingConstraints == 0);
}

// LiveCdt: random centroid insertions under one constraint family keep the mesh a constrained Delaunay
// triangulation — every free interior edge locally Delaunay, incidence exact, constraints in place.
LL_TEST(live_cdt_stays_constrained_delaunay)
{
  std::mt19937_64 rng(153u);
  CdtInput in = randomInput(rng);
  LiveCdt mesh(in);
  const CdtLegality start = legalityOf(mesh);
  CHECK(start.inverted == 0 && start.badIncidence == 0 && start.nonDelaunay == 0 && start.missingConstraints == 0);
  int inserted = 0;
  for (int round = 0; round < 8; ++round)
  {
    inserted += insertRandomly(mesh, rng, 60);
    const CdtLegality legal = legalityOf(mesh);
    if (legal.inverted != 0 || legal.badIncidence != 0 || legal.nonDelaunay != 0 || legal.missingConstraints != 0)
    {
      CHECK(false);
      return;
    }
  }
  CHECK(inserted > 470); // degenerate picks (collinear integer centroid) are rare
  CHECK(mesh.vertexCount() == static_cast<int>(in.nodes.size()) + inserted);
}

LL_TEST(live_cdt_matches_rebuild_in_the_interior)
{
  std::mt19937_64 rng(153u);
  CdtInput in = randomInput(rng);
  LiveCdt mesh(in);
  insertRandomly(mesh, rng, 400);
  const CdtInput full = mesh.input();
  const ConstrainedTriangulation rebuild = delaunayConstrained(full.nodes, full.constraints);
  const ConstrainedTriangulation live = mesh.snapshot().ct;
  std::set<int> band = hullBand(live);
  band.merge(hullBand(rebuild));
  CHECK(interiorFaces(live, band) == interiorFaces(rebuild, band));
  CHECK(constraintEdges(live) == constraintEdges(rebuild));
}

LL_TEST(strip_power_warp_interpolates_evidence_positions_monotonically)
{
  StripPowerCal cal;
  cal.medianLogP = 0.0;
  cal.samples.push_back(PowerSample{0.0, 0.0, 0.0, 0.25, 0.45});
  cal.samples.push_back(PowerSample{100.0, 0.0, 0.0, 0.75, 0.55});
  SchedulerParams params;
  params.profileWarp = true;
  const StripPowerQuery query{50.0, 0.0, 0.6, 200.0, 10.0, 10.0, 20.0};
  const StripWarpResult out = stripPowerWarpAt(cal, query, params);
  CHECK(out.controls == 2);
  CHECK(out.conflicts == 0);
  CHECK(out.warped);
  CHECK(std::abs(out.r - 0.52) < 1e-12);
  CHECK(std::abs(out.z - 15.2) < 1e-9);
  SchedulerParams off;
  const StripWarpResult unwarped = stripPowerWarpAt(cal, query, off);
  CHECK(!unwarped.warped);
  CHECK(std::abs(unwarped.z - 16.0) < 1e-9);
}

LL_TEST(strip_power_warp_rejects_farther_ordering_conflicts)
{
  StripPowerCal cal;
  cal.medianLogP = 0.0;
  cal.samples.push_back(PowerSample{0.0, 0.0, 0.0, 0.20, 0.60});  // near control: deep relatively landward
  cal.samples.push_back(PowerSample{30.0, 0.0, 0.0, 0.80, 0.40}); // farther control reverses the ordering
  SchedulerParams params;
  params.profileWarp = true;
  const StripPowerQuery query{0.0, 0.0, 0.5, 100.0, 10.0, 10.0, 20.0};
  const StripWarpResult out = stripPowerWarpAt(cal, query, params);
  CHECK(out.controls == 1);
  CHECK(out.conflicts == 1);
  CHECK(out.warped);
  CHECK(std::abs(out.r - 0.75) < 1e-12);
  CHECK(std::abs(out.z - 17.5) < 1e-9);
}

LL_TEST(insert_scheduler_profile_spanning_invariants_and_determinism)
{
  const SparseChart chart = readChart(std::string(LEADLINE_FIXTURES_DIR) + "/real/enc_us5ny1cm_sub.chart");
  SchedulerParams p;
  p.budget = 200;
  p.profileSpanning = true;
  const CanonicalSurface a = buildCanonicalSurface(chart, p);
  const CanonicalSurface b = buildCanonicalSurface(chart, p);
  REQUIRE(a.stats.inserted > 50);
  CHECK(a.input.nodes == b.input.nodes);
  CHECK(a.input.depth == b.input.depth);
  const CdtLegality legal = cdtLegality(a.tin.ct);
  CHECK(legal.inverted == 0 && legal.badIncidence == 0 && legal.nonDelaunay == 0 && legal.missingConstraints == 0);
  const std::vector<double> levels = densifiedLevels(chart, DensifyParams{});
  const std::vector<IsoLevel> isos =
      densifyAdaptive(a.tin, chart.scaleX, DensifyParams{}, levels, landFaceMask(a.tin, chart));
  const IsobathInvariantStats iso = checkIsobathInvariants(a.tin, chart, isos);
  CHECK(iso.danglingInteriorEnds == 0);
  CHECK(iso.isobathOnLand == 0);
}

LL_TEST(land_query_matches_linear_scan_on_boundaries_holes_and_duplicate_segments)
{
  LandArea area = subdividedRect(0, -1000, 100, 1000, 10); // 420 vertical/horizontal pieces
  const LandArea hole = subdividedRect(20, -20, 40, 20, 5);
  area.boundary.insert(area.boundary.end(), hole.boundary.begin(), hole.boundary.end());
  area.boundary.push_back(area.boundary.front()); // duplicate segments stay input-order parity events
  const std::vector<LandArea> land{area};
  const LandQuery indexed(land);
  for (int x = -10; x <= 110; x += 5)
  {
    for (int y = -1010; y <= 1010; y += 37)
    {
      CHECK(indexed.contains(static_cast<double>(x), static_cast<double>(y)) ==
            pointInLand(land, static_cast<double>(x), static_cast<double>(y)));
    }
  }
  const std::vector<std::array<double, 2>> probes{{0.0, 0.0},      {100.0, 0.0},  {0.0, -1000.0},
                                                  {100.0, 1000.0}, {30.0, 0.0},   {30.0, -20.0},
                                                  {50.0, 0.0},     {10.0, 500.0}, {101.0, 500.0}};
  for (const std::array<double, 2> &p : probes)
  {
    CHECK(indexed.contains(p[0], p[1]) == pointInLand(land, p[0], p[1]));
  }
  CHECK(indexed.contains(30.0, 0.0) == false); // the even-odd hole is water in both implementations
  const std::vector<LandArea> empty;
  CHECK(!LandQuery(empty).contains(0.0, 0.0));
}

LL_TEST(insert_scheduler_uses_indexed_land_rejection)
{
  SparseChart chart = blankChart();
  chart.land.push_back(subdividedRect(-10, -10, 210, 130, 10)); // covers both scripted candidates
  InsertScheduler sched(quadInput(), {scriptedSource(quadScript())}, chart, SchedulerParams{});
  const std::size_t landReject = static_cast<std::size_t>(RejectReason::Land);
  CHECK(sched.stats().rejected[landReject] == 2);
  CHECK(sched.stats().generated == 0);
  CHECK(!sched.next().has_value());
}

// #204 budget fairness: a face whose height evidence is neutral carries benefit 0 and used to rank behind
// every positive-benefit candidate on the chart. The need term ranks it by the isobath length its own face
// cannot resolve, so it can fire; with the term off (the frozen default) the ordering is unchanged.
LL_TEST(insert_scheduler_need_gain_unstarves_a_zero_benefit_face)
{
  std::vector<Scripted> script;
  Scripted earLike;
  earLike.p = kP;
  earLike.z = 13.0;
  earLike.benefitM = 10.0; // positive height evidence, tiny face: no unresolved length
  earLike.meanEdgeM = 100.0;
  earLike.targetM = 100.0;
  Scripted shelfFace;
  shelfFace.p = kQ;
  shelfFace.z = 20.0;
  shelfFace.benefitM = 0.0; // sounded plateau: the strip profile collapses onto P1
  shelfFace.meanEdgeM = 1300.0;
  shelfFace.targetM = 1000.0;
  script = {earLike, shelfFace};

  SchedulerParams frozen;
  frozen.budget = 1;
  InsertScheduler defaultRun(quadInput(), {scriptedSource(script)}, blankChart(), frozen);
  defaultRun.run();
  const std::vector<AuditRow> firstDefault = rowsOf(defaultRun.audit(), AuditEvent::Inserted);
  REQUIRE(firstDefault.size() == 1);
  CHECK(identityOf(firstDefault[0]) == kP); // defect-only: the ear wins, the shelf face never fires
  CHECK(defaultRun.stats().insertedNeed == 0);

  SchedulerParams need = frozen;
  need.needGain = 1.0;
  InsertScheduler needRun(quadInput(), {scriptedSource(script)}, blankChart(), need);
  needRun.run();
  const std::vector<AuditRow> firstNeed = rowsOf(needRun.audit(), AuditEvent::Inserted);
  REQUIRE(firstNeed.size() == 1);
  CHECK(identityOf(firstNeed[0]) == kQ); // 300 m unresolved isobath beats a 10 m measured defect
  CHECK(firstNeed[0].benefitM == 0.0);
  CHECK(std::abs(firstNeed[0].rank - 300.0) < 1e-9);
  CHECK(needRun.stats().insertedNeed == 1);

  // The gain is the exchange rate, not a switch: below 10/300 the measured defect still wins.
  SchedulerParams weak = frozen;
  weak.needGain = 0.01;
  InsertScheduler weakRun(quadInput(), {scriptedSource(script)}, blankChart(), weak);
  weakRun.run();
  const std::vector<AuditRow> firstWeak = rowsOf(weakRun.audit(), AuditEvent::Inserted);
  REQUIRE(firstWeak.size() == 1);
  CHECK(identityOf(firstWeak[0]) == kP);
}

// #228 experimental placement laws: deterministic, originals exact, brackets and constraints kept,
// and the product isobath invariants (#151) hold on the refined surface for all three opt-in modes.
LL_TEST(insert_scheduler_placement_laws_deterministic_and_invariant)
{
  const SparseChart chart = readChart(std::string(LEADLINE_FIXTURES_DIR) + "/real/enc_us5ny1cm_sub.chart");
  const CdtInput in = cdtInputFromChart(chart);
  const std::vector<double> levels = densifiedLevels(chart, DensifyParams{});
  for (const int law : {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13})
  {
    const auto run = [&]()
    {
      SchedulerParams params;
      params.budget = 80;
      params.placementLaw = law;
      ChartEvidence evidence(chart, in, params);
      return std::make_unique<InsertScheduler>(in, evidence.sources(), chart, params);
    };
    std::unique_ptr<InsertScheduler> a = run();
    std::unique_ptr<InsertScheduler> b = run();
    a->run();
    b->run();
    CHECK(a->stats().inserted >= 1);
    CHECK(sameAudit(a->audit(), b->audit()));
    CHECK(a->input().nodes == b->input().nodes && a->input().depth == b->input().depth);
    CHECK(sameMesh(a->mesh(), b->mesh()));
    checkOriginalsExact(*a, in);
    checkBrackets(a->audit());
    checkTopology(*a, in);
    const TinField tin = a->tin();
    const std::vector<IsoLevel> isos =
        densifyAdaptive(tin, chart.scaleX, DensifyParams{}, levels, landFaceMask(tin, chart));
    const IsobathInvariantStats iso = checkIsobathInvariants(tin, chart, isos);
    CHECK(iso.danglingInteriorEnds == 0);
    CHECK(iso.isobathOnLand == 0);
    // The default mode must be untouched by the new fields.
    SchedulerParams off;
    off.budget = 80;
    ChartEvidence offEvidence(chart, in, off);
    InsertScheduler frozen(in, offEvidence.sources(), chart, off);
    frozen.run();
    CHECK(frozen.stats().inserted >= 1);
  }
}

// --- #228 audited controls: P1-barycentric invariance and a positive non-barycentric move ---------
//
// The control chart has two straight parallel contour edges and is geometrically planar (z depends
// only on y). Every vertex a P1 interpolation can insert lies in that plane, so moving the point inside
// its selected face changes triangulation but not the level set. The curved upper contour makes the
// original faces non-coplanar; with the sounding-calibrated strip profile enabled, the moved point
// carries a different height and the reconstructed isobath must move.
// Rectangular 100 x 200 m coarse faces: mode-5 cavity points sit near an edge or corner and create a
// near-degenerate child (min angle well below the law bound); the mode-6 guard must keep the centroid.
SparseChart placementLawGuardChart()
{
  SparseChart chart;
  chart.scaleX = 1.0;
  chart.scaleY = 1.0;
  Contour shallow;
  shallow.level = 10.0;
  for (int x = 0; x < 1000; x += 100)
  {
    shallow.segments.push_back(Segment{Point{x, 0}, Point{x + 100, 0}});
  }
  Contour deep;
  deep.level = 20.0;
  for (int x = 0; x < 1000; x += 100)
  {
    deep.segments.push_back(Segment{Point{x, 200}, Point{x + 100, 200}});
  }
  chart.contours = {shallow, deep};
  return chart;
}

void lawChildAngles(const Point &p, const P1Triangle &tri, double &minAngle, double &maxAngle)
{
  const auto angle = [](double u, double v, double opp)
  {
    const double c = std::clamp((u * u + v * v - opp * opp) / (2.0 * u * v), -1.0, 1.0);
    return std::acos(c) * (180.0 / 3.14159265358979323846);
  };
  double mn = 180.0;
  double mx = 0.0;
  const Point vs[3] = {tri.a, tri.b, tri.c};
  for (int k = 0; k < 3; ++k)
  {
    const Point &a = vs[k];
    const Point &b = vs[(k + 1) % 3];
    const double pa = std::hypot(static_cast<double>(p.x - a.x), static_cast<double>(p.y - a.y));
    const double pb = std::hypot(static_cast<double>(p.x - b.x), static_cast<double>(p.y - b.y));
    const double ab = std::hypot(static_cast<double>(b.x - a.x), static_cast<double>(b.y - a.y));
    const double a0 = angle(pa, pb, ab);
    const double a1 = angle(pa, ab, pb);
    const double a2 = angle(pb, ab, pa);
    mn = std::min({mn, a0, a1, a2});
    mx = std::max({mx, a0, a1, a2});
  }
  minAngle = mn;
  maxAngle = mx;
}

LL_TEST(insert_scheduler_mode7_guard_rejects_sliver_law_point_keeps_centroid)
{
  const SparseChart chart = placementLawGuardChart();
  const CdtInput in = cdtInputFromChart(chart);
  const LiveCdt live(in);
  SchedulerParams base;
  base.budget = 100;
  base.coarseOnly = true;
  base.localRelax = false;
  base.profileSpanning = false;
  SchedulerParams p5 = base;
  p5.placementLaw = 5;
  SchedulerParams p7 = base;
  p7.placementLaw = 7;
  ChartEvidence e5(chart, in, p5);
  ChartEvidence e7(chart, in, p7);
  const std::vector<EvidenceSource> s5 = e5.sources();
  const std::vector<EvidenceSource> s7 = e7.sources();
  int moved = 0;
  bool centroidKept = true;
  bool guardRejectedWorseShape = true;
  bool lawHadSliverChild = false;
  for (int f = 0; f < live.faceCount(); ++f)
  {
    const Proposal a = s5.back().propose(live, f, acceptAll);
    const Proposal b = s7.back().propose(live, f, acceptAll);
    if (!a.candidate.has_value() || !b.candidate.has_value())
    {
      continue;
    }
    const P1Triangle tri = live.faceP1(f);
    const Point cen = centroid(tri);
    if (a.candidate->point.p == cen)
    {
      continue;
    }
    ++moved;
    centroidKept = centroidKept && b.candidate->point.p == cen;
    double lmin = 0.0, lmax = 0.0, cmin = 0.0, cmax = 0.0;
    lawChildAngles(a.candidate->point.p, tri, lmin, lmax);
    lawChildAngles(cen, tri, cmin, cmax);
    const bool worse = lmin < cmin - 1e-9 || lmax > cmax + 1e-9 || lmin < 20.0 || lmax > 140.0;
    guardRejectedWorseShape = guardRejectedWorseShape && worse;
    lawHadSliverChild = lawHadSliverChild || lmin < 20.0;
  }
  CHECK(moved >= 1);
  CHECK(centroidKept);
  CHECK(guardRejectedWorseShape);
  CHECK(lawHadSliverChild);
}

// #228 mode 8 parity synthetic face: one coarse triangle (0,0)-(100,0)-(20,100) with a second,
// non-coarse face across a constrained edge. The mode-7 law point differs from the centroid (37,30)
// versus (40,33), so a land polygon covering only the centroid or a spacing threshold between the two
// points isolates the scheduler admission gate.
SparseChart parityGateChart(bool withLand)
{
  SparseChart chart;
  chart.scaleX = 1.0;
  chart.scaleY = 1.0;
  Contour shallow;
  shallow.level = 10.0;
  shallow.segments.push_back(Segment{Point{-100, -100}, Point{100, -100}});
  Contour deep;
  deep.level = 20.0;
  deep.segments.push_back(Segment{Point{-100, 100}, Point{100, 100}});
  chart.contours = {shallow, deep};
  if (withLand)
  {
    chart.land.push_back(LandArea{{Segment{Point{39, 32}, Point{41, 32}}, Segment{Point{41, 32}, Point{41, 34}},
                                   Segment{Point{41, 34}, Point{39, 34}}, Segment{Point{39, 34}, Point{39, 32}}}});
  }
  return chart;
}

CdtInput parityGateInput()
{
  CdtInput in;
  in.nodes = {Point{0, 0}, Point{100, 0}, Point{20, 100}, Point{68, 56}};
  in.depth = {10.0, 10.0, 20.0, 40.0};
  in.wallNode = {false, false, false, false};
  in.constraints.push_back(ConstraintSegment{1, 2, false});
  return in;
}

SchedulerParams parityGateParams(int law, double spacingWidthFactor)
{
  SchedulerParams params;
  params.budget = 1;
  params.coarseOnly = true;
  params.profileSpanning = false;
  params.localRelax = false;
  params.placementLaw = law;
  params.targetLinkFactor = 0.0;
  params.targetWidthFactor = 0.0;
  params.spacingWidthFactor = spacingWidthFactor;
  params.spacingLinkFactor = 0.0;
  return params;
}

LL_TEST(insert_scheduler_mode8_admissibility_parity_land)
{
  const SparseChart chart = parityGateChart(true);
  const CdtInput in = parityGateInput();
  const std::size_t land = static_cast<std::size_t>(RejectReason::Land);
  std::array<SchedulerStats, 3> stats{};
  std::array<std::vector<AuditRow>, 3> audits;
  for (int k = 0; k < 3; ++k)
  {
    SchedulerParams params = parityGateParams(k == 0 ? 0 : (k == 1 ? 7 : 8), 0.0);
    ChartEvidence evidence(chart, in, params);
    InsertScheduler sched(in, evidence.sources(), chart, params);
    sched.run();
    stats[static_cast<std::size_t>(k)] = sched.stats();
    audits[static_cast<std::size_t>(k)] = sched.audit();
  }
  const std::vector<AuditRow> refInserted = rowsOf(audits[0], AuditEvent::Inserted);
  const std::vector<AuditRow> lawInserted = rowsOf(audits[1], AuditEvent::Inserted);
  const std::vector<AuditRow> parityInserted = rowsOf(audits[2], AuditEvent::Inserted);
  REQUIRE(refInserted.empty());
  REQUIRE(lawInserted.size() == 1);
  CHECK(parityInserted.empty());
  CHECK(stats[0].rejected[land] == 1);
  CHECK(stats[2].rejected[land] == stats[0].rejected[land]);
  CHECK(stats[1].rejected[land] == 0);
  CHECK(lawInserted[0].x == 37 && lawInserted[0].y == 30);
  CHECK(sameAudit(audits[2], audits[0]));
}

LL_TEST(insert_scheduler_mode8_admissibility_parity_spacing)
{
  const SparseChart chart = parityGateChart(false);
  const CdtInput in = parityGateInput();
  const std::size_t spacing = static_cast<std::size_t>(RejectReason::Spacing);
  std::array<SchedulerStats, 3> stats{};
  std::array<std::vector<AuditRow>, 3> audits;
  for (int k = 0; k < 3; ++k)
  {
    SchedulerParams params = parityGateParams(k == 0 ? 0 : (k == 1 ? 7 : 8), 0.20);
    ChartEvidence evidence(chart, in, params);
    InsertScheduler sched(in, evidence.sources(), chart, params);
    sched.run();
    stats[static_cast<std::size_t>(k)] = sched.stats();
    audits[static_cast<std::size_t>(k)] = sched.audit();
  }
  const std::vector<AuditRow> refInserted = rowsOf(audits[0], AuditEvent::Inserted);
  const std::vector<AuditRow> lawInserted = rowsOf(audits[1], AuditEvent::Inserted);
  const std::vector<AuditRow> parityInserted = rowsOf(audits[2], AuditEvent::Inserted);
  REQUIRE(refInserted.empty());
  REQUIRE(lawInserted.size() == 1);
  CHECK(parityInserted.empty());
  CHECK(stats[0].rejected[spacing] >= 1);
  CHECK(stats[2].rejected[spacing] == stats[0].rejected[spacing]);
  CHECK(stats[1].inserted == 1);
  CHECK(lawInserted[0].x == 37 && lawInserted[0].y == 30);
  CHECK(sameAudit(audits[2], audits[0]));
}

// Geometry and bracket refusals also reach the mode-8 parity branch even though the product
// coarse-face path makes a proposed centroid strictly interior and clamps its height into its bracket
// before the scheduler sees it. The custom gate returns those reasons for the centroid candidate only;
// mode 8 must keep the exact mode-0 centroid candidate while mode 7 still moves.
LL_TEST(insert_scheduler_mode8_gate_reasons_geometry_and_bracket_keep_centroid)
{
  const SparseChart chart = parityGateChart(false);
  const CdtInput in = parityGateInput();
  const LiveCdt live(in);
  SchedulerParams p0 = parityGateParams(0, 0.0);
  SchedulerParams p7 = parityGateParams(7, 0.0);
  SchedulerParams p8 = parityGateParams(8, 0.0);
  ChartEvidence e0(chart, in, p0);
  ChartEvidence e7(chart, in, p7);
  ChartEvidence e8(chart, in, p8);
  const EvidenceSource s0 = e0.sources().back();
  const EvidenceSource s7 = e7.sources().back();
  const EvidenceSource s8 = e8.sources().back();
  int movedFaces = 0;
  for (int f = 0; f < live.faceCount(); ++f)
  {
    const Proposal ref = s0.propose(live, f, acceptAll);
    const Proposal law = s7.propose(live, f, acceptAll);
    if (!ref.candidate.has_value() || !law.candidate.has_value() || law.candidate->point.p == ref.candidate->point.p)
    {
      continue;
    }
    ++movedFaces;
    const Point cen = ref.candidate->point.p;
    for (const RejectReason reason : {RejectReason::Geometry, RejectReason::Bracket})
    {
      const CandidateGate gate = [&cen, reason](const InsertCandidate &cand)
      { return cand.point.p == cen ? reason : RejectReason::None; };
      const Proposal kept = s8.propose(live, f, gate);
      const Proposal moved = s7.propose(live, f, gate);
      REQUIRE(kept.candidate.has_value());
      REQUIRE(moved.candidate.has_value());
      CHECK(kept.candidate->point.p == cen);
      CHECK(moved.candidate->point.p != cen);
      CHECK(kept.candidate->point.p == ref.candidate->point.p);
      CHECK(kept.candidate->point.z == ref.candidate->point.z);
      CHECK(kept.candidate->priority == ref.candidate->priority);
      CHECK(kept.candidate->targetM == ref.candidate->targetM);
      CHECK(kept.candidate->spacingM == ref.candidate->spacingM);
      CHECK(kept.candidate->benefitM == ref.candidate->benefitM);
      CHECK(kept.candidate->bracketLo == ref.candidate->bracketLo);
      CHECK(kept.candidate->bracketHi == ref.candidate->bracketHi);
    }
  }
  CHECK(movedFaces == 1);
}

// Curved strip profile for the mode-9 height-sampling guard: two rungs at y = 0 and a bent deep
// rung, so the Hormann profile is nonlinear across the faces and two interior points of one face
// have different split interpolation errors. Amp/shift select a deterministic chart family.
SparseChart placementLawCurvedProfileChart(double amp, double shift)
{
  SparseChart chart;
  chart.scaleX = 1.0;
  chart.scaleY = 1.0;
  Contour shallow;
  shallow.level = 10.0;
  for (int x = -400; x < 1400; x += 100)
  {
    shallow.segments.push_back(Segment{Point{x, 0}, Point{x + 100, 0}});
  }
  Contour deep;
  deep.level = 20.0;
  const Point bend[] = {Point{-400, 1000 + static_cast<int>(shift)},
                        Point{0, 1000 - static_cast<int>(amp)},
                        Point{300, 900},
                        Point{600, 1000 + static_cast<int>(amp)},
                        Point{1000, 1000},
                        Point{1400, 1000 + static_cast<int>(shift)}};
  for (std::size_t i = 0; i + 1 < 6; ++i)
  {
    deep.segments.push_back(Segment{bend[i], bend[i + 1]});
  }
  chart.contours = {shallow, deep};
  return chart;
}

SparseChart placementLawControlChart(bool curved)
{
  SparseChart chart;
  chart.scaleX = 1.0;
  chart.scaleY = 1.0;
  Contour shallow;
  shallow.level = 10.0;
  for (int x = 0; x < 1000; x += 100)
  {
    shallow.segments.push_back(Segment{Point{x, 0}, Point{x + 100, 0}});
  }
  Contour deep;
  deep.level = 20.0;
  if (!curved)
  {
    for (int x = 0; x < 1000; x += 100)
    {
      deep.segments.push_back(Segment{Point{x, 1000}, Point{x + 100, 1000}});
    }
  }
  else
  {
    const Point bend[] = {Point{0, 1000}, Point{300, 900}, Point{600, 1100}, Point{1000, 1000}};
    for (std::size_t i = 0; i + 1 < 4; ++i)
    {
      deep.segments.push_back(Segment{bend[i], bend[i + 1]});
    }
  }
  chart.contours = {shallow, deep};
  return chart;
}

std::set<std::pair<std::int64_t, std::int64_t>> insertedPointSet(const CanonicalSurface &surface)
{
  std::set<std::pair<std::int64_t, std::int64_t>> out;
  for (std::size_t i = static_cast<std::size_t>(surface.originalNodeCount); i < surface.input.nodes.size(); ++i)
  {
    out.insert({surface.input.nodes[i].x, surface.input.nodes[i].y});
  }
  return out;
}

double maxSurfaceDifference(const Stage4Mesh &a, const Stage4Mesh &b)
{
  double out = 0.0;
  for (int ix = 0; ix <= 20; ++ix)
  {
    for (int iy = 0; iy <= 20; ++iy)
    {
      const Point q{50 + 45 * ix, 100 + 40 * iy};
      const std::optional<double> za = sampleDepth(a.tin, a.dcel, q, 0);
      const std::optional<double> zb = sampleDepth(b.tin, b.dcel, q, 0);
      if (za.has_value() && zb.has_value())
      {
        out = std::max(out, std::abs(*za - *zb));
      }
    }
  }
  return out;
}

double maxIsoDistance(const IsoLevel &a, const IsoLevel &b)
{
  double out = 0.0;
  for (const IsoSeg &s : a.segs)
  {
    for (int k = 0; k <= 4; ++k)
    {
      const double t = static_cast<double>(k) / 4.0;
      const double x = s.ax + t * (s.bx - s.ax);
      const double y = s.ay + t * (s.by - s.ay);
      double best = 1e300;
      for (const IsoSeg &q : b.segs)
      {
        const double vx = q.bx - q.ax;
        const double vy = q.by - q.ay;
        const double wx = x - q.ax;
        const double wy = y - q.ay;
        const double l2 = vx * vx + vy * vy;
        const double u = l2 > 0.0 ? std::clamp((wx * vx + wy * vy) / l2, 0.0, 1.0) : 0.0;
        best = std::min(best, std::hypot(x - (q.ax + u * vx), y - (q.ay + u * vy)));
      }
      out = std::max(out, best);
    }
  }
  return out;
}

// #228 mode 9: the height-sampling guard rejects a law point whose split profile error or
// prediction residual is worse than the centroid's. On this chart mode 8 moves coarse points that
// pass the shape guard, while mode 9 keeps the centroid proposal on every face, so its audit is
// byte-for-byte the mode-0 audit.
LL_TEST(insert_scheduler_mode9_height_guard_rejects_worse_profile_point_keeps_centroid)
{
  const SparseChart chart = placementLawCurvedProfileChart(150.0, 50.0);
  const auto run = [&chart](int law)
  {
    SchedulerParams params;
    params.budget = 100;
    params.profileSpanning = false;
    params.coarseOnly = true;
    params.localRelax = false;
    params.placementLaw = law;
    return buildCanonicalSurface(chart, params);
  };
  const CanonicalSurface ref = run(0);
  const CanonicalSurface shape = run(8);
  const CanonicalSurface height = run(9);
  CHECK(ref.stats.inserted >= 1);
  CHECK(shape.stats.inserted >= 1);
  CHECK(insertedPointSet(shape) != insertedPointSet(ref));
  CHECK(height.stats.inserted == ref.stats.inserted);
  CHECK(insertedPointSet(height) == insertedPointSet(ref));
  CHECK(sameAudit(height.audit, ref.audit));
}

// #228 mode 11: a face near chart source data (within one contour link or one sounding spacing)
// keeps the mode-9 shape point, while a mid-strip face away from both keeps the mode-0 centroid. The
// two strips are the same triangle translated to y=0 and y=450 on a chart whose rungs are y=0 and
// y=1000; P1 depths match the linear profile so the mode-9 height guard is active and passes the
// near-source move. Adding two charted soundings near the far face makes it near-source too.
SparseChart placementLawSourceChart(bool withFarSoundings)
{
  SparseChart chart;
  chart.scaleX = 1.0;
  chart.scaleY = 1.0;
  Contour shallow;
  shallow.level = 10.0;
  Contour deep;
  deep.level = 20.0;
  for (int x = 0; x < 1000; x += 100)
  {
    shallow.segments.push_back(Segment{Point{x, 0}, Point{x + 100, 0}});
    deep.segments.push_back(Segment{Point{x, 1000}, Point{x + 100, 1000}});
  }
  chart.contours = {shallow, deep};
  if (withFarSoundings)
  {
    chart.soundings.push_back(Sounding{Point{20, 483}, 14.83, SoundingRole::Cartographic});
    chart.soundings.push_back(Sounding{Point{60, 483}, 14.83, SoundingRole::Cartographic});
  }
  return chart;
}

CdtInput placementLawSourceInput(int y0)
{
  CdtInput in;
  in.nodes = {Point{0, y0}, Point{100, y0}, Point{20, y0 + 100}};
  in.depth = {10.0 + 10.0 * y0 / 1000.0, 10.0 + 10.0 * y0 / 1000.0, 10.0 + 10.0 * (y0 + 100) / 1000.0};
  in.wallNode = {false, false, false};
  in.constraints.push_back(ConstraintSegment{0, 1, false});
  return in;
}

LL_TEST(insert_scheduler_mode11_near_source_moves_mid_strip_keeps_centroid)
{
  const SparseChart chart = placementLawSourceChart(false);
  const SchedulerParams base = []()
  {
    SchedulerParams params;
    params.coarseOnly = true;
    params.profileSpanning = false;
    params.localRelax = false;
    params.targetLinkFactor = 0.0;
    params.targetWidthFactor = 0.0;
    params.spacingWidthFactor = 0.0;
    params.spacingLinkFactor = 0.0;
    return params;
  }();
  for (const int y0 : {0, 450})
  {
    const CdtInput in = placementLawSourceInput(y0);
    const LiveCdt live(in);
    const auto proposeFor = [&](int law)
    {
      SchedulerParams params = base;
      params.placementLaw = law;
      ChartEvidence evidence(chart, in, params);
      return evidence.sources().back().propose(live, 0, acceptAll);
    };
    const Proposal ref = proposeFor(0);
    const Proposal law9 = proposeFor(9);
    const Proposal law11 = proposeFor(11);
    REQUIRE(ref.candidate.has_value());
    REQUIRE(law9.candidate.has_value());
    REQUIRE(law11.candidate.has_value());
    const Point cen = centroid(live.faceP1(0));
    CHECK(ref.candidate->point.p == cen);
    CHECK(law9.candidate->point.p != cen);
    if (y0 == 0)
    {
      CHECK(law11.candidate->point.p == law9.candidate->point.p);
    }
    else
    {
      CHECK(law11.candidate->point.p == cen);
      CHECK(law11.candidate->point.z == ref.candidate->point.z);
      CHECK(law11.candidate->priority == ref.candidate->priority);
      CHECK(law11.candidate->targetM == ref.candidate->targetM);
      CHECK(law11.candidate->spacingM == ref.candidate->spacingM);
      CHECK(law11.candidate->benefitM == ref.candidate->benefitM);
      CHECK(law11.candidate->bracketLo == ref.candidate->bracketLo);
      CHECK(law11.candidate->bracketHi == ref.candidate->bracketHi);
    }
  }
  const SparseChart soundingChart = placementLawSourceChart(true);
  const CdtInput farIn = placementLawSourceInput(450);
  const LiveCdt farLive(farIn);
  SchedulerParams law11 = base;
  law11.placementLaw = 11;
  ChartEvidence evidence(soundingChart, farIn, law11);
  const Proposal moved = evidence.sources().back().propose(farLive, 0, acceptAll);
  REQUIRE(moved.candidate.has_value());
  CHECK(moved.candidate->point.p != centroid(farLive.faceP1(0)));
}

// #228 mode 9 positive control: a moved point whose profile split error and prediction residual
// are no worse than the centroid split is kept. On this chart mode 9 inserts a different point set
// from mode 0 and retains several points that mode 7 moved but the centroid did not insert.
LL_TEST(insert_scheduler_mode9_height_guard_keeps_height_safe_moved_point)
{
  const SparseChart chart = placementLawCurvedProfileChart(100.0, 0.0);
  const auto run = [&chart](int law)
  {
    SchedulerParams params;
    params.budget = 100;
    params.profileSpanning = false;
    params.coarseOnly = true;
    params.localRelax = false;
    params.placementLaw = law;
    return buildCanonicalSurface(chart, params);
  };
  const CanonicalSurface ref = run(0);
  const CanonicalSurface law7 = run(7);
  const CanonicalSurface height = run(9);
  const auto refPts = insertedPointSet(ref);
  const auto law7Pts = insertedPointSet(law7);
  const auto heightPts = insertedPointSet(height);
  CHECK(refPts.size() >= 1);
  CHECK(law7Pts != refPts);
  CHECK(heightPts != refPts);
  int keptFromLaw7 = 0;
  for (const auto &p : heightPts)
  {
    if (refPts.count(p) == 0 && law7Pts.count(p) != 0)
    {
      ++keptFromLaw7;
    }
  }
  CHECK(keptFromLaw7 >= 1);
}

LL_TEST(insert_scheduler_placement_law5_p1_planar_control_cannot_move_isobath)
{
  const SparseChart chart = placementLawControlChart(false);
  const auto run = [&chart](int law)
  {
    SchedulerParams params;
    params.budget = 100;
    params.profileSpanning = false; // no non-barycentric strip profile
    params.coarseOnly = true;       // isolate the barycentric coarse-face source (no ears/pockets)
    params.localRelax = false;      // no in-loop height relaxation
    params.placementLaw = law;
    return buildCanonicalSurface(chart, params);
  };
  const CanonicalSurface ref = run(0);
  const CanonicalSurface law5 = run(5);
  CHECK(ref.stats.inserted >= 1);
  CHECK(law5.stats.inserted >= 1);
  // The law actually moves the insertion points; the equality below is not a vacuous no-op.
  CHECK(insertedPointSet(ref) != insertedPointSet(law5));
  const Stage4Mesh refMesh = canonicalMesh(chart, ref);
  const Stage4Mesh law5Mesh = canonicalMesh(chart, law5);
  CHECK(maxSurfaceDifference(refMesh, law5Mesh) < 1e-9);
  CHECK(maxIsoDistance(contourLevel(refMesh.tin, 15.0), contourLevel(law5Mesh.tin, 15.0)) < 1e-9);
  CHECK(maxIsoDistance(contourLevel(law5Mesh.tin, 15.0), contourLevel(refMesh.tin, 15.0)) < 1e-9);
}

LL_TEST(insert_scheduler_placement_law5_curved_profile_moves_isobath)
{
  const SparseChart chart = placementLawControlChart(true);
  const auto run = [&chart](int law)
  {
    SchedulerParams params;
    params.budget = 100;
    params.profileSpanning = true; // sounding-calibrated Dean profile / Hormann fallback is non-barycentric
    params.coarseOnly = true;
    params.localRelax = false;
    params.placementLaw = law;
    return buildCanonicalSurface(chart, params);
  };
  const CanonicalSurface ref = run(0);
  const CanonicalSurface law5 = run(5);
  CHECK(ref.stats.inserted >= 1);
  CHECK(law5.stats.inserted >= 1);
  CHECK(insertedPointSet(ref) != insertedPointSet(law5));
  const Stage4Mesh refMesh = canonicalMesh(chart, ref);
  const Stage4Mesh law5Mesh = canonicalMesh(chart, law5);
  CHECK(maxSurfaceDifference(refMesh, law5Mesh) > 1e-3);
  CHECK(maxIsoDistance(contourLevel(refMesh.tin, 15.0), contourLevel(law5Mesh.tin, 15.0)) > 1e-2);
}

// #228 law 6: the medial-axis placement source contributes a skeleton point inside the selected face
// (not just the centroid), is deterministic and moves the non-barycentric curved surface/isobath.
LL_TEST(insert_scheduler_placement_law6_skeleton_moves_isobath)
{
  const SparseChart chart = placementLawControlChart(true);
  const auto run = [&chart](int law)
  {
    SchedulerParams params;
    params.budget = 100;
    params.profileSpanning = true;
    params.coarseOnly = true;
    params.localRelax = false;
    params.placementLaw = law;
    return buildCanonicalSurface(chart, params);
  };
  const CanonicalSurface ref = run(0);
  const CanonicalSurface law6 = run(6);
  CHECK(ref.stats.inserted >= 1);
  CHECK(law6.stats.inserted >= 1);
  CHECK(insertedPointSet(ref) != insertedPointSet(law6));

  const CdtInput in = cdtInputFromChart(chart);
  const TinField base = buildTinField(delaunayConstrained(in.nodes, in.constraints), in.depth);
  const std::vector<AxisSegment> axis = contourSkeleton(base, buildDcel(base.ct));
  std::set<std::pair<std::int64_t, std::int64_t>> skeleton;
  for (const AxisSegment &seg : axis)
  {
    const Point m{(seg.a.x + seg.b.x) / 2, (seg.a.y + seg.b.y) / 2};
    const Triangle &t = base.ct.mesh.triangles[static_cast<std::size_t>(seg.face)];
    const Point &a = base.ct.mesh.vertices[static_cast<std::size_t>(t.a)];
    const Point &b = base.ct.mesh.vertices[static_cast<std::size_t>(t.b)];
    const Point &c = base.ct.mesh.vertices[static_cast<std::size_t>(t.c)];
    if (strictlyInsideTriangle(a, b, c, m))
    {
      skeleton.insert({m.x, m.y});
    }
  }
  REQUIRE(!skeleton.empty());
  int onSkeleton = 0;
  for (const auto &p : insertedPointSet(law6))
  {
    onSkeleton += skeleton.count(p) != 0 ? 1 : 0;
  }
  CHECK(onSkeleton >= 1);

  const Stage4Mesh refMesh = canonicalMesh(chart, ref);
  const Stage4Mesh law6Mesh = canonicalMesh(chart, law6);
  CHECK(maxSurfaceDifference(refMesh, law6Mesh) > 1e-3);
  CHECK(maxIsoDistance(contourLevel(refMesh.tin, 15.0), contourLevel(law6Mesh.tin, 15.0)) > 1e-2);
}

// #232 forced plateau vertex: a flat exact-level sounding component (three connected soundings at a
// non-ladder depth) whose face straddles that level. With no above-level neighbour the same plateau
// is a negative control: no forced site is detected.
SparseChart forcedPlateauChart(bool withAbove)
{
  SparseChart chart;
  chart.scaleX = 1.0;
  chart.scaleY = 1.0;
  constexpr std::int64_t kScale = 1000;
  Contour shallow;
  shallow.level = 5.0;
  shallow.segments.push_back(Segment{Point{-1000 * kScale, -1000 * kScale}, Point{3000 * kScale, -1000 * kScale}});
  Contour deep;
  deep.level = 20.0;
  deep.segments.push_back(Segment{Point{-1000 * kScale, 3000 * kScale}, Point{3000 * kScale, 3000 * kScale}});
  chart.contours = {shallow, deep};
  for (int x = 0; x <= 300; x += 100)
  {
    chart.soundings.push_back(Sounding{Point{x * kScale, 0}, 9.5, SoundingRole::Cartographic});
    chart.soundings.push_back(
        Sounding{Point{x * kScale, 100 * kScale}, x == 0 ? 9.5 : 10.0, SoundingRole::Cartographic});
    const double z = withAbove && x == 100 ? 10.5 : 9.5;
    chart.soundings.push_back(Sounding{Point{x * kScale, 200 * kScale}, z, SoundingRole::Cartographic});
  }
  return chart;
}

CdtInput forcedPlateauInput(const SparseChart &chart)
{
  CdtInput in;
  for (const Sounding &s : chart.soundings)
  {
    in.nodes.push_back(s.pos);
    in.depth.push_back(s.depth);
    in.wallNode.push_back(false);
  }
  return in;
}

SchedulerParams forcedPlateauParams(int law)
{
  SchedulerParams params;
  params.budget = 8;
  params.profileSpanning = false;
  params.localRelax = false;
  params.placementLaw = law;
  return params;
}

LL_TEST(insert_scheduler_mode10_forced_plateau_trigger_placement_and_invariants)
{
  const SparseChart chart = forcedPlateauChart(true);
  const CdtInput in = forcedPlateauInput(chart);
  const SchedulerParams p10 = forcedPlateauParams(10);
  const std::vector<double> levels = densifiedLevels(chart, DensifyParams{});
  {
    ChartEvidence ev(chart, in, p10);
    const std::vector<EvidenceSource> sources = ev.sources();
    REQUIRE(sources.size() == 4);
    const LiveCdt live(in);
    std::optional<InsertCandidate> found;
    for (int f = 0; f < live.faceCount() && !found.has_value(); ++f)
    {
      const Proposal out = sources[2].propose(live, f, acceptAll);
      if (out.candidate.has_value())
      {
        found = out.candidate;
      }
    }
    REQUIRE(found.has_value());
    CHECK(found->forced);
    CHECK(found->kind == InsertKind::CoarseFace);
    const TinField baseTin = buildTinField(delaunayConstrained(in.nodes, in.constraints), in.depth);
    const P1Triangle tri = faceTriangle(baseTin, found->owner);
    CHECK(strictlyInsideTriangle(tri.a, tri.b, tri.c, found->point.p));
    CHECK(found->point.z == std::clamp(baryDepth(tri, found->point.p), found->bracketLo, found->bracketHi));
    CHECK(found->point.z >= found->bracketLo && found->point.z <= found->bracketHi);
    CHECK(found->targetM > 0.0 && found->spacingM > 0.0);
    CHECK(found->point.p != centroid(tri));
    const Triangle owner = baseTin.ct.mesh.triangles[static_cast<std::size_t>(found->owner)];
    const int corners[3] = {owner.a, owner.b, owner.c};
    int slot = -1;
    for (int k = 0; k < 3; ++k)
    {
      slot = std::abs(baseTin.depth[static_cast<std::size_t>(corners[k])] - 10.0) < 1e-9 ? k : slot;
    }
    REQUIRE(slot >= 0);
    const int i0 = corners[(slot + 1) % 3];
    const int i1 = corners[(slot + 2) % 3];
    const int above = baseTin.depth[static_cast<std::size_t>(i0)] > 10.0 ? i0 : i1;
    const int below = above == i0 ? i1 : i0;
    const Point b = baseTin.ct.mesh.vertices[static_cast<std::size_t>(corners[slot])];
    const Point bu = baseTin.ct.mesh.vertices[static_cast<std::size_t>(above)];
    const Point bd = baseTin.ct.mesh.vertices[static_cast<std::size_t>(below)];
    const double f = 1.0 / 9.0;
    const double w = 0.01;
    const Point expected{static_cast<std::int64_t>(std::llround(static_cast<double>(b.x) +
                                                                f * ((1.0 - w) * (bd.x - b.x) + w * (bu.x - b.x)))),
                         static_cast<std::int64_t>(std::llround(static_cast<double>(b.y) +
                                                                f * ((1.0 - w) * (bd.y - b.y) + w * (bu.y - b.y))))};
    CHECK(found->point.p == expected);
    // One proposal per plateau sounding: the state is consumed only after an admissible point.
    bool again = false;
    for (int f = 0; f < live.faceCount(); ++f)
    {
      again = again || sources[2].propose(live, f, acceptAll).candidate.has_value();
    }
    CHECK(!again);
  }
  const auto run = [&]()
  {
    ChartEvidence ev(chart, in, p10);
    const std::vector<EvidenceSource> sources = ev.sources();
    return std::make_unique<InsertScheduler>(in, std::vector<EvidenceSource>{sources[2]}, chart, p10);
  };
  std::unique_ptr<InsertScheduler> a = run();
  std::unique_ptr<InsertScheduler> b = run();
  a->run();
  b->run();
  CHECK(a->stats().insertedForced >= 1);
  CHECK(a->stats().insertedForced == a->stats().inserted);
  CHECK(sameAudit(a->audit(), b->audit()));
  CHECK(a->input().nodes == b->input().nodes && a->input().depth == b->input().depth);
  CHECK(sameMesh(a->mesh(), b->mesh()));
  checkOriginalsExact(*a, in);
  checkBrackets(a->audit());
  checkTopology(*a, in);
  const TinField tin = a->tin();
  const std::vector<IsoLevel> isos =
      densifyAdaptive(tin, chart.scaleX, DensifyParams{}, levels, landFaceMask(tin, chart));
  const IsobathInvariantStats iso = checkIsobathInvariants(tin, chart, isos);
  CHECK(iso.danglingInteriorEnds == 0);
  CHECK(iso.isobathOnLand == 0);
}

LL_TEST(insert_scheduler_mode10_forced_plateau_negative_control)
{
  const SparseChart chart = forcedPlateauChart(false);
  const CdtInput in = forcedPlateauInput(chart);
  const SchedulerParams p0 = forcedPlateauParams(0);
  const SchedulerParams p10 = forcedPlateauParams(10);
  {
    ChartEvidence ev(chart, in, p10);
    const std::vector<EvidenceSource> sources = ev.sources();
    REQUIRE(sources.size() == 4);
    const LiveCdt live(in);
    bool anyForced = false;
    for (int f = 0; f < live.faceCount(); ++f)
    {
      anyForced = anyForced || sources[2].propose(live, f, acceptAll).candidate.has_value();
    }
    CHECK(!anyForced);
  }
  ChartEvidence ev0(chart, in, p0);
  ChartEvidence ev10(chart, in, p10);
  InsertScheduler s0(in, ev0.sources(), chart, p0);
  InsertScheduler s10(in, ev10.sources(), chart, p10);
  s0.run();
  s10.run();
  CHECK(s10.stats().insertedForced == 0);
  CHECK(s10.stats().inserted == s0.stats().inserted);
  CHECK(sameAudit(s10.audit(), s0.audit()));
}

// #232 mode 12: a sharp exact-level plateau corner gets one forced vertex at the chart scale on the
// angle bisector of its above-side plateau face; the placement is deterministic and keeps invariants.
LL_TEST(insert_scheduler_mode12_forced_poll_placement_and_invariants)
{
  const SparseChart chart = forcedPlateauChart(true);
  const CdtInput in = forcedPlateauInput(chart);
  const SchedulerParams p12 = forcedPlateauParams(12);
  const std::vector<double> levels = densifiedLevels(chart, DensifyParams{});
  {
    ChartEvidence ev(chart, in, p12);
    const std::vector<EvidenceSource> sources = ev.sources();
    REQUIRE(sources.size() == 4);
    REQUIRE(static_cast<bool>(sources.back().poll));
    const LiveCdt live(in);
    const std::optional<InsertCandidate> found = sources.back().poll(live, acceptAll);
    REQUIRE(found.has_value());
    CHECK(found->forced);
    CHECK(found->kind == InsertKind::CoarseFace);
    const TinField baseTin = buildTinField(delaunayConstrained(in.nodes, in.constraints), in.depth);
    const P1Triangle tri = faceTriangle(baseTin, found->owner);
    CHECK(strictlyInsideTriangle(tri.a, tri.b, tri.c, found->point.p));
    CHECK(found->point.z >= found->bracketLo && found->point.z <= found->bracketHi);
    CHECK(found->targetM > 0.0 && found->spacingM == found->targetM);
    const Point &p = found->point.p;
    const Point corners[3] = {tri.a, tri.b, tri.c};
    double zs[3] = {tri.za, tri.zb, tri.zc};
    double level = 0.0;
    int exactCount = 0;
    for (int k = 0; k < 3; ++k)
    {
      if (std::fabs(zs[k] - 10.0) < 1e-9)
      {
        level = zs[k];
        ++exactCount;
      }
    }
    REQUIRE(exactCount == 2);
    int i0 = -1, i1 = -1, i2 = -1;
    for (int k = 0; k < 3; ++k)
    {
      if (std::fabs(zs[k] - level) < 1e-9)
      {
        if (i0 < 0)
          i0 = k;
        else
          i1 = k;
      }
      else
      {
        i2 = k;
      }
    }
    REQUIRE(i2 >= 0 && zs[i2] > level);
    const double d0 = std::hypot(static_cast<double>(p.x - corners[i0].x), static_cast<double>(p.y - corners[i0].y));
    const double d1 = std::hypot(static_cast<double>(p.x - corners[i1].x), static_cast<double>(p.y - corners[i1].y));
    const int ib = d0 <= d1 ? i0 : i1;
    const int inb = ib == i0 ? i1 : i0;
    const Point &b = corners[ib];
    const Point &nb = corners[inb];
    const Point &third = corners[i2];
    const double bx = static_cast<double>(nb.x - b.x), by = static_cast<double>(nb.y - b.y);
    const double lx = static_cast<double>(third.x - b.x), ly = static_cast<double>(third.y - b.y);
    const double bl = std::hypot(bx, by), ll = std::hypot(lx, ly);
    REQUIRE(bl > 0.0 && ll > 0.0);
    double ex = bx / bl + lx / ll;
    double ey = by / bl + ly / ll;
    const double el = std::hypot(ex, ey);
    REQUIRE(el > 0.0);
    ex /= el;
    ey /= el;
    const double vx = static_cast<double>(p.x - b.x), vy = static_cast<double>(p.y - b.y);
    const double vl = std::hypot(vx, vy);
    CHECK(vl >= found->spacingM - 1e-9);
    const double gridStep = std::max(1.0 / chart.scaleX, 1.0 / chart.scaleY);
    CHECK(std::fabs(vx * ey - vy * ex) <= 2.0 * gridStep);
    CHECK((vx * ex + vy * ey) > 0.0);
  }
  const auto run = [&]()
  {
    ChartEvidence ev(chart, in, p12);
    return std::make_unique<InsertScheduler>(in, ev.sources(), chart, p12);
  };
  std::unique_ptr<InsertScheduler> a = run();
  std::unique_ptr<InsertScheduler> b = run();
  a->run();
  b->run();
  CHECK(a->stats().insertedForced >= 1);
  CHECK(a->stats().insertedForced == b->stats().insertedForced);
  CHECK(sameAudit(a->audit(), b->audit()));
  CHECK(a->input().nodes == b->input().nodes && a->input().depth == b->input().depth);
  CHECK(sameMesh(a->mesh(), b->mesh()));
  checkOriginalsExact(*a, in);
  checkBrackets(a->audit());
  checkTopology(*a, in);
  const TinField tin = a->tin();
  const std::vector<IsoLevel> isos =
      densifyAdaptive(tin, chart.scaleX, DensifyParams{}, levels, landFaceMask(tin, chart));
  const IsobathInvariantStats iso = checkIsobathInvariants(tin, chart, isos);
  CHECK(iso.danglingInteriorEnds == 0);
  CHECK(iso.isobathOnLand == 0);
}

LL_TEST(insert_scheduler_mode12_forced_poll_negative_control)
{
  const SparseChart chart = forcedPlateauChart(false);
  const CdtInput in = forcedPlateauInput(chart);
  const SchedulerParams p0 = forcedPlateauParams(0);
  const SchedulerParams p12 = forcedPlateauParams(12);
  {
    ChartEvidence ev(chart, in, p12);
    const std::vector<EvidenceSource> sources = ev.sources();
    REQUIRE(sources.size() == 4);
    const LiveCdt live(in);
    CHECK(!sources.back().poll(live, acceptAll).has_value());
  }
  ChartEvidence ev0(chart, in, p0);
  ChartEvidence ev12(chart, in, p12);
  InsertScheduler s0(in, ev0.sources(), chart, p0);
  InsertScheduler s12(in, ev12.sources(), chart, p12);
  s0.run();
  s12.run();
  CHECK(s12.stats().insertedForced == 0);
  CHECK(s12.stats().inserted == s0.stats().inserted);
  CHECK(sameAudit(s12.audit(), s0.audit()));
}

// #232 mode 13: the near-source point criterion/guards of mode 11 combined with the mode-12 forced
// plateau poll. The coarse source keeps the mode-11 near-source/mid-strip behaviour and the poll
// source fires the same forced candidate as mode 12; the combined scheduler is deterministic and
// keeps brackets and #151 invariants.
LL_TEST(insert_scheduler_mode13_combined_near_source_and_forced_poll)
{
  const SparseChart sourceChart = placementLawSourceChart(false);
  const SchedulerParams base = []()
  {
    SchedulerParams params;
    params.coarseOnly = true;
    params.profileSpanning = false;
    params.localRelax = false;
    params.targetLinkFactor = 0.0;
    params.targetWidthFactor = 0.0;
    params.spacingWidthFactor = 0.0;
    params.spacingLinkFactor = 0.0;
    return params;
  }();
  for (const int y0 : {0, 450})
  {
    const CdtInput in = placementLawSourceInput(y0);
    const LiveCdt live(in);
    const auto coarseProposal = [&](int law)
    {
      SchedulerParams params = base;
      params.placementLaw = law;
      ChartEvidence evidence(sourceChart, in, params);
      const std::vector<EvidenceSource> sources = evidence.sources();
      const std::size_t expected = law == 13 ? 4 : 3;
      return sources.size() == expected ? sources[2].propose(live, 0, acceptAll) : Proposal{};
    };
    const Proposal law9 = coarseProposal(9);
    const Proposal law11 = coarseProposal(11);
    const Proposal law13 = coarseProposal(13);
    REQUIRE(law9.candidate.has_value() && law11.candidate.has_value() && law13.candidate.has_value());
    const Point cen = centroid(live.faceP1(0));
    CHECK(law13.candidate->point.p == law11.candidate->point.p);
    CHECK(law13.candidate->point.z == law11.candidate->point.z);
    CHECK(law13.candidate->priority == law11.candidate->priority);
    CHECK(law13.candidate->targetM == law11.candidate->targetM);
    CHECK(law13.candidate->spacingM == law11.candidate->spacingM);
    CHECK(law13.candidate->benefitM == law11.candidate->benefitM);
    CHECK(law13.candidate->bracketLo == law11.candidate->bracketLo);
    CHECK(law13.candidate->bracketHi == law11.candidate->bracketHi);
    if (y0 == 0)
    {
      CHECK(law13.candidate->point.p != cen);
      CHECK(law13.candidate->point.p == law9.candidate->point.p);
    }
    else
    {
      CHECK(law13.candidate->point.p == cen);
      CHECK(law9.candidate->point.p != cen);
    }
  }

  const SparseChart chart = forcedPlateauChart(true);
  const CdtInput in = forcedPlateauInput(chart);
  const SchedulerParams p12 = forcedPlateauParams(12);
  const SchedulerParams p13 = forcedPlateauParams(13);
  const std::vector<double> levels = densifiedLevels(chart, DensifyParams{});
  {
    ChartEvidence ev12(chart, in, p12);
    ChartEvidence ev13(chart, in, p13);
    const std::vector<EvidenceSource> s12 = ev12.sources();
    const std::vector<EvidenceSource> s13 = ev13.sources();
    REQUIRE(s12.size() == 4 && s13.size() == 4);
    REQUIRE(static_cast<bool>(s12.back().poll));
    REQUIRE(static_cast<bool>(s13.back().poll));
    const LiveCdt live(in);
    const std::optional<InsertCandidate> f12 = s12.back().poll(live, acceptAll);
    const std::optional<InsertCandidate> f13 = s13.back().poll(live, acceptAll);
    REQUIRE(f12.has_value() && f13.has_value());
    CHECK(f13->forced);
    CHECK(f13->point.p == f12->point.p);
    CHECK(f13->owner == f12->owner);
    CHECK(f13->spacingM == f13->targetM);
  }
  const auto run = [&]()
  {
    ChartEvidence ev(chart, in, p13);
    return std::make_unique<InsertScheduler>(in, ev.sources(), chart, p13);
  };
  std::unique_ptr<InsertScheduler> a = run();
  std::unique_ptr<InsertScheduler> b = run();
  a->run();
  b->run();
  CHECK(a->stats().insertedForced >= 1);
  CHECK(a->stats().insertedForced == b->stats().insertedForced);
  CHECK(sameAudit(a->audit(), b->audit()));
  CHECK(a->input().nodes == b->input().nodes && a->input().depth == b->input().depth);
  CHECK(sameMesh(a->mesh(), b->mesh()));
  checkOriginalsExact(*a, in);
  checkBrackets(a->audit());
  checkTopology(*a, in);
  const TinField tin = a->tin();
  const std::vector<IsoLevel> isos =
      densifyAdaptive(tin, chart.scaleX, DensifyParams{}, levels, landFaceMask(tin, chart));
  const IsobathInvariantStats iso = checkIsobathInvariants(tin, chart, isos);
  CHECK(iso.danglingInteriorEnds == 0);
  CHECK(iso.isobathOnLand == 0);

  const SparseChart belowChart = forcedPlateauChart(false);
  const CdtInput belowIn = forcedPlateauInput(belowChart);
  ChartEvidence evBelow(belowChart, belowIn, p13);
  const std::vector<EvidenceSource> belowSources = evBelow.sources();
  REQUIRE(belowSources.size() == 4);
  const LiveCdt belowLive(belowIn);
  CHECK(!belowSources.back().poll(belowLive, acceptAll).has_value());
}

// #228 plateau guard: a face touching a pinned exact-level sounding keeps the centroid in hybrid 4/5.
LL_TEST(insert_scheduler_plateau_guard_keeps_centroid_and_invariants)
{
  SparseChart chart = readChart(std::string(LEADLINE_FIXTURES_DIR) + "/real/enc_us5ny1cm_sub.chart");
  const CdtInput baseIn = cdtInputFromChart(chart);
  const LiveCdt base(baseIn);
  const Quantizer q(chart.scaleX, chart.scaleY, chart.originX, chart.originY);
  int pick = -1;
  double widest = -1.0;
  for (int f = 0; f < base.faceCount(); ++f)
  {
    const P1Triangle tri = base.faceP1(f);
    const double edge = strip_detail::triMeanEdgeM(tri.a, tri.b, tri.c, q);
    if (edge > widest)
    {
      widest = edge;
      pick = f;
    }
  }
  REQUIRE(pick >= 0);
  const Point injected = centroid(base.faceP1(pick));
  REQUIRE(std::find(baseIn.nodes.begin(), baseIn.nodes.end(), injected) == baseIn.nodes.end());
  chart.soundings.push_back(Sounding{injected, chart.contours.front().level, SoundingRole::Cartographic});
  const CdtInput in = cdtInputFromChart(chart);
  const std::vector<double> levels = densifiedLevels(chart, DensifyParams{});
  for (const int law : {4, 5, 7})
  {
    int plateauProposals = 0;
    bool centroidKept = true;
    const auto make = [&]()
    {
      SchedulerParams params;
      params.budget = 120;
      params.placementLaw = law;
      ChartEvidence evidence(chart, in, params);
      std::vector<EvidenceSource> sources = evidence.sources();
      for (EvidenceSource &src : sources)
      {
        auto orig = src.propose;
        src.propose =
            [orig, &plateauProposals, &centroidKept, injected](const LiveCdt &tin, int face, const CandidateGate &gate)
        {
          Proposal out = orig(tin, face, gate);
          const Triangle t = tin.face(face);
          const int corners[3] = {t.a, t.b, t.c};
          bool touches = false;
          for (const int v : corners)
          {
            touches = touches || tin.vertex(v) == injected;
          }
          if (touches && out.candidate.has_value())
          {
            ++plateauProposals;
            centroidKept = centroidKept && out.candidate->point.p == centroid(tin.faceP1(face));
          }
          return out;
        };
      }
      return std::make_unique<InsertScheduler>(in, std::move(sources), chart, params);
    };
    std::unique_ptr<InsertScheduler> a = make();
    std::unique_ptr<InsertScheduler> b = make();
    a->run();
    b->run();
    CHECK(a->stats().inserted >= 1);
    CHECK(plateauProposals >= 1);
    CHECK(centroidKept);
    CHECK(sameAudit(a->audit(), b->audit()));
    CHECK(a->input().nodes == b->input().nodes && a->input().depth == b->input().depth);
    CHECK(sameMesh(a->mesh(), b->mesh()));
    checkOriginalsExact(*a, in);
    checkBrackets(a->audit());
    checkTopology(*a, in);
    const TinField tin = a->tin();
    const std::vector<IsoLevel> isos =
        densifyAdaptive(tin, chart.scaleX, DensifyParams{}, levels, landFaceMask(tin, chart));
    const IsobathInvariantStats iso = checkIsobathInvariants(tin, chart, isos);
    CHECK(iso.danglingInteriorEnds == 0);
    CHECK(iso.isobathOnLand == 0);
  }
}

// #228 hybrid fallback: when the law point search finds no usable interior point, hybrid 4/5 must
// offer the mode-0 centroid candidate (same payload, same scheduler decision) instead of silently
// dropping the face. A huge spacing makes every law candidate fail lawPointUsable.
LL_TEST(insert_scheduler_hybrid_law_point_failure_falls_back_to_centroid)
{
  const SparseChart chart = placementLawControlChart(false);
  const CdtInput in = cdtInputFromChart(chart);
  const LiveCdt live(in);
  for (const int law : {4, 5, 7})
  {
    SchedulerParams refParams;
    refParams.budget = 50;
    refParams.coarseOnly = true;
    refParams.profileSpanning = false;
    refParams.spacingWidthFactor = 1.0; // spacing = strip width: every law candidate is closer to a corner
    SchedulerParams lawParams = refParams;
    lawParams.placementLaw = law;
    ChartEvidence refEvidence(chart, in, refParams);
    ChartEvidence lawEvidence(chart, in, lawParams);
    const std::vector<EvidenceSource> refSources = refEvidence.sources();
    const std::vector<EvidenceSource> lawSources = lawEvidence.sources();
    const EvidenceSource &refCoarse = refSources.back();
    const EvidenceSource &lawCoarse = lawSources.back();
    int compared = 0;
    bool matched = true;
    for (int f = 0; f < live.faceCount(); ++f)
    {
      const Proposal a = refCoarse.propose(live, f, acceptAll);
      const Proposal b = lawCoarse.propose(live, f, acceptAll);
      matched = matched && (a.candidate.has_value() == b.candidate.has_value());
      if (!a.candidate.has_value() || !b.candidate.has_value())
      {
        continue;
      }
      ++compared;
      matched = matched && a.candidate->point.p == centroid(live.faceP1(f));
      matched = matched && b.candidate->point.p == a.candidate->point.p;
      matched = matched && b.candidate->owner == a.candidate->owner &&
                b.candidate->ownerVersion == a.candidate->ownerVersion && b.candidate->kind == a.candidate->kind &&
                b.candidate->priority == a.candidate->priority && b.candidate->meanEdgeM == a.candidate->meanEdgeM &&
                b.candidate->targetM == a.candidate->targetM && b.candidate->spacingM == a.candidate->spacingM &&
                b.candidate->benefitM == a.candidate->benefitM && b.candidate->bracketLo == a.candidate->bracketLo &&
                b.candidate->bracketHi == a.candidate->bracketHi;
    }
    CHECK(compared > 0);
    CHECK(matched);

    InsertScheduler refRun(in, {refCoarse}, chart, refParams);
    InsertScheduler lawRun(in, {lawCoarse}, chart, lawParams);
    refRun.run();
    lawRun.run();
    const std::size_t spacing = static_cast<std::size_t>(RejectReason::Spacing);
    CHECK(refRun.stats().rejected[spacing] > 0);
    CHECK(refRun.stats().inserted == 0);
    CHECK(lawRun.stats().inserted == 0);
    CHECK(lawRun.stats().generated == refRun.stats().generated);
    CHECK(lawRun.stats().rejected[spacing] == refRun.stats().rejected[spacing]);
    CHECK(sameAudit(lawRun.audit(), refRun.audit()));
  }
}

// #228 hybrid payload/order: hybrid 4/5 measures the candidate once on the selected-face centroid
// (same priority, target, spacing, benefit, bracket and profile flags as mode 0) and substitutes only
// the interior position and its height. Per-face payload equality at the same topology fixes the queue
// order; the first insertion is on the same owner face.
LL_TEST(insert_scheduler_hybrid_payload_is_centroid_held_and_point_moves)
{
  const SparseChart chart = placementLawControlChart(true);
  const CdtInput in = cdtInputFromChart(chart);
  const LiveCdt live(in);
  for (const int law : {4, 5, 7})
  {
    SchedulerParams refParams;
    refParams.coarseOnly = true;
    refParams.profileSpanning = true;
    SchedulerParams lawParams = refParams;
    lawParams.placementLaw = law;
    ChartEvidence refEvidence(chart, in, refParams);
    ChartEvidence lawEvidence(chart, in, lawParams);
    const std::vector<EvidenceSource> refSources = refEvidence.sources();
    const std::vector<EvidenceSource> lawSources = lawEvidence.sources();
    int compared = 0;
    int moved = 0;
    bool payloadHeld = true;
    for (int f = 0; f < live.faceCount(); ++f)
    {
      const Proposal a = refSources.back().propose(live, f, acceptAll);
      const Proposal b = lawSources.back().propose(live, f, acceptAll);
      payloadHeld = payloadHeld && (a.candidate.has_value() == b.candidate.has_value());
      if (!a.candidate.has_value() || !b.candidate.has_value())
      {
        continue;
      }
      ++compared;
      payloadHeld = payloadHeld && b.candidate->owner == a.candidate->owner &&
                    b.candidate->ownerVersion == a.candidate->ownerVersion && b.candidate->kind == a.candidate->kind &&
                    b.candidate->priority == a.candidate->priority &&
                    b.candidate->meanEdgeM == a.candidate->meanEdgeM && b.candidate->targetM == a.candidate->targetM &&
                    b.candidate->spacingM == a.candidate->spacingM && b.candidate->benefitM == a.candidate->benefitM &&
                    b.candidate->stripProfileHeight == a.candidate->stripProfileHeight &&
                    b.candidate->stripWarpedHeight == a.candidate->stripWarpedHeight &&
                    b.candidate->bracketLo == a.candidate->bracketLo &&
                    b.candidate->bracketHi == a.candidate->bracketHi;
      moved += b.candidate->point.p != a.candidate->point.p ? 1 : 0;
    }
    CHECK(compared > 0);
    CHECK(payloadHeld);
    CHECK(moved > 0);

    // Without the strip profile the moved height must be the barycentric height at the new position.
    SchedulerParams baryRef = refParams;
    baryRef.profileSpanning = false;
    SchedulerParams baryLaw = baryRef;
    baryLaw.placementLaw = law;
    ChartEvidence baryRefEvidence(chart, in, baryRef);
    ChartEvidence baryLawEvidence(chart, in, baryLaw);
    const std::vector<EvidenceSource> baryRefSources = baryRefEvidence.sources();
    const std::vector<EvidenceSource> baryLawSources = baryLawEvidence.sources();
    int baryCompared = 0;
    bool baryHeight = true;
    for (int f = 0; f < live.faceCount(); ++f)
    {
      const Proposal a = baryRefSources.back().propose(live, f, acceptAll);
      const Proposal b = baryLawSources.back().propose(live, f, acceptAll);
      if (!a.candidate.has_value() || !b.candidate.has_value())
      {
        continue;
      }
      ++baryCompared;
      const P1Triangle tri = live.faceP1(f);
      const double expected =
          std::clamp(baryDepth(tri, b.candidate->point.p), b.candidate->bracketLo, b.candidate->bracketHi);
      baryHeight = baryHeight && b.candidate->point.z == expected && b.candidate->priority == a.candidate->priority;
    }
    CHECK(baryCompared > 0);
    CHECK(baryHeight);

    // Same topology and payloads give the same top candidate face/order in the first step.
    SchedulerParams one = refParams;
    one.budget = 1;
    SchedulerParams oneLaw = one;
    oneLaw.placementLaw = law;
    ChartEvidence oneEv(chart, in, one);
    ChartEvidence oneLawEv(chart, in, oneLaw);
    const std::vector<EvidenceSource> oneSources = oneEv.sources();
    const std::vector<EvidenceSource> oneLawSources = oneLawEv.sources();
    InsertScheduler refRun(in, {oneSources.back()}, chart, one);
    InsertScheduler lawRun(in, {oneLawSources.back()}, chart, oneLaw);
    refRun.run();
    lawRun.run();
    const std::vector<AuditRow> refRows = rowsOf(refRun.audit(), AuditEvent::Inserted);
    const std::vector<AuditRow> lawRows = rowsOf(lawRun.audit(), AuditEvent::Inserted);
    REQUIRE(refRows.size() == 1);
    REQUIRE(lawRows.size() == 1);
    CHECK(lawRows[0].owner == refRows[0].owner);
    CHECK(lawRows[0].kind == refRows[0].kind);
    CHECK(lawRows[0].priority == refRows[0].priority);
    CHECK(lawRows[0].targetM == refRows[0].targetM);
    CHECK(lawRows[0].benefitM == refRows[0].benefitM);
  }
}

// #228 post-loop height stabilization: an opt-in global QP solve on the final scheduler mesh must be
// deterministic, respect the chart prefix and every inserted vertex's bracket, keep #151 invariants,
// and actually replace the accumulated in-loop heights (not a no-op). Checked for the mode-0 and
// mode-9 vertex sets so the height arm applies independently of the placement law.
LL_TEST(insert_scheduler_post_loop_height_solve_deterministic_brackets_and_invariants)
{
  const SparseChart chart = readChart(std::string(LEADLINE_FIXTURES_DIR) + "/real/enc_us5ny1cm_sub.chart");
  const CdtInput baseIn = cdtInputFromChart(chart);
  const auto run = [&chart](int law, bool post)
  {
    SchedulerParams params;
    params.budget = 80;
    params.profileSpanning = true;
    params.localRelax = true;
    params.localRelaxChartBracket = true;
    params.localRelaxQp = true;
    params.placementLaw = law;
    params.postLoopHeightSolve = post;
    return buildCanonicalSurface(chart, params);
  };
  for (const int law : {0, 9})
  {
    const CanonicalSurface plain = run(law, false);
    const CanonicalSurface first = run(law, true);
    const CanonicalSurface second = run(law, true);
    CHECK(plain.stats.inserted >= 1);
    CHECK(first.stats.inserted == plain.stats.inserted);
    CHECK(first.stats.postLoop.calls == 1);
    CHECK(first.stats.postLoop.written >= 1);
    CHECK(first.audit.size() == plain.audit.size());
    CHECK(first.input.nodes == second.input.nodes);
    CHECK(first.input.depth == second.input.depth);
    CHECK(first.tin.ct.mesh.triangles.size() == second.tin.ct.mesh.triangles.size());
    CHECK(first.tin.ct.mesh.vertices == second.tin.ct.mesh.vertices);
    CHECK(first.tin.depth == second.tin.depth);
    CHECK(first.input.nodes == plain.input.nodes);
    double maxDelta = 0.0;
    for (std::size_t i = 0; i < first.input.depth.size(); ++i)
    {
      maxDelta = std::max(maxDelta, std::abs(first.input.depth[i] - plain.input.depth[i]));
    }
    CHECK(maxDelta > 1e-6);
    for (std::size_t i = 0; i < static_cast<std::size_t>(first.originalNodeCount); ++i)
    {
      CHECK(first.input.nodes[i] == baseIn.nodes[i]);
      CHECK(first.input.depth[i] == baseIn.depth[i]);
    }
    std::map<std::pair<std::int64_t, std::int64_t>, AuditRow> inserted;
    for (const AuditRow &r : first.audit)
    {
      if (r.event == AuditEvent::Inserted)
      {
        const Point identity = identityOf(r);
        inserted[{identity.x, identity.y}] = r;
      }
    }
    CHECK(inserted.size() == static_cast<std::size_t>(first.stats.inserted));
    bool bracketsHeld = true;
    for (std::size_t i = static_cast<std::size_t>(first.originalNodeCount); i < first.input.nodes.size(); ++i)
    {
      const Point &p = first.input.nodes[i];
      const auto it = inserted.find({p.x, p.y});
      if (it == inserted.end())
      {
        bracketsHeld = false;
        continue;
      }
      const double z = first.input.depth[i];
      bracketsHeld = bracketsHeld && z >= it->second.bracketLo && z <= it->second.bracketHi;
    }
    CHECK(bracketsHeld);
    const TinField tin = first.tin;
    const std::vector<double> levels = densifiedLevels(chart, DensifyParams{});
    const std::vector<IsoLevel> isos =
        densifyAdaptive(tin, chart.scaleX, DensifyParams{}, levels, landFaceMask(tin, chart));
    const IsobathInvariantStats iso = checkIsobathInvariants(tin, chart, isos);
    CHECK(iso.danglingInteriorEnds == 0);
    CHECK(iso.isobathOnLand == 0);
  }
}

// #232 lab relocation: opt-in post-loop ODT moves free vertices only, keeps the vertex count, exact
// originals, constraints, determinism and #151 invariants; default (0 passes) leaves the surface alone.
LL_TEST(insert_scheduler_post_loop_odt_relocation_same_count_and_invariants)
{
  const SparseChart chart = readChart(std::string(LEADLINE_FIXTURES_DIR) + "/real/enc_us5ny1cm_sub.chart");
  const CdtInput baseIn = cdtInputFromChart(chart);
  const auto run = [&chart](int iters)
  {
    SchedulerParams params;
    params.budget = 80;
    params.postLoopOdtIters = iters;
    return buildCanonicalSurface(chart, params);
  };
  const CanonicalSurface plain = run(0);
  const CanonicalSurface first = run(1);
  const CanonicalSurface second = run(1);
  CHECK(plain.stats.inserted >= 1);
  CHECK(first.stats.inserted == plain.stats.inserted);
  CHECK(first.input.nodes.size() == plain.input.nodes.size());
  CHECK(first.input.nodes == second.input.nodes && first.input.depth == second.input.depth);
  CHECK(first.tin.ct.mesh.triangles.size() == second.tin.ct.mesh.triangles.size());
  for (std::size_t i = 0; i < static_cast<std::size_t>(first.originalNodeCount); ++i)
  {
    CHECK(first.input.nodes[i] == baseIn.nodes[i]);
    CHECK(first.input.depth[i] == baseIn.depth[i]);
  }
  bool moved = false;
  for (std::size_t i = static_cast<std::size_t>(first.originalNodeCount); i < first.input.nodes.size(); ++i)
  {
    moved = moved || first.input.nodes[i] != plain.input.nodes[i];
  }
  CHECK(moved);
  CHECK(constraintEdges(first.tin.ct) == constraintEdges(delaunayConstrained(baseIn.nodes, baseIn.constraints)));
  const CdtLegality legal = cdtLegality(first.tin.ct);
  CHECK(legal.inverted == 0 && legal.badIncidence == 0 && legal.nonDelaunay == 0 && legal.missingConstraints == 0);
  const std::vector<double> levels = densifiedLevels(chart, DensifyParams{});
  const std::vector<IsoLevel> isos =
      densifyAdaptive(first.tin, chart.scaleX, DensifyParams{}, levels, landFaceMask(first.tin, chart));
  const IsobathInvariantStats iso = checkIsobathInvariants(first.tin, chart, isos);
  CHECK(iso.danglingInteriorEnds == 0);
  CHECK(iso.isobathOnLand == 0);
}

// #232 lab slope-target controls: mode and weight flags reach the local QP, change settled free
// heights from the default without moving originals or breaking brackets/#151 invariants.
LL_TEST(insert_scheduler_slope_target_flags_change_settled_heights)
{
  const SparseChart chart = readChart(std::string(LEADLINE_FIXTURES_DIR) + "/real/enc_us5ny1cm_sub.chart");
  const CdtInput baseIn = cdtInputFromChart(chart);
  const auto run = [&chart](int mode, double weight)
  {
    SchedulerParams params;
    params.budget = 40;
    params.localRelax = true;
    params.localRelaxChartBracket = true;
    params.localRelaxQp = true;
    params.slopeTargetMode = mode;
    params.slopeWeight = weight;
    return buildCanonicalSurface(chart, params);
  };
  const CanonicalSurface base = run(0, 2.0);
  const CanonicalSurface harmonic = run(1, 2.0);
  const CanonicalSurface noSlope = run(0, 0.0);
  CHECK(base.stats.inserted >= 1);
  const auto maxDepthDelta = [](const CanonicalSurface &a, const CanonicalSurface &b)
  {
    if (a.input.nodes.size() != b.input.nodes.size())
    {
      return 1e300;
    }
    double worst = 0.0;
    for (std::size_t i = 0; i < a.input.depth.size(); ++i)
    {
      worst = std::max(worst, std::abs(a.input.depth[i] - b.input.depth[i]));
    }
    return worst;
  };
  CHECK(maxDepthDelta(base, harmonic) > 1e-8);
  CHECK(maxDepthDelta(base, noSlope) > 1e-8);
  for (const CanonicalSurface *s : {&base, &harmonic, &noSlope})
  {
    CHECK(s->stats.inserted >= 1);
    for (std::size_t i = 0; i < static_cast<std::size_t>(s->originalNodeCount); ++i)
    {
      CHECK(s->input.nodes[i] == baseIn.nodes[i]);
      CHECK(s->input.depth[i] == baseIn.depth[i]);
    }
    const std::vector<double> levels = densifiedLevels(chart, DensifyParams{});
    const std::vector<IsoLevel> isos =
        densifyAdaptive(s->tin, chart.scaleX, DensifyParams{}, levels, landFaceMask(s->tin, chart));
    const IsobathInvariantStats iso = checkIsobathInvariants(s->tin, chart, isos);
    CHECK(iso.danglingInteriorEnds == 0);
    CHECK(iso.isobathOnLand == 0);
  }
}

// #232 correction loop negative control: a regular planar square with a constrained diagonal has no
// DDT wrinkle (zero ABN reduction) and no constrained thin fan, so modes 1 and 2 change nothing.
LL_TEST(correction_loop_regular_mesh_negative_control)
{
  CdtInput in;
  in.nodes = {Point{0, 0}, Point{1000, 0}, Point{1000, 1000}, Point{0, 1000}};
  in.depth = {10.0, 10.0, 10.0, 10.0};
  in.wallNode = {false, false, false, false};
  in.constraints = {ConstraintSegment{0, 2, false}};
  SparseChart chart;
  chart.scaleX = 1.0;
  chart.scaleY = 1.0;
  const auto run = [&](int mode)
  {
    SchedulerParams params;
    params.budget = 4;
    params.correctionLoopMode = mode;
    InsertScheduler sched(in, {}, chart, params);
    sched.run();
    return sched.stats();
  };
  const SchedulerStats base = run(0);
  for (const int mode : {1, 2, 3})
  {
    const SchedulerStats st = run(mode);
    CHECK(st.inserted == base.inserted);
    CHECK(st.correction.flips == 0);
    CHECK(st.correction.forced == 0);
    CHECK(st.correction.added == 0);
    CHECK(st.correction.removed == 0);
    CHECK(st.correction.sites == 0);
  }
}

// #232 correction loop: synthetic constrained thin fan (A(0,0)-B(1000,0) locked diagonal, C above,
// a thinner neighbour below). Mode 2 triggers exactly one forced point, deterministic, strictly
// interior, bracket-valid, originals/constraints exact; the extreme neighbour alone fails the stop rule.
CdtInput thinFanInput()
{
  CdtInput in;
  in.nodes = {Point{0, 0}, Point{1000, 0}, Point{500, -1}, Point{300, 200}};
  in.depth = {10.0, 10.0, 12.0, 8.0};
  in.wallNode = {false, false, false, false};
  in.constraints = {ConstraintSegment{0, 1, false}};
  return in;
}

LL_TEST(correction_loop_forced_trigger_determinism_and_stop_rule)
{
  const CdtInput in = thinFanInput();
  const Quantizer quant(1.0, 1.0, 0.0, 0.0);
  SparseChart chart;
  chart.scaleX = 1.0;
  chart.scaleY = 1.0;
  const LiveCdt live(in);
  const std::vector<CorrectionSite> sitesA = selectCorrectionSites(live, quant, 4);
  const std::vector<CorrectionSite> sitesB = selectCorrectionSites(live, quant, 4);
  REQUIRE(sitesA.size() == 1);
  CHECK(sitesA[0].face == sitesB[0].face);
  const std::optional<CorrectionForcedChoice> choice = chooseCorrectionForcedPoint(live, quant, sitesA[0].face);
  REQUIRE(choice.has_value());
  const P1Triangle tri = live.faceP1(sitesA[0].face);
  CHECK(strictlyInsideTriangle(tri.a, tri.b, tri.c, choice->point));
  CHECK(choice->destroyed > 0.0);
  CHECK(choice->spacingM >=
        0.05 *
            std::min({std::hypot(static_cast<double>(tri.a.x - tri.b.x), static_cast<double>(tri.a.y - tri.b.y)),
                      std::hypot(static_cast<double>(tri.b.x - tri.c.x), static_cast<double>(tri.b.y - tri.c.y)),
                      std::hypot(static_cast<double>(tri.c.x - tri.a.x), static_cast<double>(tri.c.y - tri.a.y))}) *
            (1.0 - 1e-9));
  // The thinner neighbour (vertex y = -1) cannot be split without all-sliver children or worse angles.
  int extremeFace = -1;
  for (int f = 0; f < live.faceCount(); ++f)
  {
    const P1Triangle t = live.faceP1(f);
    if (t.a.y < 0 || t.b.y < 0 || t.c.y < 0)
    {
      extremeFace = f;
    }
  }
  REQUIRE(extremeFace >= 0);
  CHECK(!chooseCorrectionForcedPoint(live, quant, extremeFace).has_value());

  const auto run = [&]()
  {
    SchedulerParams params;
    params.budget = 10;
    params.profileSpanning = false;
    params.localRelax = false;
    params.correctionLoopMode = 2;
    auto sched = std::make_unique<InsertScheduler>(in, std::vector<EvidenceSource>{}, chart, params);
    sched->run();
    return sched;
  };
  std::unique_ptr<InsertScheduler> a = run();
  std::unique_ptr<InsertScheduler> b = run();
  const SchedulerStats &st = a->stats();
  CHECK(st.correction.sites == 1);
  CHECK(st.correction.forced == 1);
  CHECK(st.correction.added == 1);
  CHECK(st.correction.removed == 0);
  CHECK(st.correction.flips == 0);
  CHECK(st.inserted == 1);
  CHECK(st.insertedForced == 1);
  CHECK(st.correction.flips == b->stats().correction.flips);
  CHECK(st.correction.forced == b->stats().correction.forced);
  CHECK(st.correction.added == b->stats().correction.added);
  CHECK(st.correction.removed == b->stats().correction.removed);
  CHECK(sameAudit(a->audit(), b->audit()));
  CHECK(a->input().nodes == b->input().nodes && a->input().depth == b->input().depth);
  CHECK(a->input().nodes.size() == in.nodes.size() + 1);
  CHECK(a->input().nodes[in.nodes.size()] == choice->point);
  for (std::size_t i = 0; i < in.nodes.size(); ++i)
  {
    CHECK(a->input().nodes[i] == in.nodes[i]);
    CHECK(a->input().depth[i] == in.depth[i]);
  }
  CHECK(a->input().depth.back() >= 8.0 && a->input().depth.back() <= 10.0);
  CHECK(constraintEdges(a->tin().ct) == constraintEdges(delaunayConstrained(in.nodes, in.constraints)));
}

// #232 correction loop flips-only positive control: a small non-coplanar grid has free DDT swaps at
// chart scale 100. Mode 1 changes the mesh at equal vertex count, preserves originals/constraints,
// all faces CCW and is deterministic; default mode 0 stays untouched. Mode 3 is the restricted
// criterion variant and keeps the same invariants (positive control: flips > 0, deterministic).
CdtInput correctionFlipGridInput()
{
  CdtInput in;
  for (int y = 0; y < 5; ++y)
  {
    for (int x = 0; x < 5; ++x)
    {
      in.nodes.push_back(Point{x * 100, y * 100});
      in.depth.push_back(10.0 * static_cast<double>(x % 2) + 5.0 * static_cast<double>(y % 2) +
                         ((x == 2 && y == 2) ? 40.0 : 0.0));
      in.wallNode.push_back(false);
    }
  }
  for (int x = 0; x < 4; ++x)
  {
    in.constraints.push_back(ConstraintSegment{x + 10, x + 11, false});
  }
  return in;
}

void checkGridSwapResult(const CdtInput &in, const InsertScheduler &plain, const InsertScheduler &a,
                         const InsertScheduler &b)
{
  CHECK(a.stats().correction.flips > 0);
  CHECK(a.stats().correction.forced == 0);
  CHECK(a.stats().correction.added == 0);
  CHECK(a.stats().correction.removed == 0);
  CHECK(a.stats().inserted == plain.stats().inserted);
  CHECK(a.input().nodes.size() == plain.input().nodes.size());
  CHECK(a.input().nodes == b.input().nodes && a.input().depth == b.input().depth);
  CHECK(sameAudit(a.audit(), b.audit()));
  CHECK(constraintEdges(a.tin().ct) == constraintEdges(delaunayConstrained(in.nodes, in.constraints)));
  const TinField tin = a.tin();
  for (const Triangle &t : tin.ct.mesh.triangles)
  {
    CHECK(orient2d(tin.ct.mesh.vertices[static_cast<std::size_t>(t.a)],
                   tin.ct.mesh.vertices[static_cast<std::size_t>(t.b)],
                   tin.ct.mesh.vertices[static_cast<std::size_t>(t.c)]) > 0);
  }
  for (std::size_t i = 0; i < in.nodes.size(); ++i)
  {
    CHECK(tin.ct.mesh.vertices[i] == in.nodes[i]);
    CHECK(tin.depth[i] == in.depth[i]);
  }
}

LL_TEST(correction_loop_flips_deterministic_constraints_and_vertex_count)
{
  const CdtInput in = correctionFlipGridInput();
  SparseChart chart;
  chart.scaleX = 100.0;
  chart.scaleY = 100.0;
  const auto run = [&](int mode)
  {
    SchedulerParams params;
    params.budget = 0;
    params.correctionLoopMode = mode;
    auto sched = std::make_unique<InsertScheduler>(in, std::vector<EvidenceSource>{}, chart, params);
    sched->run();
    return sched;
  };
  std::unique_ptr<InsertScheduler> plain = run(0);
  std::unique_ptr<InsertScheduler> a = run(1);
  std::unique_ptr<InsertScheduler> b = run(1);
  checkGridSwapResult(in, *plain, *a, *b);

  std::unique_ptr<InsertScheduler> ra = run(3);
  std::unique_ptr<InsertScheduler> rb = run(3);
  checkGridSwapResult(in, *plain, *ra, *rb);
  CHECK(ra->stats().insertedForced == 0);
  CHECK(ra->stats().correction.sites == 0);
}

// #232 correction loop on the real ENC fixture: modes 1 and 2 keep the budget vertex count, equal
// flips/forced/added/removed accounting, exact originals, constraints, brackets, determinism and the
// #151 invariants; mode 2 fires one forced vertex (counted in the 80-vertex budget).
LL_TEST(correction_loop_real_fixture_budget_brackets_and_invariants)
{
  const SparseChart chart = readChart(std::string(LEADLINE_FIXTURES_DIR) + "/real/enc_us5ny1cm_sub.chart");
  const CdtInput baseIn = cdtInputFromChart(chart);
  const auto run = [&chart](int mode)
  {
    SchedulerParams params;
    params.budget = 80;
    params.profileSpanning = true;
    params.localRelax = true;
    params.localRelaxChartBracket = true;
    params.localRelaxQp = true;
    params.correctionLoopMode = mode;
    return buildCanonicalSurface(chart, params);
  };
  const CanonicalSurface plain = run(0);
  const CanonicalSurface first = run(2);
  const CanonicalSurface second = run(2);
  CHECK(plain.stats.inserted == 80);
  CHECK(first.stats.inserted == plain.stats.inserted);
  CHECK(first.stats.correction.forced >= 1);
  CHECK(first.stats.correction.added == first.stats.correction.forced);
  CHECK(first.stats.correction.removed == 0);
  CHECK(first.stats.insertedForced == first.stats.correction.forced);
  CHECK(first.stats.correction.flips == second.stats.correction.flips);
  CHECK(first.stats.correction.forced == second.stats.correction.forced);
  CHECK(first.stats.correction.added == second.stats.correction.added);
  CHECK(first.stats.correction.removed == second.stats.correction.removed);
  CHECK(first.input.nodes == second.input.nodes && first.input.depth == second.input.depth);
  CHECK(first.tin.ct.mesh.triangles.size() == second.tin.ct.mesh.triangles.size());
  CHECK(first.tin.ct.mesh.vertices == second.tin.ct.mesh.vertices);
  CHECK(first.tin.depth == second.tin.depth);
  for (std::size_t i = 0; i < static_cast<std::size_t>(first.originalNodeCount); ++i)
  {
    CHECK(first.input.nodes[i] == baseIn.nodes[i]);
    CHECK(first.input.depth[i] == baseIn.depth[i]);
  }
  std::map<std::pair<std::int64_t, std::int64_t>, AuditRow> inserted;
  for (const AuditRow &r : first.audit)
  {
    if (r.event == AuditEvent::Inserted)
    {
      const Point identity = identityOf(r);
      inserted[{identity.x, identity.y}] = r;
    }
  }
  CHECK(inserted.size() == static_cast<std::size_t>(first.stats.inserted));
  bool bracketsHeld = true;
  for (std::size_t i = static_cast<std::size_t>(first.originalNodeCount); i < first.input.nodes.size(); ++i)
  {
    const Point &p = first.input.nodes[i];
    const auto it = inserted.find({p.x, p.y});
    if (it == inserted.end())
    {
      bracketsHeld = false;
      continue;
    }
    const double z = first.input.depth[i];
    bracketsHeld = bracketsHeld && z >= it->second.bracketLo && z <= it->second.bracketHi;
  }
  CHECK(bracketsHeld);
  const std::vector<double> levels = densifiedLevels(chart, DensifyParams{});
  const std::vector<IsoLevel> isos =
      densifyAdaptive(first.tin, chart.scaleX, DensifyParams{}, levels, landFaceMask(first.tin, chart));
  const IsobathInvariantStats iso = checkIsobathInvariants(first.tin, chart, isos);
  CHECK(iso.danglingInteriorEnds == 0);
  CHECK(iso.isobathOnLand == 0);
  CHECK(constraintEdges(first.tin.ct) == constraintEdges(delaunayConstrained(baseIn.nodes, baseIn.constraints)));
}

// #232 restricted correction loop (mode 3) on the real ENC fixture: swaps only (no forced vertex),
// equal budget count, deterministic rerun, exact originals/constraints, brackets held and #151 zero.
LL_TEST(correction_loop_restricted_real_fixture_budget_brackets_and_invariants)
{
  const SparseChart chart = readChart(std::string(LEADLINE_FIXTURES_DIR) + "/real/enc_us5ny1cm_sub.chart");
  const CdtInput baseIn = cdtInputFromChart(chart);
  const auto run = [&chart]()
  {
    SchedulerParams params;
    params.budget = 80;
    params.profileSpanning = true;
    params.localRelax = true;
    params.localRelaxChartBracket = true;
    params.localRelaxQp = true;
    params.correctionLoopMode = 3;
    return buildCanonicalSurface(chart, params);
  };
  const CanonicalSurface first = run();
  const CanonicalSurface second = run();
  CHECK(first.stats.inserted == 80);
  CHECK(first.stats.inserted == second.stats.inserted);
  CHECK(first.stats.correction.forced == 0);
  CHECK(first.stats.correction.added == 0);
  CHECK(first.stats.correction.removed == 0);
  CHECK(first.stats.correction.sites == 0);
  CHECK(first.stats.insertedForced == 0);
  CHECK(first.stats.correction.flips == second.stats.correction.flips);
  CHECK(first.input.nodes == second.input.nodes && first.input.depth == second.input.depth);
  CHECK(first.tin.ct.mesh.triangles.size() == second.tin.ct.mesh.triangles.size());
  CHECK(first.tin.ct.mesh.vertices == second.tin.ct.mesh.vertices);
  CHECK(first.tin.depth == second.tin.depth);
  for (std::size_t i = 0; i < static_cast<std::size_t>(first.originalNodeCount); ++i)
  {
    CHECK(first.input.nodes[i] == baseIn.nodes[i]);
    CHECK(first.input.depth[i] == baseIn.depth[i]);
  }
  std::map<std::pair<std::int64_t, std::int64_t>, AuditRow> inserted;
  for (const AuditRow &r : first.audit)
  {
    if (r.event == AuditEvent::Inserted)
    {
      const Point identity = identityOf(r);
      inserted[{identity.x, identity.y}] = r;
    }
  }
  CHECK(inserted.size() == static_cast<std::size_t>(first.stats.inserted));
  bool bracketsHeld = true;
  for (std::size_t i = static_cast<std::size_t>(first.originalNodeCount); i < first.input.nodes.size(); ++i)
  {
    const Point &p = first.input.nodes[i];
    const auto it = inserted.find({p.x, p.y});
    if (it == inserted.end())
    {
      bracketsHeld = false;
      continue;
    }
    const double z = first.input.depth[i];
    bracketsHeld = bracketsHeld && z >= it->second.bracketLo && z <= it->second.bracketHi;
  }
  CHECK(bracketsHeld);
  const std::vector<double> levels = densifiedLevels(chart, DensifyParams{});
  const std::vector<IsoLevel> isos =
      densifyAdaptive(first.tin, chart.scaleX, DensifyParams{}, levels, landFaceMask(first.tin, chart));
  const IsobathInvariantStats iso = checkIsobathInvariants(first.tin, chart, isos);
  CHECK(iso.danglingInteriorEnds == 0);
  CHECK(iso.isobathOnLand == 0);
  CHECK(constraintEdges(first.tin.ct) == constraintEdges(delaunayConstrained(baseIn.nodes, baseIn.constraints)));
}

// #232 mode 4: chart-TIN slice break trigger, thin-owner gate, finer cavity-overlap lattice, old
// neighbour stop rule and local chart-rung bracket. The synthetic 4-face mesh has a sharp free-edge
// contour kink (turn > 50 deg) and a very thin owner fan; the first three break sites are rejected
// by the stop rule except the third, which places one strictly interior forced vertex. The arm is
// deterministic and keeps originals exact, CCW faces, equal vertex count and the bound bracket.
LL_TEST(correction_loop_mode4_slice_forced_trigger_placement_and_stop_rule)
{
  CdtInput in;
  in.nodes = {Point{0, 0}, Point{1000, 0}, Point{1000, 200}, Point{0, 200}, Point{10, 5}};
  in.depth = {0.0, 10.0, 10.0, 5.0, 10.0};
  in.wallNode = {false, false, false, false, false};
  SparseChart chart;
  chart.scaleX = 1.0;
  chart.scaleY = 1.0;
  chart.contours.push_back(Contour{0.0, {}});
  chart.contours.push_back(Contour{10.0, {}});
  const Quantizer quant(1.0, 1.0, 0.0, 0.0);
  const LiveCdt live(in);
  std::vector<bool> skipFace;
  const std::vector<double> levels{0.0, 10.0};
  const SliceSiteQuery query{live, quant, levels, skipFace};
  const std::vector<CorrectionSite> first = selectSliceCorrectionSites(query, 4);
  const std::vector<CorrectionSite> second = selectSliceCorrectionSites(query, 4);
  REQUIRE(first.size() == 4);
  for (std::size_t i = 0; i < first.size(); ++i)
  {
    CHECK(first[i].x == second[i].x && first[i].y == second[i].y);
    CHECK(first[i].level == second[i].level && first[i].turn == second[i].turn);
  }
  CHECK(first[0].turn > 50.0 && first[0].turn >= first[1].turn);
  const int owner = findCorrectionSliceOwner(live, quant, first[2]);
  REQUIRE(owner >= 0);
  const std::optional<CorrectionForcedChoice> choice = chooseSliceForcedPoint(live, quant, owner);
  REQUIRE(choice.has_value());
  const P1Triangle tri = live.faceP1(owner);
  CHECK(strictlyInsideTriangle(tri.a, tri.b, tri.c, choice->point));
  CHECK(choice->destroyed > 0.0);
  CHECK(choice->ownerMinDeg < 30.0 || choice->ownerMaxDeg > 120.0);
  CHECK(!chooseSliceForcedPoint(live, quant, findCorrectionSliceOwner(live, quant, first[0])).has_value());
  CHECK(!chooseSliceForcedPoint(live, quant, findCorrectionSliceOwner(live, quant, first[1])).has_value());

  const auto run = [&]()
  {
    SchedulerParams params;
    params.budget = 384;
    params.profileSpanning = false;
    params.localRelax = false;
    params.correctionLoopMode = 4;
    auto sched = std::make_unique<InsertScheduler>(in, std::vector<EvidenceSource>{}, chart, params);
    sched->run();
    return sched;
  };
  std::unique_ptr<InsertScheduler> a = run();
  std::unique_ptr<InsertScheduler> b = run();
  const SchedulerStats &st = a->stats();
  CHECK(st.correction.flips == 0);
  CHECK(st.correction.sites == 3);
  CHECK(st.correction.forced == 1);
  CHECK(st.correction.rejected == 2);
  CHECK(st.correction.added == 1);
  CHECK(st.correction.removed == 0);
  CHECK(st.inserted == 1);
  CHECK(st.insertedForced == 1);
  CHECK(sameAudit(a->audit(), b->audit()));
  CHECK(a->input().nodes == b->input().nodes && a->input().depth == b->input().depth);
  CHECK(a->input().nodes.size() == in.nodes.size() + 1);
  CHECK(a->input().nodes.back() == choice->point);
  for (std::size_t i = 0; i < in.nodes.size(); ++i)
  {
    CHECK(a->input().nodes[i] == in.nodes[i]);
    CHECK(a->input().depth[i] == in.depth[i]);
  }
  const TinField tin = a->tin();
  for (const Triangle &t : tin.ct.mesh.triangles)
  {
    CHECK(orient2d(tin.ct.mesh.vertices[static_cast<std::size_t>(t.a)],
                   tin.ct.mesh.vertices[static_cast<std::size_t>(t.b)],
                   tin.ct.mesh.vertices[static_cast<std::size_t>(t.c)]) > 0);
  }
  const double z = a->input().depth.back();
  const double eps = strip_detail::kBracketEps * 10.0;
  CHECK(std::abs(z - first[2].level) < 1e-12);
  CHECK(z > 0.0 && z < 10.0);
  const AuditRow *forcedRow = nullptr;
  for (const AuditRow &r : a->audit())
  {
    if (r.event == AuditEvent::Inserted)
    {
      forcedRow = &r;
    }
  }
  REQUIRE(forcedRow != nullptr);
  CHECK(std::abs(forcedRow->bracketLo - eps) < 1e-9);
  CHECK(std::abs(forcedRow->bracketHi - (10.0 - eps)) < 1e-9);
  CHECK(z >= forcedRow->bracketLo && z <= forcedRow->bracketHi);
}

// #232 mode 4 on the real ENC fixture: deterministic selection/audit/TIN, equal budget vertex count,
// exact originals and constraints, height brackets, CCW legality and #151 invariants.
LL_TEST(correction_loop_mode4_real_fixture_invariants)
{
  const SparseChart chart = readChart(std::string(LEADLINE_FIXTURES_DIR) + "/real/enc_us5ny1cm_sub.chart");
  const CdtInput baseIn = cdtInputFromChart(chart);
  const auto run = [&chart]()
  {
    SchedulerParams params;
    params.budget = 80;
    params.profileSpanning = true;
    params.localRelax = true;
    params.localRelaxChartBracket = true;
    params.localRelaxQp = true;
    params.correctionLoopMode = 4;
    return buildCanonicalSurface(chart, params);
  };
  const CanonicalSurface first = run();
  const CanonicalSurface second = run();
  CHECK(first.stats.inserted == 80);
  CHECK(first.stats.correction.sites >= 1);
  CHECK(first.stats.correction.forced + first.stats.correction.rejected == first.stats.correction.sites);
  CHECK(first.stats.correction.added == first.stats.correction.forced);
  CHECK(first.stats.correction.removed == 0);
  CHECK(first.stats.insertedForced == first.stats.correction.forced);
  CHECK(first.stats.correction.flips == second.stats.correction.flips);
  CHECK(first.stats.correction.forced == second.stats.correction.forced);
  CHECK(first.stats.correction.rejected == second.stats.correction.rejected);
  CHECK(first.input.nodes == second.input.nodes && first.input.depth == second.input.depth);
  CHECK(first.tin.ct.mesh.vertices == second.tin.ct.mesh.vertices);
  CHECK(first.tin.depth == second.tin.depth);
  for (std::size_t i = 0; i < static_cast<std::size_t>(first.originalNodeCount); ++i)
  {
    CHECK(first.input.nodes[i] == baseIn.nodes[i]);
    CHECK(first.input.depth[i] == baseIn.depth[i]);
  }
  const std::vector<double> levels = densifiedLevels(chart, DensifyParams{});
  const std::vector<IsoLevel> isos =
      densifyAdaptive(first.tin, chart.scaleX, DensifyParams{}, levels, landFaceMask(first.tin, chart));
  const IsobathInvariantStats iso = checkIsobathInvariants(first.tin, chart, isos);
  CHECK(iso.danglingInteriorEnds == 0);
  CHECK(iso.isobathOnLand == 0);
  CHECK(constraintEdges(first.tin.ct) == constraintEdges(delaunayConstrained(baseIn.nodes, baseIn.constraints)));
}
