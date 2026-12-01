#pragma once

#include "cdt_input.h"
#include "chart.h"
#include "tin_field.h"

namespace leadline
{

// Strip-aware TIN densification (#146). Unlike refine() (centroid + barycentric P1, which leaves the
// surface unchanged and skips flat faces), this operator densifies the STRIP between two charted
// isobath rungs (L1, L2):
// - flat contour-bend "ears" (L1-L1-L1 faces on headlands/embayments) get an interior Steiner point so
//   the surface bends into the bend instead of bridging flat across it; polarity (toward which
//   neighbour rung the pocket opens) is read from the depths across the pocket's FREE edges — a closed
//   single-rung pocket or a missing neighbour rung is skipped (unbracketed);
// - coarse spanning faces (corners on exactly two ADJACENT ladder rungs) whose mean edge exceeds the
//   span threshold are subdivided.
// Height of every inserted vertex comes from the Hormann strip distance profile between L1 and L2
// (hormann_profile), NOT from the containing face's barycentric depths, and is clamped strictly inside
// (L1, L2) — so bracketViolations stays 0 and extracted intermediate isobaths slice cleanly.
// Inserted vertices are FREE Steiner points appended to CdtInput::nodes + depth (never constraints);
// originals keep exact coordinates and depths; appended coordinates are integer grid points.
// Determinism: faces traversed by index, dedup by exact node key, spacing via a map-keyed bucket grid,
// fixed pass count with a zero-accepted stop rule; same input + flags -> identical node set and depths.

struct StripRefineParams
{
  int maxPasses = 2;
  double minSpacingM = 0.0; // 0 -> 0.15 x local strip width (world metres)
  double maxSpanM = 0.0;    // 0 -> max(0.25 x median contour link, 0.10 x local strip width)
  bool useC1 = false;       // force Hormann eq. 4 on boundary/2-rung strips too (interior strips auto-use C1)
  int insertBudget = 0;     // 0 -> max(1024, original node count): never more than double the chart
  // #150 root cause 1 remedies — production defaults (the #146 default was veto-failing):
  bool soundingGuard = true; // SKIP a candidate when a charted sounding within 0.5 x strip width
                             // contradicts the Hormann prior there by > 0.25 x (L2-L1) — inserting
                             // the prior anyway is what stamps confetti bullseyes around SOUNDG.
                             // Runs after the slope/span gates: it judges STEEP candidates only
                             // (post-gate), so it never eats the trench_80 win (46 of 271 skips).
  bool soundingFree = false; // optional stricter veto: SKIP any candidate with a charted sounding
                             // within max(strip width, 2 x median sounding spacing) — where the
                             // chart's own datum exists it owns the surface (measured: best on
                             // sounding-dense straits, forfeits trench_80's spanning win)

