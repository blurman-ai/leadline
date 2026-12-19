#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <queue>
#include <set>
#include <utility>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "interpolate/local_relax.h"
#include "interpolate/local_relax_qp.h"
#include "interpolate/strip_common.h"
#include "land_mask.h"
#include "quantizer.h"
#include "tin_field.h"

namespace leadline
{

struct CorrectionSite;

// Why a point is proposed: the registered evidence source that owns the candidate.
enum class InsertKind : std::uint8_t
{
  CoarseFace = 0,  // under-resolved non-flat face, P1 (barycentric) height
  FlatEar = 1,     // flat contour-bend pocket, strip-profile height
  ClosedPocket = 2 // closed blind-ring topology seed, derivative-continuation scaffolding height
};

[[nodiscard]] const char *insertKindName(InsertKind kind);

// Why a proposal was refused (at proposal time or when it came up for insertion).
enum class RejectReason : std::uint8_t
{
  None = 0,
  StaleOwner,    // the owner face is no longer the topological object the candidate was proposed on
  Geometry,      // the point is not strictly inside its owner face
  Duplicate,     // the identity already is a node
  Bracket,       // the height lies outside its hard bracket
  Land,          // inside charted LNDARE land
  Spacing,       // closer than spacingM to an existing node
  NoHeight,      // the strip profile has no honest sample at the point
  SoundingGuard, // a charted sounding contradicts the strip prior there
  NoScale        // a need whose bracketing rungs give no measurable width at the point
};

constexpr std::size_t kRejectReasonCount = 10;
[[nodiscard]] const char *rejectReasonName(RejectReason reason);

struct SchedulerParams
{
  int budget = 4096;             // hard cap on inserted vertices
  double targetLinkFactor = 1.0; // resolution score h* = max(targetLinkFactor x median link, targetWidthFactor x width)
  double targetWidthFactor = 0.10;  //
  double spacingWidthFactor = 0.15; // min spacing = spacingWidthFactor x strip width, else spacingLinkFactor x link
  double spacingLinkFactor = 0.4;   //
  double soundingGuardTheta = 0.25; // ear veto: a charted sounding within 0.5 x strip width disagreeing with the
                                    // prior by more than theta x bracket (>= 1 disables the guard)
  // Experimental #195 positional warp support radius factor. Radius is factor x max(local strip width,
  // 2 x median sounding spacing), so support scales with the chart rather than with a fixed metric constant.
  double profileWarpRadiusFactor = 1.0;
  // Evidence filter (corpus controls, both false = the product's both-source default): run only the
  // flat-ear source or only the P1 coarse-face source, so an ablation attributes what each carries.
  bool earsOnly = false;
  // #231 EXPERIMENTAL (opt-in): resolution target and spacing read the SOURCE chart's LOCAL spacing
  // (median incident edge of the charted TIN, interpolate/source_spacing.h) instead of one median
  // contour link for the whole chart. Factors (targetLinkFactor, spacingLinkFactor) apply to it.
  bool localSourceScale = false;
  bool coarseOnly = false;
  // Product 2D strip-profile spanning height (Dean 1991 power-law profile calibrated by strip SOUNDG
  // via Shepard IDW, blended to P1 near soundings so charted soundings stay undisturbed).
  bool profileSpanning = true;
  // Experimental #195: piecewise-monotone positional warp of the Dean strip profile through local
  // sounding evidence. Off by default: enabling it is an experiment, never an implicit product promotion.
  bool profileWarp = false;
  // #200 (opt-in, BRIEF §1.1 step 3): after each insertion and its local Lawson repair, relax the free
  // heights of the touched neighbourhood and choose the next candidate on the relaxed surface. Off keeps
  // the frozen default — proposal heights plus one global solve after the whole budget (#161).
  bool localRelax = false;
  double localRelaxRadiusM = 250.0; // relaxation length: neighbourhood radius in world metres
  int localRelaxSweeps = 4;         // synchronous Jacobi sweeps per insertion
  // #203 (opt-in): damped biharmonic correction added to each in-loop sweep, so the local elastic carries
  // a contour's normal slope across a strip the way the global tension solve does. 0 = harmonic only.
  double localRelaxTension = 0.0;
  // #215 (opt-in): local biharmonic ball solve (small active-set CG on the ball plus its 1-ring halo)
  // instead of explicit Jacobi sweeps; localRelaxSweeps becomes the CG iteration cap.
  bool localRelaxBiharmonic = false;
  // #215 (opt-in): widen a coarse-face candidate's local triangle-depth bracket to the chart rung
  // interval bracketing its proposal height, so the in-loop relaxation can reach the chart bracket.
  bool localRelaxChartBracket = false;
  // #216 (opt-in): local tensioned-biharmonic QP relaxer (cascadic k-ring Schwarz ball, cotangent
  // M-matrix, strip-adaptive L_t(x) with flat-sounding attenuation, Fritsch-Carlson slope targets, PDAS).
  bool localRelaxQp = false;
  // #228 (opt-in): after the insertion loop solve one order-independent global tensioned-biharmonic QP
  // height field over the final scheduler mesh (same chart context, brackets, pins and slope targets as
  // the local QP relaxer). Separate from the placement law so modes 0 and 7/9 compare on equal height.
  bool postLoopHeightSolve = false;
  // #227 (opt-in, active only with localRelaxQp): cap the QP slope-target projection toward each free
  // neighbour at 3x the fed strip's secant (Fritsch & Carlson 1980 sufficient monotone region). The
  // steeper-side target leaves the fed strip on 29-52 % of vertex-strips in the lab census
  // (backlog/glm/227/LEDGER.md).
  bool slopeCorridorCap = false;
  // #204 (opt-in, 0 = off keeps the #161 frozen ordering): rank a candidate by
  // max(measured isobath defect, needGain x the isobath length its own face cannot resolve). With the
  // defect-only metric a face whose height evidence is neutral (a sounded plateau where the strip profile
  // collapses onto P1) had benefit 0 and therefore ranked behind every positive-benefit ear on the whole
  // chart, so the budget was spent before a coarse shelf face was ever popped.
  double needGain = 0.0;
  // #228 EXPERIMENTAL (opt-in) placement law between source data, 0 = the frozen centroid scheduler.
  // 1 = graded angle-bounded near-isotropic refinement (Ruppert-type: metric aspect 1);
  // 2 = anisotropic refinement elongated along the nearest isobath (metric aspect > 1);
  // 3 = Bowyer-Watson cavity overlap (#232) with shape ranking; 4/5 = same point choice as 1/3 but
  // keeping the #161/#204 height-evidence face ordering; 6 = same height ordering with the interior
  // point chosen from chart contour-skeleton (medial-axis) midpoints, fallback centroid; 7 = mode-5
  // point guarded against the centroid's child shape (no new slivers, no worse worst angles, law angle
  // bounds); 8 = mode-7 point only when the mode-0 centroid itself passes the scheduler admission gate;
  // 9 = mode-8 point also guarded by the local strip-profile height-sampling error of the split;
  // 10 = mode-0 centroid plus #232 forced vertex at exact-level sounding plateau corners;
  // 11 = mode-9 point only within chart-derived distance of a contour or sounding, centroid mid-strip;
  // 12 = mode-0 centroid plus #232 poll placement on the chart-derived band angle bisector of the
  // above-side face at sharp exact-level plateau corners;
  // 13 = mode-11 near-source shape placement combined with the mode-12 forced plateau poll.
  // Modes 1-3 rank faces by shape/size violation; all law points use exact interior checks.
  int placementLaw = 0;
  double placementAngleDeg = 140.0; // max triangle angle bound in the law metric, degrees
  double placementAspect = 4.0;     // law-2 target elongation along isobath / across strip
  double placementGrade = 0.5;      // size growth per metre away from nearest contour or sounding
  // #232 lab sensitivity controls (defaults keep the frozen #216 relaxer target):
  double slopeWeight = 2.0; // w_slope of the Fritsch-Carlson contour-normal penalty
  int slopeTargetMode = 0;  // 0 steeper side, 1 harmonic, 2 shallow, 3 arithmetic, 4 geometric
  // #232 lab mesh move after the insertion loop (off by default; vertex count unchanged):
  int postLoopOdtIters = 0; // > 0: deterministic ODT relocation passes on free vertices
  // #232 opt-in correction loop: 0 off (default); 1 = base+final local DDT free-edge swaps only;
  // 2 = swaps plus one forced vertex per remaining constrained thin-fan site (counted in the budget);
  // 3 = restricted swaps only: new face pair world min-angle floor with high-stress ABN gain exception;
  // 4 = swaps plus forced vertex at chart-TIN slice break sites, bracket bound to the local level slice.
  int correctionLoopMode = 0;
};

// Resolution score of a face: how far it exceeds the chart's own local scale.
// h* = max(targetLinkFactor x median contour link, targetWidthFactor x local strip width); widthM 0.0
// (no bracketing rung pair) leaves the link term alone.
[[nodiscard]] inline double localTargetM(double widthM, double linkM, const SchedulerParams &p)
{
  return std::max(p.targetLinkFactor * linkM, p.targetWidthFactor * widthM);
}

// Dimensionless oversize ratio: mean face edge / h*. Above 1.0 is a need.
[[nodiscard]] inline double oversizeRatio(double meanEdgeM, double widthM, double linkM, const SchedulerParams &p)
{
  return meanEdgeM / localTargetM(widthM, linkM, p);
}

// Minimum distance to any other node required of a point measured against the same local scale.
[[nodiscard]] inline double localSpacingM(double widthM, double linkM, const SchedulerParams &p)
{
  return widthM > 0.0 ? p.spacingWidthFactor * widthM : p.spacingLinkFactor * linkM;
}

struct InsertPoint
{
  Point p;
  double z = 0.0;
};

// One living candidate on the current TIN. It is valid only while `owner` still carries
// `ownerVersion`: the face must be the same topological object it was proposed on.
struct InsertCandidate
{
  InsertKind kind = InsertKind::CoarseFace;
  int owner = -1;                 // live face slot
  std::uint64_t ownerVersion = 0; // version of `owner` at proposal time
  InsertPoint point;              // the one member the scheduler may insert
  std::vector<InsertPoint> group; // further members of an explicit group: never executed stale
  double bracketLo = 0.0;         // hard bracket of the height evidence, [lo, hi]
  double bracketHi = 0.0;
  double benefitM = 0.0;           // the common metric: isobath-error area (m^2) the insertion removes
  bool stripProfileHeight = false; // coarse candidate height came from the sounding-calibrated strip profile
  bool stripWarpedHeight = false;  // strip height passed through the local monotone positional warp (#195)
  bool forced = false;             // #232 forced plateau vertex: counted separately in SchedulerStats
  double priority = 0.0;           // resolution score (oversize ratio): ranks the zero-benefit class
  double meanEdgeM = 0.0;          // priority payload, measured on the live owner face
  double targetM = 0.0;
  double spacingM = 0.0;
  double rank = 0.0;        // the value the queue orders by; equals benefitM unless the need term is on
  std::uint64_t serial = 0; // creation order: the journal identity and the tie-break
};

// What one call to an evidence source yielded for a face.
struct Proposal
{
  std::optional<InsertCandidate> candidate;
  Point refusedAt{};                         // identity of a refused need
  RejectReason refusal = RejectReason::None; // set when the face IS a need but the evidence refuses it
};

// Exact scheduler admission gate for one candidate at its proposal time (same checks as validate()).
using CandidateGate = std::function<RejectReason(const InsertCandidate &)>;

// One registered evidence source: proposes at most one candidate owned by `face` of the current mesh.
struct EvidenceSource
{
  InsertKind kind = InsertKind::CoarseFace;
  std::function<Proposal(const LiveCdt &tin, int face, const CandidateGate &gate)> propose;
  // #232 mode 12: optional mesh-global poll. The scheduler calls it before each pop; the returned
  // candidate owns any current face (a plateau-side face, not necessarily the face being generated).
  std::function<std::optional<InsertCandidate>(const LiveCdt &tin, const CandidateGate &gate)> poll;
};

enum class AuditEvent : std::uint8_t
{
  Generated,    // proposed on the current mesh
  Inserted,     // the one insertion operator took it
  Invalidated,  // its owner face changed before it could fire
  Regenerated,  // proposed anew at the identity of an invalidated candidate (link = that serial)
  GroupDropped, // a group member beyond the first: never executed, must be re-proposed
  Rejected      // refused at proposal or at insertion time (reason)
};

[[nodiscard]] const char *auditEventName(AuditEvent event);

// One journal row. step = insertions completed before the event.
struct AuditRow
{
  int step = 0;
  std::uint64_t serial = 0;
  InsertKind kind = InsertKind::CoarseFace;
  int owner = -1;
  std::uint64_t ownerVersion = 0;
  double x = 0.0; // grid coordinates of the identity
  double y = 0.0;
  double z = 0.0;
  double bracketLo = 0.0;
  double bracketHi = 0.0;
  double benefitM = 0.0;
  bool stripProfileHeight = false;
  bool stripWarpedHeight = false;
  double priority = 0.0;
  double meanEdgeM = 0.0; // priority payload as proposed
  double targetM = 0.0;
  AuditEvent event = AuditEvent::Generated;
  RejectReason reason = RejectReason::None;
  std::uint64_t link = 0; // Regenerated: serial of the invalidated candidate at the same identity
  double rank = 0.0;      // #204: the value the queue ordered by (equals benefitM when the need term is off)
};

struct CorrectionStats
{
  int flips = 0;      // local DDT free-edge swaps (base + final passes)
  int baseFlips = 0;  // swaps before the synthesis loop
  int finalFlips = 0; // swaps after the synthesis loop
  int forced = 0;     // forced correction vertices inserted
  int added = 0;      // vertices added by the correction phase (equals forced)
  int removed = 0;    // vertices removed by the correction phase (none in this design)
  int sites = 0;      // constrained thin-fan sites selected after the base swap
  int rejected = 0;   // sites refused by validation or the stop rule
};

struct SchedulerStats
{
  int inserted = 0;
  int insertedCoarse = 0;
  int insertedEars = 0;
  int insertedPockets = 0;
  int insertedNeed = 0;   // #204: insertions the need term ordered (rank above the measured defect)
  int insertedForced = 0; // #232: forced exact-level plateau insertions (subset of insertedCoarse)
  int generated = 0;      // every proposal admitted to the queue, initial and regenerated
  int regenerated = 0;    // of which at the identity of an invalidated candidate
  int invalidated = 0;    // live candidates dropped because their owner face changed
  int groupDropped = 0;   // group members beyond the first, never executed
  std::array<int, kRejectReasonCount> rejected{}; // by RejectReason
  int pending = 0;                                // live candidates left in the queue when the run stopped
  LocalRelaxStats relax;                          // #200 in-loop relaxation (zero when the flag is off)
  LocalRelaxStats postLoop;                       // #228 opt-in global post-loop height solve
  CorrectionStats correction;                     // #232 opt-in correction loop (zero when off)
};

// Chart-visible defect one insertion removes at `p` on the live face: the isobath displacement of the
// face's own surface error (depth error over the strip's mean slope gap/width), times the face extent.
[[nodiscard]] inline double isobathDefectM2(double heightErrorM, double widthM, double gapM, double meanEdgeM)
{
  return gapM > 0.0 ? std::abs(heightErrorM) * (widthM / gapM) * meanEdgeM : 0.0;
}

// #204 need term, in the same currency as the defect: metres of isobath the face cannot resolve because
// it is coarser than its own local target. A face whose height evidence is neutral still bounds the shape
// the surface can express — sparse faces cannot draw a smooth isobath whatever their heights.
[[nodiscard]] inline double unresolvedIsobathM(double meanEdgeM, double targetM)
{
  return std::max(0.0, meanEdgeM - targetM);
}

// The canonical adaptive insertion scheduler (#153): living candidates on the current TIN.
// Each step pops the best candidate by the common metric (ties: older serial), revalidates it against
// the exact current topology and node set, inserts that ONE point, invalidates every candidate whose
// owner face changed, and regenerates on the newborn and touched faces only. No full rebuild, no
// hash or clock order: identical input gives byte-identical insertion order and final TIN.
class InsertScheduler
{
public:
  // `chart` supplies water validity (LNDARE land); the scheduler copies what it keeps.
  InsertScheduler(const CdtInput &in, std::vector<EvidenceSource> sources, const SparseChart &chart,
                  const SchedulerParams &params = {});
  InsertScheduler(const InsertScheduler &) = delete;
  InsertScheduler &operator=(const InsertScheduler &) = delete;

