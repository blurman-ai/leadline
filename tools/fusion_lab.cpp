// FUSION_LAB (#143): the author's architecture fix for the #140/#142-measured defect —
// `classifyAll` runs TWO authorities for Channel/Ridge (the per-face corridor operator and the
// #108 persistence network) and lets the network silently VETO the operator
// (feature_support.cpp:189-191). In fusion-literature terms that is a degenerate PRODUCT rule over
// hard 0/1 labels (Kittler, Hatef, Duin, Matas 1998, IEEE TPAMI 20(3): the sum rule is the most
// robust to estimation errors; product is veto-prone). This lab repackages four EXISTING mechanisms
// as independent witnesses, each emitting a per-face-per-label membership in [0,1] (the
// bankMembershipAt/Fisher-Wood-Cheng 2004 multi-scale-vote precedent already in curvature.cpp), and
// fuses them with a weighted SUM rule; the winning score becomes the face's classification weight
// (the author's «вес классификации»), feeding the BRIEF §0.5 confidence field. Full citations:
// docs/refs/CLASSIFIER_FUSION_SOFT_LABELS_DIGEST.md.
//
// NO production file is touched here (RESEARCH_LOOP rung 2, lab only): `classifyAll`,
// `feature_support.*`, `feature_label.*` are all read, never written. L2 (rewiring classifyAll
// itself) is a separate follow-up task after Fable/author accept these tables.
// NUMBERS ONLY (canon #100): the agent forms the verdict. Deterministic; no plot.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <fstream>
#include <limits>
#include <string>
#include <vector>

#include "chart_reader.h"
#include "dcel.h"
#include "geomorph/corridor.h"
#include "geomorph/feature_label.h"
#include "geomorph/feature_support.h"
#include "geomorph/flat_correct.h"
#include "geomorph/skeleton.h"
#include "geomorph/slope.h"
#include "geomorph/thalweg.h"
#include "point.h"
#include "seabed_verif.h"
#include "stage4.h"
#include "tin_face.h"
#include "validate/face_set.h"
#include "validate/lab_scene.h"
#include "validate/profile_chain.h"
#include "validate/scoreboard.h"

using namespace leadline;

