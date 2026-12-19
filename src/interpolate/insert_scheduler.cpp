#include "interpolate/insert_scheduler.h"

#include <utility>

#include "interpolate/source_spacing.h"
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

LocalRelaxParams relaxParamsOf(const SchedulerParams &p)
{
  LocalRelaxParams out;
  out.radiusM = p.localRelaxRadiusM;
  out.sweeps = p.localRelaxSweeps;
  out.tensionOmega = p.localRelaxTension;
  out.biharmonic = p.localRelaxBiharmonic;
  out.biharmonicQp = p.localRelaxQp;
  out.slopeWeight = p.slopeWeight;
  out.slopeTargetMode = p.slopeTargetMode;
  return out;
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
      land_(chart.land), landIndex_(land_), grid_(in.nodes, quant_, gridCellM(scaleInput(chart, in), quant_)),
      levels_(strip_detail::ladderLevels(chart))
{
  LL_PROFILE_SCOPE("insert_scheduler.initial_census");
  gate_ = [this](const InsertCandidate &cand) { return validate(cand); };
  if ((params_.localRelax && params_.localRelaxQp) || params_.postLoopHeightSolve)
  {
    qpChartCtx_ = buildLocalRelaxChartContext(in, mesh_.snapshot(), chart, quant_,
                                              LocalRelaxContextSpec(levels_, params_.slopeTargetMode));
  }
  for (const Point &p : in.nodes)
  {
    taken_.insert(keyOf(p));
  }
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
  audit_.push_back(AuditRow{stats_.inserted,
                            cand.serial,
                            cand.kind,
                            cand.owner,
                            cand.ownerVersion,
                            static_cast<double>(cand.point.p.x),
                            static_cast<double>(cand.point.p.y),
                            cand.point.z,
                            cand.bracketLo,
                            cand.bracketHi,
                            cand.benefitM,
                            cand.stripProfileHeight,
                            cand.stripWarpedHeight,
                            cand.priority,
                            cand.meanEdgeM,
                            cand.targetM,
                            event,
                            reason,
                            link,
                            cand.rank});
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

// The queue metric of one candidate. #204: with `needGain > 0` the isobath length the face cannot resolve
// competes with the defect its height evidence measures, so a zero-benefit face is not starved by every
// positive-benefit one on the chart. With `needGain == 0` this is exactly the measured defect (#161).
double InsertScheduler::rankOf(const InsertCandidate &cand) const
{
  if (params_.placementLaw >= 1 && params_.placementLaw <= 3)
  {
    // #228: pure shape-law candidates carry their shape/size violation in priority; closed-pocket seeds
    // keep their height benefit metric. Modes 4/5 keep the height-evidence ordering (#161/#204).
    return cand.kind == InsertKind::ClosedPocket ? cand.benefitM : cand.priority;
  }
  if (!(params_.needGain > 0.0))
  {
    return cand.benefitM;
  }
  return std::max(cand.benefitM, params_.needGain * unresolvedIsobathM(cand.meanEdgeM, cand.targetM));
}

namespace
{

// #215: the chart rung interval bracketing z, mirroring the global solve's strip bracket clamp. Empty when
// z lies outside the charted ladder (then the candidate keeps its evidence bracket).
bool chartRungBracket(const std::vector<double> &levels, double z, NodeBracket &out)
{
  if (levels.size() < 2)
  {
    return false;
  }
  for (std::size_t k = 0; k < levels.size(); ++k)
  {
    if (std::abs(z - levels[k]) <= 1e-6)
    {
      const double prev = k > 0 ? levels[k - 1] : levels[k];
      const double next = k + 1 < levels.size() ? levels[k + 1] : levels[k];
      out = NodeBracket{true, prev + strip_detail::kBracketEps * (levels[k] - prev),
                        next - strip_detail::kBracketEps * (next - levels[k])};
      return true;
    }
  }
  for (std::size_t k = 0; k + 1 < levels.size(); ++k)
  {
    if (z > levels[k] && z < levels[k + 1])
    {
      const double eps = strip_detail::kBracketEps * (levels[k + 1] - levels[k]);
      out = NodeBracket{true, levels[k] + eps, levels[k + 1] - eps};
      return true;
    }
  }
  return false;
}

void maybeWidenBracket(const std::vector<double> &levels, InsertCandidate &cand)
{
  NodeBracket wide;
  if (chartRungBracket(levels, cand.point.z, wide))
  {
    cand.bracketLo = wide.lo;
    cand.bracketHi = wide.hi;
  }
}

} // namespace

void InsertScheduler::admit(const InsertCandidate &cand)
{
  LL_PROFILE_SCOPE("insert_scheduler.admit");
  if (banned_.count(keyOf(cand.point.p)) != 0)
  {
    return; // permanently refused earlier: the source re-proposed it, the scheduler stays silent
  }
  const RejectReason reason = validate(cand);
  if (reason != RejectReason::None)
  {
    refuse(cand, reason);
    return;
  }
  InsertCandidate admitted = cand;
  if (params_.localRelaxChartBracket)
  {
    maybeWidenBracket(levels_, admitted);
  }
  admitted.serial = ++serial_;
  admitted.rank = rankOf(admitted);
  enqueueAdmitted(admitted);
}

void InsertScheduler::enqueueAdmitted(InsertCandidate &admitted)
{
  std::uint64_t link = 0;
  const auto it = invalidated_.find(keyOf(admitted.point.p));
  if (it != invalidated_.end())
  {
    link = it->second;
    invalidated_.erase(it);
    ++stats_.regenerated;
  }
  candidates_.push_back(admitted);
  ownerSerial_[static_cast<std::size_t>(admitted.owner)] = admitted.serial;
  heap_.push(Entry{admitted.rank, admitted.priority, admitted.serial});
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
    if (!source.propose)
    {
      continue;
    }
    Proposal proposal;
    {
      LL_PROFILE_SCOPE("insert_scheduler.evidence_propose");
      proposal = source.propose(mesh_, face, gate_);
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
  commit(taken, insertedNode);
  dropGroup(taken);
  relaxTouched(insertedNode);
  repair(change);
}

// BRIEF §1.1 step 3: the insertion and its local Lawson repair are done, so the free heights of the
// touched neighbourhood settle before the next candidate is proposed on this surface.
void InsertScheduler::relaxTouched(int seed)
{
  if (!params_.localRelax || seed < 0)
  {
    return;
  }
  LocalRelaxChartContext *ctx = qpChartCtx_.has_value() ? &(*qpChartCtx_) : nullptr;
  LocalRelaxer relaxer(mesh_, quant_, brackets_, originalNodeCount_, ctx);
  accumulateRelaxStats(stats_.relax, relaxer.relax(seed, relaxParamsOf(params_)));
}

// The winner is a node now: its slot's candidate is consumed, its identity is taken, its chart bracket
// and the journal record the insertion.
void InsertScheduler::commit(const InsertCandidate &taken, int node)
{
  ownerSerial_[static_cast<std::size_t>(taken.owner)] = 0;
  ownerSerial_.resize(static_cast<std::size_t>(mesh_.faceCount()), 0);
  brackets_.resize(static_cast<std::size_t>(node) + 1);
  brackets_[static_cast<std::size_t>(node)] = NodeBracket{true, taken.bracketLo, taken.bracketHi};
  const Key key = keyOf(taken.point.p);
  taken_.insert(key);
  grid_.add(taken.point.p);
  invalidated_.erase(key);
  log(taken, AuditEvent::Inserted, RejectReason::None, 0);
  ++stats_.inserted;
  stats_.insertedNeed += taken.rank > taken.benefitM ? 1 : 0;
  stats_.insertedForced += taken.forced ? 1 : 0;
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

void InsertScheduler::pollSources()
{
  for (const EvidenceSource &source : sources_)
  {
    if (!source.poll)
    {
      continue;
    }
    const std::optional<InsertCandidate> polled = source.poll(mesh_, gate_);
    if (!polled.has_value())
    {
      continue;
    }
    if (polled->owner >= 0 && polled->owner < static_cast<int>(ownerSerial_.size()) &&
        ownerSerial_[static_cast<std::size_t>(polled->owner)] != 0)
    {
      invalidate(polled->owner);
    }
    admit(*polled);
  }
}

void InsertScheduler::run()
{
  LL_PROFILE_SCOPE("insert_scheduler.run");
  while (stats_.inserted < params_.budget)
  {
    pollSources();
    const std::optional<InsertCandidate> cand = next();
    if (!cand.has_value())
    {
      break;
    }
    insert(*cand);
  }
  if (params_.postLoopHeightSolve && qpChartCtx_.has_value())
  {
    LocalRelaxChartContext *ctx = &(*qpChartCtx_);
    const QpRelaxInputs qp{&mesh_, &quant_, &brackets_, originalNodeCount_, ctx};
    stats_.postLoop = relaxBiharmonicQpGlobal(qp, relaxParamsOf(params_));
  }
  countPending();
}

const LiveCdt &InsertScheduler::mesh() const { return mesh_; }

TinField InsertScheduler::tin() const { return mesh_.snapshot(); }

CdtInput InsertScheduler::input() const { return mesh_.input(); }

} // namespace leadline