  // Canonical loop until the budget is spent or no valid candidate remains.
  void run();

  // Step-wise pieces (falsification tests, candidate audit). next() pops until a candidate passes
  // validate(); refused ones are journaled. nullopt when the queue is exhausted.
  [[nodiscard]] std::optional<InsertCandidate> next();
  [[nodiscard]] RejectReason validate(const InsertCandidate &cand) const;
  // The one insertion operator. A candidate that fails validate() here is refused, never inserted.
  void insert(const InsertCandidate &cand);

  [[nodiscard]] const LiveCdt &mesh() const;
  [[nodiscard]] TinField tin() const;
  [[nodiscard]] CdtInput input() const;
  [[nodiscard]] int originalNodeCount() const { return originalNodeCount_; }
  [[nodiscard]] const SchedulerStats &stats() const { return stats_; }
  [[nodiscard]] const std::vector<AuditRow> &audit() const { return audit_; }
  // Chart bracket per node index (#200): the free nodes' bracket after the in-loop relaxation. The
  // pinned chart prefix holds ok=false entries.
  [[nodiscard]] const std::vector<NodeBracket> &nodeBrackets() const { return brackets_; }

private:
  using Key = std::pair<std::int64_t, std::int64_t>;

  struct Entry
  {
    double rank = 0.0; // the queue's metric: the measured defect, or the need-weighted rank (#204)
    double priority = 0.0;
    std::uint64_t serial = 0;
  };
  // Max-heap by the metric, then the resolution score, then the older serial.
  struct EntryLess
  {
    bool operator()(const Entry &a, const Entry &b) const
    {
      if (a.rank != b.rank)
      {
        return a.rank < b.rank;
      }
      return a.priority != b.priority ? a.priority < b.priority : a.serial > b.serial;
    }
  };