namespace
{

// ---------------------------------------------------------------------------------------------
// Small shared helpers (mirrors of production internals, LOCAL to this lab tool only — same
// pattern #140/#142 used for isClassifiableFace/findYEnd: production is out of scope, untouched).
// ---------------------------------------------------------------------------------------------

bool faceTouchesHullLocal(const Dcel &dcel, int face)
{
  const int base = 3 * face;
  for (int i = 0; i < 3; ++i)
  {
    if (dcel.halfEdges[static_cast<std::size_t>(base + i)].twin < 0)
    {
      return true;
    }
  }
  return false;
}

bool faceTouchesTinFrameLocal(const TinField &tin, int face)
{
  double minX = 0.0, maxX = 0.0, minY = 0.0, maxY = 0.0;
  bool first = true;
  for (const Point &v : tin.ct.mesh.vertices)
  {
    const double x = static_cast<double>(v.x);
    const double y = static_cast<double>(v.y);
    minX = first ? x : std::min(minX, x);
    maxX = first ? x : std::max(maxX, x);
    minY = first ? y : std::min(minY, y);
    maxY = first ? y : std::max(maxY, y);
    first = false;
  }
  const double span = std::max(maxX - minX, maxY - minY);
  const double eps = std::max(1e-9, span * 1e-9);
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  for (const int vi : {t.a, t.b, t.c})
  {
    const Point &p = tin.ct.mesh.vertices[static_cast<std::size_t>(vi)];
    const double x = static_cast<double>(p.x);
    const double y = static_cast<double>(p.y);
    if (std::fabs(x - minX) <= eps || std::fabs(x - maxX) <= eps || std::fabs(y - minY) <= eps ||
        std::fabs(y - maxY) <= eps)
    {
      return true;
    }
  }
  return false;
}

bool isClassifiableLocal(const Stage4Mesh &mesh, int face)
{
  return !faceTouchesHullLocal(mesh.dcel, face) && !faceTouchesTinFrameLocal(mesh.tin, face);
}

// classifyFace's background TAIL, exactly mirrored (feature_label.cpp): hull/frame -> Unknown;
// else flat -> Flat; else Slope (faceSlope.aspect is never non-finite in the current
// implementation, -1 for flat-face already handled by isFlatFace above it — this is the fallback
// the fused system reverts to when the witnesses' evidence is below theta).
BathyFeature backgroundLabel(const Stage4Mesh &mesh, int face)
{
  if (!isClassifiableLocal(mesh, face))
  {
    return BathyFeature::Unknown;
  }
  if (isFlatFace(mesh.tin, face))
  {
    return BathyFeature::Flat;
  }
  const FaceSlope s = faceSlope(mesh.tin, face);
  return std::isfinite(s.aspect) ? BathyFeature::Slope : BathyFeature::Unknown;
}

double quantile(std::vector<double> v, double q)
{
  if (v.empty())
  {
    return 0.0;
  }
  std::sort(v.begin(), v.end());
  const std::size_t i = static_cast<std::size_t>(q * static_cast<double>(v.size() - 1) + 0.5);
  return v[std::min(i, v.size() - 1)];
}

std::array<double, 2> worldCentroid(const Stage4Mesh &mesh, int face)
{
  const Point c = faceCentroid(mesh.tin, face);
  return {mesh.quant.toWorldX(c.x), mesh.quant.toWorldY(c.y)};
}

// ---------------------------------------------------------------------------------------------
// Membership: one value per BathyFeature (index = static_cast<int>(label)); only
// Pit/Bank/Channel/Ridge are ever populated by a witness ("unlisted labels get 0", task §2).
// ---------------------------------------------------------------------------------------------

using Membership = std::array<double, 8>;

int idx(BathyFeature f) { return static_cast<int>(f); }

const std::array<BathyFeature, 8> kEnumOrder{BathyFeature::Unknown, BathyFeature::Flat, BathyFeature::Slope,
                                             BathyFeature::Pit,     BathyFeature::Bank, BathyFeature::Channel,
                                             BathyFeature::Ridge,   BathyFeature::Wall};

const char *labelTag(BathyFeature f) { return featureName(f); }

// ---------------------------------------------------------------------------------------------
// Witness 1 — corridor operator (multi-scale votes, task §2 item 1). Faces failing the hull/frame
// gate emit nothing (production never evaluates the corridor operator there either).
// ---------------------------------------------------------------------------------------------

constexpr std::array<double, 3> kCorridorProbes{1.0, 1.5, 2.0};

Membership corridorWitness(const Stage4Mesh &mesh, int face, Point q, bool classifiable)
{
  Membership m{};
  if (!classifiable)
  {
    return m;
  }
  const CorridorView view{mesh.tin, mesh.dcel, mesh.af};
  int votes[4] = {0, 0, 0, 0}; // Channel, Ridge, Pit, Bank
  for (double probe : kCorridorProbes)
  {
    CorridorParams params;
    params.probe = probe;
    switch (classifyCorridor(view, face, q, params))
    {
    case Corridor::Channel:
      ++votes[0];
      break;
    case Corridor::Ridge:
      ++votes[1];
      break;
    case Corridor::Pit:
      ++votes[2];
      break;
    case Corridor::Bank:
      ++votes[3];
      break;
    case Corridor::Slope:
      break;
    }
  }
  m[idx(BathyFeature::Channel)] = votes[0] / 3.0;
  m[idx(BathyFeature::Ridge)] = votes[1] / 3.0;
  m[idx(BathyFeature::Pit)] = votes[2] / 3.0;
  m[idx(BathyFeature::Bank)] = votes[3] / 3.0;
  return m;
}

// ---------------------------------------------------------------------------------------------
// Witness 2 — #108 persistence network (task §2 item 2). Mirrors feature_support.cpp's private
// networkFaceMarks (kPersistenceFrac=0.05 of the TIN depth range) — production is out of scope,
// so this is a LOCAL read-only mirror, same pattern as isClassifiableLocal above.
// SurfacePath exposes no per-path persistence value, so per the task's own fallback clause every
// marked face gets flat 1.0 (printed as a limitation in Block M's header, not silently assumed).
// ---------------------------------------------------------------------------------------------

constexpr double kPersistenceFrac = 0.05;

std::vector<BathyFeature> networkMarksLocal(const Stage4Mesh &mesh)
{
  std::vector<BathyFeature> mark(mesh.tin.ct.mesh.triangles.size(), BathyFeature::Unknown);
  if (mesh.tin.depth.empty())
  {
    return mark;
  }
  const auto mm = std::minmax_element(mesh.tin.depth.begin(), mesh.tin.depth.end());
  const double minPersistence = kPersistenceFrac * (*mm.second - *mm.first);
  for (const SurfacePath &p : persistentNetwork(mesh.tin, mesh.dcel, minPersistence))
  {
    const BathyFeature feat = p.isChannel ? BathyFeature::Channel : BathyFeature::Ridge;
    for (const int v : p.vertices)
    {
      for (const int he : mesh.af.incident[static_cast<std::size_t>(v)])
      {
        mark[static_cast<std::size_t>(he / 3)] = feat;
      }
    }
  }
  return mark;
}

Membership networkWitness(BathyFeature mark)
{
  Membership m{};
  if (mark != BathyFeature::Unknown)
  {
    m[idx(mark)] = 1.0; // flat 1.0: persistence value unavailable per-path (see header LIMITATION)
  }
  return m;
}

// ---------------------------------------------------------------------------------------------
// Witness 3 — #142 profile chain (task §2 item 3), built via the shared chain API
// (src/validate/profile_chain.h) at the measured win knobs. Every chain-crossed face gets Channel
// membership q = min(cutDepth / (2*minCut), 1) of the profile that accepted the NEAREST chain
// vertex (world distance).
// ---------------------------------------------------------------------------------------------

constexpr double kChainH = 200.0; // fixed transect half-length (world meters); matches v2's own
// 5x bedHalfWidth (#142) — used uniformly across scenes in this lab tool (no v1/real-chart analog
// of bedHalfWidth to derive it from).
constexpr double kChainRimTol = 2.0;
constexpr double kChainMinCut = 1.0;
constexpr double kChainStepM = 50.0;

std::vector<Membership> chainWitnessAll(const Stage4Mesh &mesh, int *outPockets, int *outChains, int *outCrossed)
{
  const std::size_t nFaces = mesh.tin.ct.mesh.triangles.size();
  std::vector<Membership> out(nFaces, Membership{});
  const std::vector<int> cls = floodFlatClass(mesh.tin, mesh.dcel);
  const std::vector<std::vector<int>> pockets = pitPockets(mesh.dcel, cls);
  std::vector<Chain> chains;
  for (std::size_t i = 0; i < pockets.size(); ++i)
  {
    chains.push_back(chainForPocket(mesh, static_cast<int>(i), pockets[i],
                                    ChainParams{kChainH, kChainRimTol, kChainMinCut, kChainStepM, ChainOrient::Prev})
                         .chain);
  }
  std::vector<ChainPoint> allPts;
  for (const Chain &c : chains)
  {
    for (const ChainPoint &pt : c.points)
    {
      allPts.push_back(pt);
    }
  }
  const std::vector<int> crossed = faceSetOfWorldSamples(mesh, samplePolylinesAt1m(mesh, chainsToPolys(mesh, chains)));
  for (int f : crossed)
  {
    const std::array<double, 2> c = worldCentroid(mesh, f);
    double best = std::numeric_limits<double>::infinity();
    const ChainPoint *bestPt = nullptr;
    for (const ChainPoint &pt : allPts)
    {
      const double d = std::hypot(pt.wx - c[0], pt.wy - c[1]);
      if (d < best)
      {
        best = d;
        bestPt = &pt;
      }
    }
    if (bestPt != nullptr)
    {
      out[static_cast<std::size_t>(f)][idx(BathyFeature::Channel)] = std::min(bestPt->cut / (2.0 * kChainMinCut), 1.0);
    }
  }
  if (outPockets != nullptr)
  {
    *outPockets = static_cast<int>(pockets.size());
  }
  if (outChains != nullptr)
  {
    *outChains = static_cast<int>(chains.size());
  }
  if (outCrossed != nullptr)
  {
    *outCrossed = static_cast<int>(crossed.size());
  }
  return out;
}

// ---------------------------------------------------------------------------------------------
// Witness 4 — flood-flat pockets (task §2 item 4): pit pocket (cls==1) -> 0.5 Channel + 0.5 Pit
// (explicitly ambiguous — elongation is the chain/corridor witnesses' job); bank pocket (cls==2)
// -> 1.0 Bank.
// ---------------------------------------------------------------------------------------------

Membership floodFlatWitness(int cls)
{
  Membership m{};
  if (cls == 1)
  {
    m[idx(BathyFeature::Channel)] = 0.5;
    m[idx(BathyFeature::Pit)] = 0.5;
  }
  else if (cls == 2)
  {
    m[idx(BathyFeature::Bank)] = 1.0;
  }
  return m;
}

// ---------------------------------------------------------------------------------------------
// Per-face witness bundle (expensive, SWEEP-INDEPENDENT — computed once per mesh) + the fusion
// step (cheap, recomputed per swept cell from the stored memberships).
// ---------------------------------------------------------------------------------------------

struct FaceWitnessData
{
  Membership corridor;
  Membership network;
  Membership chain;
  Membership floodflat;
  bool supported = false;
};

struct MeshWitnesses
{
  std::vector<FaceWitnessData> faces;
  int corridorChannelNonzero = 0;
  int networkMarkedFaces = 0; // diagnostics for Block M's M DIAG line
  int chainPockets = 0, chainChains = 0, chainCrossed = 0;
  int floodPit = 0, floodBank = 0;
  int unsupportedFaces = 0; // faces where the f discount (task §2 item 5) actually has bite
};

MeshWitnesses computeWitnesses(const Stage4Mesh &mesh)
{
  MeshWitnesses w;
  const std::size_t nFaces = mesh.tin.ct.mesh.triangles.size();
  w.faces.resize(nFaces);

  const std::vector<BathyFeature> netMarks = networkMarksLocal(mesh);
  const std::vector<Membership> chainMem = chainWitnessAll(mesh, &w.chainPockets, &w.chainChains, &w.chainCrossed);
  const std::vector<int> cls = floodFlatClass(mesh.tin, mesh.dcel);
  const Support sup = makeSupport(mesh, chartLevelsUnique(mesh.chart));

  for (std::size_t f = 0; f < nFaces; ++f)
  {
    const int face = static_cast<int>(f);
    const Point q = faceCentroid(mesh.tin, face);
    const bool classifiable = isClassifiableLocal(mesh, face);
    FaceWitnessData &fw = w.faces[f];
    fw.corridor = corridorWitness(mesh, face, q, classifiable);
    fw.network = networkWitness(netMarks[f]);
    fw.chain = chainMem[f];
    fw.floodflat = floodFlatWitness(cls[f]);
    fw.supported = featureSupported(mesh, face, sup);
    w.unsupportedFaces += fw.supported ? 0 : 1;
    if (fw.corridor[idx(BathyFeature::Channel)] > 0.0)
    {
      ++w.corridorChannelNonzero;
    }
    if (cls[f] == 1)
    {
      ++w.floodPit;
    }
    else if (cls[f] == 2)
    {
      ++w.floodBank;
    }
  }
  for (BathyFeature m : netMarks)
  {
    w.networkMarkedFaces += (m != BathyFeature::Unknown) ? 1 : 0;
  }
  return w;
}

// ---------------------------------------------------------------------------------------------
// Fusion (task §2 "Fusion"): score[L] = sum_w weight_w * m_w[L]; fused label = argmax_L (ties ->
// enum order); weight = score_win/sum(score) * fEff. Below theta -> background label, weight=0.
// fEff (support-gate ASSUMPTION, printed in Block F's header): featureSupported ? 1.0 : f — a GATE
// discounting only UNSUPPORTED faces, never the argmax (task §2 item 5: "never changes the argmax").
// ---------------------------------------------------------------------------------------------

struct FusedFace
{
  BathyFeature label = BathyFeature::Unknown;
  double weight = 0.0;
  std::array<double, 4> scores{}; // Channel, Ridge, Pit, Bank
};

FusedFace fuseFace(const Stage4Mesh &mesh, int face, const FaceWitnessData &fw, double weightNetwork,
                   double weightChain, double theta, double fUnsupported)
{
  Membership score{};
  for (int i = 0; i < 8; ++i)
  {
    score[static_cast<std::size_t>(i)] =
        fw.corridor[static_cast<std::size_t>(i)] + weightNetwork * fw.network[static_cast<std::size_t>(i)] +
        weightChain * fw.chain[static_cast<std::size_t>(i)] + fw.floodflat[static_cast<std::size_t>(i)];
  }
  BathyFeature winner = BathyFeature::Unknown;
  double winScore = -1.0;
  for (BathyFeature cand : kEnumOrder)
  {
    if (score[static_cast<std::size_t>(idx(cand))] > winScore)
    {
      winScore = score[static_cast<std::size_t>(idx(cand))];
      winner = cand;
    }
  }
  double sum = 0.0;
  for (double s : score)
  {
    sum += s;
  }
  FusedFace r;
  r.scores = {score[idx(BathyFeature::Channel)], score[idx(BathyFeature::Ridge)], score[idx(BathyFeature::Pit)],
              score[idx(BathyFeature::Bank)]};
  if (winScore < theta)
  {
    r.label = backgroundLabel(mesh, face);
    r.weight = 0.0;
  }
  else
  {
    r.label = winner;
    const double fEff = fw.supported ? 1.0 : fUnsupported;
    r.weight = (sum > 0.0) ? (winScore / sum) * fEff : 0.0;
  }
  return r;
}

constexpr double kDefaultWeightNetwork = 1.0;
constexpr double kDefaultWeightChain = 1.0;
constexpr double kDefaultTheta = 0.6;
constexpr double kDefaultF = 1.0;

// ---------------------------------------------------------------------------------------------
// Block M — per-witness membership tables (v2).
// ---------------------------------------------------------------------------------------------

void printWitnessLine(const std::array<double, 2> &c, int face, const char *witness, const Membership &m)
{
  bool any = false;
  for (BathyFeature l : {BathyFeature::Channel, BathyFeature::Ridge, BathyFeature::Pit, BathyFeature::Bank})
  {
    any = any || m[static_cast<std::size_t>(idx(l))] > 0.0;
  }
  if (!any)
  {
    return;
  }
  std::printf("M %6d %8.1f %8.1f %-9s", face, c[0], c[1], witness);
  for (BathyFeature l : {BathyFeature::Channel, BathyFeature::Ridge, BathyFeature::Pit, BathyFeature::Bank})
  {
    const double v = m[static_cast<std::size_t>(idx(l))];
    if (v > 0.0)
    {
      std::printf(" %s=%.3f", labelTag(l), v);
    }
  }
  std::printf("\n");
}

void printDist(const char *witness, const char *label, const std::vector<double> &vals)
{
  if (vals.empty())
  {
    std::printf("M DIST %-9s %-7s n=0\n", witness, label);
    return;
  }
  std::printf("M DIST %-9s %-7s n=%zu min=%.3f q25=%.3f median=%.3f q75=%.3f max=%.3f\n", witness, label, vals.size(),
              quantile(vals, 0.0), quantile(vals, 0.25), quantile(vals, 0.5), quantile(vals, 0.75),
              quantile(vals, 1.0));
}

// ---------------------------------------------------------------------------------------------
// v2 oracle-side populations (task #140/#142's own definitions), computed ONCE and shared between
// Block M's self-check and Block F's промер tables — so both quote the SAME population instead of
// two independently-recomputed listings drifting apart ("two eyes, one number").
// ---------------------------------------------------------------------------------------------

double findYEnd(const VerifSeabedParams &p)
{
  constexpr double kYMax = 900.0;
  constexpr double kStep = 0.1;
  double yEnd = p.coastY;
  for (double y = p.coastY; y <= kYMax; y += kStep)
  {
    const double x = verifChannelAxisX(p, y);
    if (verifSeabedDepth(p, x, y) <= verifChannelCutDepth(p, x, y))
    {
      yEnd = y;
    }
  }
  return yEnd;
}

std::vector<std::array<double, 2>> sampleAnalyticAxisPts(const VerifSeabedParams &p, double yEnd)
{
  std::vector<std::array<double, 2>> pts;
  for (double y = p.coastY; y <= yEnd; y += 1.0)
  {
    pts.push_back({verifChannelAxisX(p, y), y});
  }
  return pts;
}

struct V2Populations
{
  std::vector<GeoCat> cats;                // per-face analytic category
  std::vector<int> classifierChannelFaces; // classifyAll(mesh) == Channel (the 13 false positives)
  std::vector<int> channelFamily;          // GeoCat in {Channel, ThalwegAxis, Flat} (the 63 true faces)
  std::vector<int> setA;                   // analytic centerline's face set (the 22 axis faces, #140/#142)
};

V2Populations computeV2Populations(const Stage4Mesh &mesh, const VerifSeabedParams &p)
{
  V2Populations v;
  const std::size_t nFaces = mesh.tin.ct.mesh.triangles.size();
  v.cats.resize(nFaces);
  const std::vector<BathyFeature> prodLabels = classifyAll(mesh);
  for (std::size_t f = 0; f < nFaces; ++f)
  {
    if (prodLabels[f] == BathyFeature::Channel)
    {
      v.classifierChannelFaces.push_back(static_cast<int>(f));
    }
    const std::array<double, 2> c = worldCentroid(mesh, static_cast<int>(f));
    v.cats[f] = categorizeV2Node(p, c[0], c[1]);
    if (v.cats[f] == GeoCat::Channel || v.cats[f] == GeoCat::ThalwegAxis || v.cats[f] == GeoCat::Flat)
    {
      v.channelFamily.push_back(static_cast<int>(f));
    }
  }
  const double yEnd = findYEnd(p);
  v.setA = faceSetOfWorldSamples(mesh, sampleAnalyticAxisPts(p, yEnd));
  return v;
}

void runBlockM(const Stage4Mesh &mesh, const MeshWitnesses &w, const V2Populations &v2pop)
{
  std::printf("=== Block M: per-witness memberships (v2) — M face cx cy witness label=m ... ===\n");
  std::printf("M LIMITATION network: SurfacePath exposes no per-path persistence value; membership "
              "uses flat 1.0 for every marked face (task §2 item 2 fallback clause)\n");
  const std::size_t nFaces = w.faces.size();
  for (std::size_t f = 0; f < nFaces; ++f)
  {
    const int face = static_cast<int>(f);
    const std::array<double, 2> c = worldCentroid(mesh, face);
    const FaceWitnessData &fw = w.faces[f];
    printWitnessLine(c, face, "corridor", fw.corridor);
    printWitnessLine(c, face, "network", fw.network);
    printWitnessLine(c, face, "chain", fw.chain);
    printWitnessLine(c, face, "floodflat", fw.floodflat);
  }

  std::printf("=== Block M distributions (per witness x label, over faces with nonzero membership) ===\n");
  struct WL
  {
    const char *witness;
    Membership FaceWitnessData::*field;
    BathyFeature label;
  };
  static const std::array<WL, 4 + 2 + 1 + 3> kPairs{WL{"corridor", &FaceWitnessData::corridor, BathyFeature::Channel},
                                                    WL{"corridor", &FaceWitnessData::corridor, BathyFeature::Ridge},
                                                    WL{"corridor", &FaceWitnessData::corridor, BathyFeature::Pit},
                                                    WL{"corridor", &FaceWitnessData::corridor, BathyFeature::Bank},
                                                    WL{"network", &FaceWitnessData::network, BathyFeature::Channel},
                                                    WL{"network", &FaceWitnessData::network, BathyFeature::Ridge},
                                                    WL{"chain", &FaceWitnessData::chain, BathyFeature::Channel},
                                                    WL{"floodflat", &FaceWitnessData::floodflat, BathyFeature::Channel},
                                                    WL{"floodflat", &FaceWitnessData::floodflat, BathyFeature::Pit},
                                                    WL{"floodflat", &FaceWitnessData::floodflat, BathyFeature::Bank}};
  for (const WL &wl : kPairs)
  {
    std::vector<double> vals;
    for (const FaceWitnessData &fw : w.faces)
    {
      const double v = (fw.*wl.field)[static_cast<std::size_t>(idx(wl.label))];
      if (v > 0.0)
      {
        vals.push_back(v);
      }
    }
    printDist(wl.witness, labelTag(wl.label), vals);
  }

  int familyChannelNonzero = 0;
  for (int f : v2pop.channelFamily)
  {
    familyChannelNonzero += (w.faces[static_cast<std::size_t>(f)].corridor[idx(BathyFeature::Channel)] > 0.0) ? 1 : 0;
  }
  std::printf("M SELFCHECK corridorChannelNonzero(wholeMesh)=%d\n", w.corridorChannelNonzero);
  std::printf("M SELFCHECK corridorChannelNonzero(channelFamily n=%zu)=%d mustBeGE=38 (#140 Block W measured "
              "38/63, SAME population — two eyes, one number)\n",
              v2pop.channelFamily.size(), familyChannelNonzero);
  std::printf("M DIAG chainPockets=%d chainChains=%d chainCrossedFaces=%d floodPitFaces=%d floodBankFaces=%d "
              "networkMarkedFaces=%d unsupportedFaces=%d/%zu (faces where the f discount, task §2 item 5, actually "
              "has bite)\n",
              w.chainPockets, w.chainChains, w.chainCrossed, w.floodPit, w.floodBank, w.networkMarkedFaces,
              w.unsupportedFaces, w.faces.size());
}

// ---------------------------------------------------------------------------------------------
// Block F — fused result (v2, oracle промер side).
// ---------------------------------------------------------------------------------------------

void printFusedLine(const std::array<double, 2> &c, int face, const FusedFace &r)
{
  std::printf("F %6d %8.1f %8.1f label=%-7s weight=%.3f scores=Channel:%.3f,Ridge:%.3f,Pit:%.3f,Bank:%.3f\n", face,
              c[0], c[1], labelTag(r.label), r.weight, r.scores[0], r.scores[1], r.scores[2], r.scores[3]);
}

std::vector<FusedFace> fuseAll(const Stage4Mesh &mesh, const MeshWitnesses &w, double weightNetwork, double weightChain,
                               double theta, double fUnsupported)
{
  std::vector<FusedFace> out(w.faces.size());
  for (std::size_t f = 0; f < w.faces.size(); ++f)
  {
    out[f] = fuseFace(mesh, static_cast<int>(f), w.faces[f], weightNetwork, weightChain, theta, fUnsupported);
  }
  return out;
}

void runBlockF(const Stage4Mesh &mesh, const MeshWitnesses &w, const V2Populations &v2pop)
{
  std::printf("=== Block F: fused result at default knobs (weightNetwork=%.1f weightChain=%.1f theta=%.1f f=%.1f) "
              "===\n",
              kDefaultWeightNetwork, kDefaultWeightChain, kDefaultTheta, kDefaultF);
  std::printf("F ASSUMPTION support discount is a GATE: weight=(scoreWin/sum)*fEff, fEff=1.0 if "
              "featureSupported else the swept f; below theta -> label=background(mesh,face), weight=0.0\n");
  const std::vector<FusedFace> fused =
      fuseAll(mesh, w, kDefaultWeightNetwork, kDefaultWeightChain, kDefaultTheta, kDefaultF);
  for (std::size_t f = 0; f < fused.size(); ++f)
  {
    printFusedLine(worldCentroid(mesh, static_cast<int>(f)), static_cast<int>(f), fused[f]);
  }

  const std::vector<int> &classifierChannelFaces = v2pop.classifierChannelFaces;
  const std::vector<int> &channelFamily = v2pop.channelFamily;
  const std::vector<int> &setA = v2pop.setA;
  const std::vector<GeoCat> &cats = v2pop.cats;

  // The two промер populations are NOT nested: setA = faces the analytic centerline CROSSES,
  // family = faces whose CENTROID categorizes as Channel/ThalwegAxis/Flat. A face the axis clips
  // near a band edge can be in setA yet outside family — then axisCovered=22/22 and
  // newChannelOutsideFamily=0 contradict each other on that face. Print the overlap so the DoD
  // target's satisfiability is itself a measured number, not an assumption.
  {
    std::vector<char> inFam(cats.size(), 0);
    for (int cf : channelFamily)
    {
      inFam[static_cast<std::size_t>(cf)] = 1;
    }
    int inFamily = 0;
    std::printf("F SETA n=%zu faces:", setA.size());
    for (int af : setA)
    {
      std::printf(" %d", af);
      inFamily += inFam[static_cast<std::size_t>(af)] ? 1 : 0;
    }
    std::printf("\n");
    std::printf("F POPCHECK setAInFamily=%d/%zu setAOutsideFamily:", inFamily, setA.size());
    for (int af : setA)
    {
      if (!inFam[static_cast<std::size_t>(af)])
      {
        const std::array<double, 2> c = worldCentroid(mesh, af);
        std::printf(" %d(%.1f,%.1f,%s)", af, c[0], c[1], geoCatName(cats[static_cast<std::size_t>(af)]));
      }
    }
    std::printf("\n");
  }

  // (i) confusion: fused label x GeoCat — same layout as classifierConfusion (scoreboard.cpp), from FUSED labels.
  std::array<std::array<int, kGeoCatCount>, 8> confusion{};
  for (std::size_t f = 0; f < fused.size(); ++f)
  {
    ++confusion[static_cast<std::size_t>(idx(fused[f].label))][static_cast<std::size_t>(cats[f])];
  }
  std::printf("=== Block F (i): fused label x analytic GeoCat confusion ===\n");
  std::printf("FX %-8s", "label");
  for (int c = 0; c < kGeoCatCount; ++c)
  {
    std::printf(" %9s", geoCatName(static_cast<GeoCat>(c)));
  }
  std::printf("\n");
  for (int l = 0; l < 8; ++l)
  {
    std::printf("FX %-8s", featureName(static_cast<BathyFeature>(l)));
    for (int c = 0; c < kGeoCatCount; ++c)
    {
      std::printf(" %9d", confusion[static_cast<std::size_t>(l)][static_cast<std::size_t>(c)]);
    }
    std::printf("\n");
  }

  // (ii) the 13 ex-false-positive faces, fused label+scores.
  std::printf("=== Block F (ii): classifyAll-Channel census faces (members=%zu), fused result ===\n",
              classifierChannelFaces.size());
  for (int f : classifierChannelFaces)
  {
    printFusedLine(worldCentroid(mesh, f), f, fused[static_cast<std::size_t>(f)]);
  }

  // (iii) the 63 channel-family faces, fused label; split axis/flat/slope-wall.
  int famAxisChannel = 0, famFlatChannel = 0, famSlopeWallChannel = 0;
  int famAxisN = 0, famFlatN = 0, famSlopeWallN = 0;
  std::printf("=== Block F (iii): channel-family faces (members=%zu), fused result ===\n", channelFamily.size());
  for (int f : channelFamily)
  {
    printFusedLine(worldCentroid(mesh, f), f, fused[static_cast<std::size_t>(f)]);
    const bool isChannelFused = fused[static_cast<std::size_t>(f)].label == BathyFeature::Channel;
    if (cats[static_cast<std::size_t>(f)] == GeoCat::ThalwegAxis)
    {
      ++famAxisN;
      famAxisChannel += isChannelFused ? 1 : 0;
    }
    else if (cats[static_cast<std::size_t>(f)] == GeoCat::Flat)
    {
      ++famFlatN;
      famFlatChannel += isChannelFused ? 1 : 0;
    }
    else // GeoCat::Channel == the dredged-cut side slopes
    {
      ++famSlopeWallN;
      famSlopeWallChannel += isChannelFused ? 1 : 0;
    }
  }
  std::printf("F FAMILY axisChannel=%d/%d flatChannel=%d/%d slopeWallChannel=%d/%d\n", famAxisChannel, famAxisN,
              famFlatChannel, famFlatN, famSlopeWallChannel, famSlopeWallN);

  // Sweep: weightNetwork x weightChain x theta x f -> falsePosSuppressed/13, channelFamilyChannel/63,
  // axisCovered/22, newChannelOutsideFamily.
  std::printf("=== Block F sweep: F SWEEP weightNetwork weightChain theta f falsePosSuppressed channelFamilyChannel "
              "axisCovered newChannelOutsideFamily ===\n");
  static const std::array<double, 3> kWeights{0.5, 1.0, 2.0};
  static const std::array<double, 3> kThetas{0.3, 0.6, 1.0};
  static const std::array<double, 4> kFs{0.3, 0.5, 0.7, 1.0};
  bool anyWin = false;
  for (double wn : kWeights)
  {
    for (double wc : kWeights)
    {
      for (double th : kThetas)
      {
        for (double f : kFs)
        {
          const std::vector<FusedFace> cell = fuseAll(mesh, w, wn, wc, th, f);
          int suppressed = 0;
          for (int cf : classifierChannelFaces)
          {
            suppressed += cell[static_cast<std::size_t>(cf)].label != BathyFeature::Channel ? 1 : 0;
          }
          int famChannel = 0;
          for (int cf : channelFamily)
          {
            famChannel += cell[static_cast<std::size_t>(cf)].label == BathyFeature::Channel ? 1 : 0;
          }
          int axisCovered = 0;
          for (int af : setA)
          {
            axisCovered += cell[static_cast<std::size_t>(af)].label == BathyFeature::Channel ? 1 : 0;
          }
          std::vector<char> inFamily(cell.size(), 0);
          for (int cf : channelFamily)
          {
            inFamily[static_cast<std::size_t>(cf)] = 1;
          }
          int newOutside = 0;
          std::vector<int> outsideFaces;
          for (std::size_t f2 = 0; f2 < cell.size(); ++f2)
          {
            if (cell[f2].label == BathyFeature::Channel && !inFamily[f2])
            {
              ++newOutside;
              outsideFaces.push_back(static_cast<int>(f2));
            }
          }
          const bool win = suppressed == static_cast<int>(classifierChannelFaces.size()) &&
                           axisCovered == static_cast<int>(setA.size()) && newOutside == 0;
          anyWin = anyWin || win;
          std::printf("F SWEEP weightNetwork=%.1f weightChain=%.1f theta=%.1f f=%.1f falsePosSuppressed=%d/%zu "
                      "channelFamilyChannel=%d/%zu axisCovered=%d/%zu newChannelOutsideFamily=%d",
                      wn, wc, th, f, suppressed, classifierChannelFaces.size(), famChannel, channelFamily.size(),
                      axisCovered, setA.size(), newOutside);
          // task §3 Block F: "(target 0; list if >0)" — the list is PER CELL: outside sets are not
          // monotone across cells (measured: face 105 is outside-Channel at weightChain=2.0 theta=1.0
          // but Ridge at the low-theta cell), so one representative listing misattributes the rest.
          for (int of : outsideFaces)
          {
            std::printf(" %d(%s)", of, geoCatName(cats[static_cast<std::size_t>(of)]));
          }
          std::printf("\n");
        }
      }
    }
  }
  std::printf("KILLF anyWin=%d (DoD target: some swept cell reaches falsePosSuppressed=%zu/%zu AND "
              "axisCovered=%zu/%zu AND newChannelOutsideFamily=0)\n",
              anyWin ? 1 : 0, classifierChannelFaces.size(), classifierChannelFaces.size(), setA.size(), setA.size());
}

// ---------------------------------------------------------------------------------------------
// Block R — regression censuses (v1 + real chart smoke). No oracle; censuses + determinism only.
// ---------------------------------------------------------------------------------------------

void printCensus(const char *tag, const std::vector<BathyFeature> &labels)
{
  std::array<int, 8> counts{};
  for (BathyFeature l : labels)
  {
    ++counts[static_cast<std::size_t>(idx(l))];
  }
  std::printf("%s", tag);
  for (int l = 0; l < 8; ++l)
  {
    std::printf(" %s=%d", featureName(static_cast<BathyFeature>(l)), counts[static_cast<std::size_t>(l)]);
  }
  std::printf("\n");
}

void runBlockRScene(const char *name, const Stage4Mesh &mesh)
{
  const MeshWitnesses w = computeWitnesses(mesh);
  const std::vector<FusedFace> fused =
      fuseAll(mesh, w, kDefaultWeightNetwork, kDefaultWeightChain, kDefaultTheta, kDefaultF);
  const std::vector<BathyFeature> prodLabels = classifyAll(mesh);
  std::vector<BathyFeature> fusedLabels(fused.size());
  int changed = 0;
  for (std::size_t f = 0; f < fused.size(); ++f)
  {
    fusedLabels[f] = fused[f].label;
    changed += (fusedLabels[f] != prodLabels[f]) ? 1 : 0;
  }
  std::printf("=== Block R: %s (faces=%zu) ===\n", name, fused.size());
  printCensus("R classifyAll", prodLabels);
  printCensus("R fused     ", fusedLabels);
  std::printf("R changed=%d/%zu chainPockets=%d chainChains=%d chainCrossedFaces=%d\n", changed, fused.size(),
              w.chainPockets, w.chainChains, w.chainCrossed);
}

bool fileExists(const std::string &path)
{
  std::ifstream f(path);
  return f.good();
}

void runBlockR()
{
  std::printf("=== Block R: regression censuses (no oracle; determinism/census only) ===\n");
  runBlockRScene("v1", buildLabScene("v1").mesh);

  const std::string realChart = "data/enc/US5NY1CM.chart";
  if (fileExists(realChart))
  {
    const SparseChart chart = readChart(realChart);
    const Stage4Mesh mesh = buildMeshFromChart(chart);
    runBlockRScene(realChart.c_str(), mesh);
  }
  else
  {
    std::printf("R SKIP real chart %s not found\n", realChart.c_str());
  }
}

} // namespace

int main(int argc, char **argv)
{
  if (argc < 2 || std::string(argv[1]) != "v2")
  {
    std::fprintf(stderr, "usage: %s v2\n", argv[0]);
    return 2;
  }
  LabScene sc = buildLabScene("v2");
  const VerifSeabedParams p;

  std::printf("=== fusion_lab: scene=v2 faces=%zu nodes=%zu ===\n", sc.mesh.tin.ct.mesh.triangles.size(),
              sc.mesh.tin.ct.mesh.vertices.size());

  const MeshWitnesses w = computeWitnesses(sc.mesh);
  const V2Populations v2pop = computeV2Populations(sc.mesh, p);
  runBlockM(sc.mesh, w, v2pop);
  runBlockF(sc.mesh, w, v2pop);
  runBlockR();

  return 0;
}
