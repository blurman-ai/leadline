#include "interpolate/insert_scheduler.h"

#include <cmath>
#include <utility>

#include "land_mask.h"
#include "predicates.h"
#include "profile/profiler.h"

namespace leadline
{

namespace
{

std::pair<std::int64_t, std::int64_t> keyOf(const Point &p) { return {p.x, p.y}; }

std::size_t reasonIndex(RejectReason reason) { return static_cast<std::size_t>(reason); }

// A refusal no later topology change can repair: the identity is banned for the rest of the run.
bool permanent(RejectReason reason) { return reason != RejectReason::StaleOwner && reason != RejectReason::Geometry; }

// Bucket size of the spacing grid: the chart's own contour-vertex scale.
double gridCellM(const CdtInput &in, const Quantizer &quant)
{
  return std::max(strip_detail::medianLinkM(in, quant), 1.0);
}

// An undirected TIN edge by vertex index; the key that makes the per-vertex spacing mean exact.
using VertexEdge = std::pair<int, int>;

VertexEdge vertexEdge(int u, int v) { return {std::min(u, v), std::max(u, v)}; }

const char *const kRejectReasonNames[kRejectReasonCount] = {"none",           "stale_owner", "geometry", "duplicate",
                                                            "bracket",        "land",        "spacing",  "no_height",
                                                            "sounding_guard", "no_scale"};

bool landHit(const LandQuery &index, const Point &p)
{
  LL_PROFILE_SCOPE("insert_scheduler.validate_land");
  return index.contains(p);
}

bool spacingHit(const strip_detail::SpacingGrid &grid, const Point &p, double spacingM)
{
  LL_PROFILE_SCOPE("insert_scheduler.validate_spacing");
  return grid.tooClose(p, spacingM);
}

} // namespace

const char *insertKindName(InsertKind kind)
{
  switch (kind)
  {
  case InsertKind::CoarseFace:
    return "coarse_face";
  case InsertKind::FlatEar:
    return "flat_ear";
  case InsertKind::ClosedPocket:
    return "closed_pocket";
  }
  return "unknown";
}

const char *rejectReasonName(RejectReason reason) { return kRejectReasonNames[reasonIndex(reason)]; }

const char *auditEventName(AuditEvent event)
{
  switch (event)
  {
  case AuditEvent::Generated:
    return "generated";
  case AuditEvent::Inserted:
    return "inserted";
  case AuditEvent::Invalidated:
    return "invalidated";
  case AuditEvent::Regenerated:
    return "regenerated";
  case AuditEvent::GroupDropped:
    return "group_dropped";
  case AuditEvent::Rejected:
    return "rejected";
  }
  return "?";
}

InsertScheduler::InsertScheduler(const CdtInput &in, std::vector<EvidenceSource> sources, const SparseChart &chart,
                                 const SchedulerParams &params)
    : params_(params), originalNodeCount_(static_cast<int>(in.nodes.size())),
      quant_(chart.scaleX, chart.scaleY, chart.originX, chart.originY), mesh_(in), sources_(std::move(sources)),
      land_(chart.land), landIndex_(land_), grid_(in.nodes, quant_, gridCellM(in, quant_))
{
  LL_PROFILE_SCOPE("insert_scheduler.initial_census");
  for (const Point &p : in.nodes)
  {
    taken_.insert(keyOf(p));
  }
  measureOriginalSpacing(in.nodes.size());
  ownerSerial_.assign(static_cast<std::size_t>(mesh_.faceCount()), 0);
  for (int face = 0; face < mesh_.faceCount(); ++face)
  {
    generate(face);
  }
}

RejectReason InsertScheduler::validate(const InsertCandidate &cand) const
{
  LL_PROFILE_SCOPE("insert_scheduler.validate");
  if (cand.owner < 0 || cand.owner >= mesh_.faceCount() || mesh_.version(cand.owner) != cand.ownerVersion)
  {
    return RejectReason::StaleOwner;
  }
  const Triangle t = mesh_.face(cand.owner);
  if (!strictlyInsideTriangle(mesh_.vertex(t.a), mesh_.vertex(t.b), mesh_.vertex(t.c), cand.point.p))
  {
    return RejectReason::Geometry;
  }
  if (taken_.count(keyOf(cand.point.p)) != 0)
  {
    return RejectReason::Duplicate;
  }
  if (!land_.empty() && landHit(landIndex_, cand.point.p))
  {
    return RejectReason::Land;
  }
  if (spacingHit(grid_, cand.point.p, cand.spacingM))
  {
    return RejectReason::Spacing;
  }
  if (cand.point.z < cand.bracketLo || cand.point.z > cand.bracketHi)
  {
    return RejectReason::Bracket;
  }
  return RejectReason::None;
}

bool InsertScheduler::isLive(const InsertCandidate &cand) const
{
  return cand.owner >= 0 && cand.owner < static_cast<int>(ownerSerial_.size()) &&
         ownerSerial_[static_cast<std::size_t>(cand.owner)] == cand.serial;
}

void InsertScheduler::log(const InsertCandidate &cand, AuditEvent event, RejectReason reason, std::uint64_t link)
{
  audit_.push_back(AuditRow{stats_.inserted, cand.serial, cand.kind, cand.owner, cand.ownerVersion,
                            static_cast<double>(cand.point.p.x), static_cast<double>(cand.point.p.y), cand.point.z,
                            cand.bracketLo, cand.bracketHi, cand.benefitM, cand.stripProfileHeight,
                            cand.stripWarpedHeight, cand.priority, cand.meanEdgeM, cand.targetM, event, reason, link});
}

void InsertScheduler::refuse(const InsertCandidate &cand, RejectReason reason)
{
  if (isLive(cand))
  {
    ownerSerial_[static_cast<std::size_t>(cand.owner)] = 0;
  }
  if (permanent(reason))
  {
    banned_.insert(keyOf(cand.point.p));
  }
  ++stats_.rejected[reasonIndex(reason)];
  log(cand, AuditEvent::Rejected, reason, 0);
}

void InsertScheduler::refuseAt(const Proposal &proposal, InsertKind kind, int face)
{
  InsertCandidate refused;
  refused.kind = kind;
  refused.owner = face;
  refused.point.p = proposal.refusedAt;
  refuse(refused, proposal.refusal);
}

void InsertScheduler::measureOriginalSpacing(std::size_t nodeCount)
{
  std::vector<double> sum(nodeCount, 0.0);
  std::vector<int> degree(nodeCount, 0);
  std::set<VertexEdge> edges;
  for (int face = 0; face < mesh_.faceCount(); ++face)
  {
    const Triangle t = mesh_.face(face);
    edges.insert(vertexEdge(t.a, t.b));
    edges.insert(vertexEdge(t.b, t.c));
    edges.insert(vertexEdge(t.c, t.a));
  }
  for (const VertexEdge &e : edges)
  {
    const Point &a = mesh_.vertex(e.first);
    const Point &b = mesh_.vertex(e.second);
    const double len = strip_detail::worldLen(quant_, a.x - b.x, a.y - b.y);
    sum[static_cast<std::size_t>(e.first)] += len;
    sum[static_cast<std::size_t>(e.second)] += len;
    ++degree[static_cast<std::size_t>(e.first)];
    ++degree[static_cast<std::size_t>(e.second)];
  }
  origSpacing_.assign(nodeCount, 0.0);
  for (std::size_t i = 0; i < nodeCount; ++i)
  {
    // 0.0 only for a vertex with no incident edge: no local scale, so the density cap stays off there.
    origSpacing_[i] = degree[i] > 0 ? sum[i] / static_cast<double>(degree[i]) : 0.0;
  }
}

double InsertScheduler::triangleOriginalSpacing(const Triangle &t) const
{
  return (origSpacing_[static_cast<std::size_t>(t.a)] + origSpacing_[static_cast<std::size_t>(t.b)] +
          origSpacing_[static_cast<std::size_t>(t.c)]) /
         3.0;
}

std::optional<double> InsertScheduler::cappedSpacing(const InsertCandidate &cand) const
{
  if (params_.maxDepth > 0.0 && cand.point.z > params_.maxDepth)
  {
    return std::nullopt;
  }
  if (params_.maxDensityRatio <= 0.0 || cand.owner < 0 || cand.owner >= mesh_.faceCount())
  {
    return cand.spacingM; // live-owner check is validate()'s: a stale candidate must be refused there
  }
  const double h0 = triangleOriginalSpacing(mesh_.face(cand.owner));
  if (h0 <= 0.0)
  {
    return cand.spacingM;
  }
  const double hMin = h0 / std::sqrt(params_.maxDensityRatio);
  if (cand.meanEdgeM <= hMin)
  {
    return std::nullopt; // the face is already at the chart's own local density
  }
  return std::max(cand.spacingM, hMin);
}

void InsertScheduler::admit(const InsertCandidate &cand)
{
  LL_PROFILE_SCOPE("insert_scheduler.admit");
  if (banned_.count(keyOf(cand.point.p)) != 0)
  {
    return; // permanently refused earlier: the source re-proposed it, the scheduler stays silent
  }
  const std::optional<double> spacing = cappedSpacing(cand);
  if (!spacing.has_value())
  {
    return; // #197: the caps hold this need back without refusing its identity
  }
  InsertCandidate admitted = cand;
  admitted.spacingM = *spacing;
  const RejectReason reason = validate(admitted);
  if (reason != RejectReason::None)
  {
    refuse(cand, reason);
    return;
  }
  admitted.serial = ++serial_;
  const Key key = keyOf(admitted.point.p);
  std::uint64_t link = 0;
  const auto it = invalidated_.find(key);
  if (it != invalidated_.end())
  {
    link = it->second;
    invalidated_.erase(it);
    ++stats_.regenerated;
  }
  candidates_.push_back(admitted);
  ownerSerial_[static_cast<std::size_t>(admitted.owner)] = admitted.serial;
  heap_.push(Entry{admitted.benefitM, admitted.priority, admitted.serial});
  ++stats_.generated;
  log(admitted, link != 0 ? AuditEvent::Regenerated : AuditEvent::Generated, RejectReason::None, link);
}

// Ask the registered sources for face `face` of the current mesh. A face holds at most one live
// candidate: the first source that proposes on it owns it.
void InsertScheduler::generate(int face)
{
  LL_PROFILE_SCOPE("insert_scheduler.generate");
  if (face >= static_cast<int>(ownerSerial_.size()))
  {
    ownerSerial_.resize(static_cast<std::size_t>(mesh_.faceCount()), 0);
  }
  for (const EvidenceSource &source : sources_)
  {
    Proposal proposal;
    {
      LL_PROFILE_SCOPE("insert_scheduler.evidence_propose");
      proposal = source.propose(mesh_, face);
    }
    if (proposal.candidate.has_value())
    {
      admit(*proposal.candidate);
      return;
    }
    if (proposal.refusal != RejectReason::None)
    {
      refuseAt(proposal, source.kind, face);
      return;
    }
  }
}

void InsertScheduler::invalidate(int face)
{
  const std::uint64_t serial = ownerSerial_[static_cast<std::size_t>(face)];
  if (serial == 0)
  {
    return;
  }
  const InsertCandidate &cand = candidates_[serial - 1];
  log(cand, AuditEvent::Invalidated, RejectReason::None, 0);
  invalidated_[keyOf(cand.point.p)] = serial;
  ownerSerial_[static_cast<std::size_t>(face)] = 0;
  ++stats_.invalidated;
}

std::optional<InsertCandidate> InsertScheduler::next()
{
  LL_PROFILE_SCOPE("insert_scheduler.next");
  while (!heap_.empty())
  {
    const Entry entry = heap_.top();
    heap_.pop();
    const InsertCandidate cand = candidates_[entry.serial - 1];
    if (!isLive(cand))
    {
      continue; // superseded by a regeneration or already invalidated: lazy deletion
    }
    const RejectReason reason = validate(cand);
    if (reason == RejectReason::None)
    {
      return cand;
    }
    refuse(cand, reason);
  }
  return std::nullopt;
}

void InsertScheduler::dropGroup(const InsertCandidate &cand)
{
  for (const InsertPoint &member : cand.group)
  {
    InsertCandidate dropped = cand;
    dropped.point = member;
    dropped.group.clear();
    ++stats_.groupDropped;
    log(dropped, AuditEvent::GroupDropped, RejectReason::None, 0);
  }
}

// After one insertion: drop what the changed faces owned, propose anew on the newborn and touched.
void InsertScheduler::repair(const TopologyChange &change)
{
  LL_PROFILE_SCOPE("insert_scheduler.repair");
  for (const int face : change.vanished)
  {
    invalidate(face);
  }
  for (const int face : change.ring)
  {
    invalidate(face);
  }
  for (const int face : change.created)
  {
    generate(face);
  }
  for (const int face : change.ring)
  {
    generate(face);
  }
}

// The one insertion operator. A candidate that fails validate() here is refused, never inserted.
void InsertScheduler::insert(const InsertCandidate &cand)
{
  LL_PROFILE_SCOPE("insert_scheduler.insert");
  const InsertCandidate taken = cand; // commit() and repair() below append to candidates_
  const RejectReason reason = validate(taken);
  if (reason != RejectReason::None)
  {
    refuse(taken, reason);
    return;
  }
  const Triangle parent = mesh_.face(taken.owner); // the face that is about to be split
  TopologyChange change;
  int insertedNode = -1;
  {
    LL_PROFILE_SCOPE("insert_scheduler.mesh_insert");
    insertedNode = mesh_.insert(taken.point.p, taken.point.z, taken.owner, change);
  }
  if (insertedNode < 0)
  {
    refuse(taken, RejectReason::Geometry);
    return;
  }
  origSpacing_.push_back(triangleOriginalSpacing(parent)); // LiveCdt appends: index == origSpacing_.size()
  commit(taken);
  dropGroup(taken);
  repair(change);
}

// The winner is a node now: its slot's candidate is consumed, its identity is taken, the journal
// records the insertion.
void InsertScheduler::commit(const InsertCandidate &taken)
{
  ownerSerial_[static_cast<std::size_t>(taken.owner)] = 0;
  ownerSerial_.resize(static_cast<std::size_t>(mesh_.faceCount()), 0);
  const Key key = keyOf(taken.point.p);
  taken_.insert(key);
  grid_.add(taken.point.p);
  invalidated_.erase(key);
  log(taken, AuditEvent::Inserted, RejectReason::None, 0);
  ++stats_.inserted;
  if (taken.kind == InsertKind::CoarseFace)
  {
    ++stats_.insertedCoarse;
  }
  else if (taken.kind == InsertKind::FlatEar)
  {
    ++stats_.insertedEars;
  }
  else
  {
    ++stats_.insertedPockets;
  }
}

void InsertScheduler::countPending()
{
  stats_.pending = 0;
  for (const std::uint64_t serial : ownerSerial_)
  {
    stats_.pending += serial != 0 ? 1 : 0;
  }
}

void InsertScheduler::run()
{
  LL_PROFILE_SCOPE("insert_scheduler.run");
  while (stats_.inserted < params_.budget)
  {
    const std::optional<InsertCandidate> cand = next();
    if (!cand.has_value())
    {
      break;
    }
    insert(*cand);
  }
  countPending();
}

const LiveCdt &InsertScheduler::mesh() const { return mesh_; }

TinField InsertScheduler::tin() const { return mesh_.snapshot(); }

CdtInput InsertScheduler::input() const { return mesh_.input(); }

} // namespace leadline