  void generate(int face);
  void admit(const InsertCandidate &cand);
  void enqueueAdmitted(InsertCandidate &admitted);
  [[nodiscard]] double rankOf(const InsertCandidate &cand) const;
  void refuse(const InsertCandidate &cand, RejectReason reason);
  void refuseAt(const Proposal &proposal, InsertKind kind, int face);
  void commit(const InsertCandidate &taken, int node);
  void relaxTouched(int seed);
  void invalidate(int face);
  void dropGroup(const InsertCandidate &cand);
  void repair(const TopologyChange &change);
  void log(const InsertCandidate &cand, AuditEvent event, RejectReason reason, std::uint64_t link);
  [[nodiscard]] bool isLive(const InsertCandidate &cand) const;
  void countPending();
  void pollSources();
  void runSynthesis();
  void applyInitialCorrectionSwap(const CdtInput &in);
  void applyFinalCorrectionSwap();
  void runCorrectionForcedPhase();
  void runSliceCorrectionForcedPhase();
  [[nodiscard]] bool tryCorrectionSite(const CorrectionSite &site);
  [[nodiscard]] bool trySliceCorrectionSite(const CorrectionSite &site);

  SchedulerParams params_;
  int originalNodeCount_ = 0;
  std::uint64_t serial_ = 0;
  Quantizer quant_;
  LiveCdt mesh_;
  std::vector<EvidenceSource> sources_;
  CandidateGate gate_;         // validate() bound to this scheduler's live topology, nodes and grid
  std::vector<LandArea> land_; // charted LNDARE, owned: the scheduler never dangles on its caller
  LandQuery landIndex_;        // indexed point-in-land queries over land_'s owned copy
  strip_detail::SpacingGrid grid_;
  std::set<Key> taken_;                      // every node identity: originals + inserted
  std::set<Key> banned_;                     // identities refused for a reason no later topology change can repair
  std::map<Key, std::uint64_t> invalidated_; // identity -> serial of the invalidated candidate
  std::vector<InsertCandidate> candidates_;  // by serial - 1
  std::vector<std::uint64_t> ownerSerial_;   // face -> serial of its live candidate, 0 none
  std::vector<NodeBracket> brackets_;        // node -> chart bracket of an inserted vertex (#200)
  std::vector<double> levels_;               // chart isobath ladder, for the #215 chart-rung bracket
  std::optional<LocalRelaxChartContext> qpChartCtx_; // #216: static chart context + L_t cache
  std::priority_queue<Entry, std::vector<Entry>, EntryLess> heap_;
  std::vector<AuditRow> audit_;
  SchedulerStats stats_;
};

} // namespace leadline