  double minStripSlope = 0.0; // 0 -> 0.01: skip SPANNING candidates where |L2-L1|/width is below
                              // this — on a flat wide strip the profile prior's tiny depth noise
                              // amplifies into large isobath wander (VP evidence, JP44MONC), while
                              // steep strips keep the trench_80 win (2-4% slopes there)
  // enc_breakthrough Idea A (2026-12-01): sounding-residual correction field (sounding_field.h).
  // The Hormann prior plus a Wendland-C2 partition-of-unity blend of the charted soundings' own
  // prior residuals — the corrected prior PASSES THROUGH every ladder-span SOUNDG, so spanning
  // insertion no longer stamps confetti bullseyes around measured depths and the contradiction
  // guard becomes unnecessary (superseded, not tightened).
  bool soundingField = false;         // apply prior += SoundingField::at(p) at every accepted candidate
  double soundingFieldSupportM = 0.0; // 0 -> auto: max(10, 3 x median usable sounding spacing)
  // enc_breakthrough: tighten every inserted height into the containing DEPARE [DRVAL1, DRVAL2]
  // bracket (depare_index.h). Charted data only ever TIGHTENS the clamp — dredged channels collapse
  // onto their exact project depth, shallow-band areas cap over-deep ears. Strip bracket stays
  // authoritative where the two brackets disagree (disjoint DEPARE is counted, not applied).
  bool depareClamp = false;
  // Production default = flat-ear-only (2026-12-01, #150): on real JP/GR ENC the sounding-blind
  // spanning prior always lost to Naive P1 (recon 1.03-1.34x, confetti components up to 16.9x);
  // densifying ONLY the flat bend-ear pockets is the one mechanism that never regresses a real
  // cell (JP44MONC recon 0.998-ref/14-vs-15 loops, GR4APP12 0.991x, GR3CFQQK 0.48x) while
  // trench_80-class sounding-sparse DTM terrain keeps its spanning win via spanning=true.
  bool flatEarsOnly = true;
  bool flatEarsShallowOnly = false; // skip flat-ear candidates whose polarity DEEPENS the pocket:
                                    // in dredged estuaries / fjord flats the deepening profile stamps
                                    // shelf-adjacent pockets toward the channel depth (measured
                                    // 2026-12-01: US over-depth p95 1.50 -> 2.10 m); shallowing ears
                                    // keep the safe direction
  bool spanning = false;            // ALSO densify coarse spanning chords with the Hormann profile prior
                                    // (auto: contradiction guard + 1% slope gate + insertion budget) —
                                    // the sounding-sparse/steep terrain regime (trench_80 -35%)
  bool forceLin = false;            // regime switch: eq. 2 everywhere (no auto-C1 on interior strips) —
                                    // the rational Hermite bends, the linear profile stays smooth
  bool residualPrior = false;       // instead of skipping: blend the prior by the LOCAL RESIDUAL,
                                    // z = clamp(z + IDW(sounding_z - hormann_z(sounding_pos))), support
                                    // 0.75 x strip width — corrects toward the measured seabed while
                                    // keeping the profile's bend shape.
};

struct StripRefineStats
{
  int inserted = 0;
  int rejected = 0;
  int bracketViolations = 0; // raw profile samples outside [L1, L2] before clamping (target 0)
  int flatBefore = 0;
  int flatAfter = 0;
  int passes = 0;
  int budget = 0;             // resolved insertion budget actually enforced
  int budgetCapped = 0;       // candidates refused once the budget was exhausted
  int guardSkipped = 0;       // candidates refused by contradiction / presence soundings vetoes
  int sndFreeVeto = 0;        // presence vetoes in pass 1 (autoRegime diagnostic)
  int sndFreeTotal = 0;       // candidates seen by the presence veto in pass 1
  bool sndFreeActive = false; // veto actually enforced after the auto-regime decision
  int fieldApplied = 0;       // candidates whose height was corrected by the sounding field
  double maxFieldCorr = 0.0;  // max |correction| actually applied (world m, diagnostic)
  int depareClamped = 0;      // candidates tightened by a containing DEPARE bracket
  int depareDisjoint = 0;     // DEPARE bracket disjoint from the strip bracket (strip kept)
};

struct StripRefineResult
{
  TinField tin;   // refined TIN
  CdtInput input; // original input + appended Steiner nodes/depths (constraints untouched)
  StripRefineStats stats;
  int originalNodeCount = 0; // provenance (#115): nodes [0, count) are source chart vertices (pinned,
                             // see strip_relax.h), the tail is Inserted Steiner nodes. The append-only
                             // node order keeps this valid through rebuilds.
};

// Refine the TIN against the chart's isobath ladder. in must align with tin by node index (as from
// cdtInputFromChart -> delaunayConstrained -> buildTinField). Deterministic.
[[nodiscard]] StripRefineResult stripRefine(const TinField &tin, const CdtInput &in, const SparseChart &chart,
                                            const StripRefineParams &params = {});

} // namespace leadline
