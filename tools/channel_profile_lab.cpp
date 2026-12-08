// CHANNEL_PROFILE_LAB (#142): the author's cross-profile channel recognizer — a deepening whose two
// banks rise to roughly the SAME height gives a channel POINT + ORIENTATION; chain proven profiles
// greedily into a centerline; the acceptance промер is #140's own criterion (face-set identity vs
// the analytic centerline), re-pointed at this recognizer's chain instead of `thalwegFromChart`
// (so #141's parked scaffold-CDT bug is never on this path). Block P measures whether the profile
// signal exists at all (oracle stations); Block C recognizes chart-only (ORACLE FENCE below);
// Block G' is the промер. NUMBERS ONLY: the agent forms the verdict (canon #100). Deterministic.
//
// v2 predicate (Fable redesign 2026-07-18, task §3a): the v1 "shoulder = whole-arm minimum,
// strictly inside" was measured UNSATISFIABLE BY CONSTRUCTION on a levee-less trapezoid cut into a
// monotone shelf (session rows 5-6: no bank crest exists to turn the walk around, so the arm
// minimum always lands at the transect edge -> clipped=1 on all 33 stations while the rim-pair
// signal is plainly present in the same table). v2: rim level = HydXS argmax (Garber 2024, the
// published objective, sign-adapted to positive-DOWN depth); spill crossings around the deepest
// sample; per-arm rim level = min depth in a BOUNDED 30 m window beyond each crossing. Orientation
// comes from the proven profile itself via a deterministic 12-direction axial scan (the author:
// "такой профиль даёт позицию и примерную ориентацию"; submarine practice iterates section
// orientation the same way — Geosphere 2018, digest §A), refined by bounding isobath edges
// depth-filtered to the profile's own rim window (v1's unfiltered radius mean was hijacked by the
// coastline at the harbour mouth: dirDeg=10 across a ~59-degree channel, session row 8).
//
// #143: the profile/chain mechanism itself (evalProfile, pitPockets, chainForPocket, chainsToPolys)
// moved to src/validate/profile_chain.{h,cpp} so the classifier-fusion lab can build the SAME
// chains without a second copy (archcheck-dup rule) — see that task's session table for the
// byte-identity re-verification of this tool's stdout across the move.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "dcel.h"
#include "geomorph/skeleton.h"
#include "point.h"
#include "seabed_verif.h"
#include "tin_field.h"
#include "validate/face_set.h"
#include "validate/lab_scene.h"
#include "validate/profile_chain.h"

using namespace leadline;

namespace
{

constexpr double kDegPerRad = 180.0 / M_PI;
constexpr int kScanDirs = 12; // axial direction scan at stations: 0..165 deg by 15 (mirrors
                              // profile_chain.cpp's own scan constant for Block C; Block P's use
                              // here is oracle-side diagnostics, not recognition)

struct Args
{
  double stepM = 25.0;
  double rimTolM = 0.5;
  double minCutM = 1.0;
  ChainOrient orient = ChainOrient::Prev;
};

Args parseArgs(int argc, char **argv)
{
  Args a;
  for (int i = 2; i < argc; ++i)
  {
    const std::string arg = argv[i];
    if (arg == "--step" && i + 1 < argc)
    {
      a.stepM = std::atof(argv[++i]);
    }
    else if (arg == "--rimtol" && i + 1 < argc)
    {
      a.rimTolM = std::atof(argv[++i]);
    }
    else if (arg == "--mincut" && i + 1 < argc)
    {
      a.minCutM = std::atof(argv[++i]);
    }
    else if (arg == "--orient" && i + 1 < argc)
    {
      const std::string v = argv[++i];
      a.orient = (v == "iso") ? ChainOrient::Iso : ChainOrient::Prev;
    }
  }
  return a;
}

struct Vec2
{
  double x = 0.0, y = 0.0;
};

Vec2 normalized(Vec2 v)
{
  const double len = std::hypot(v.x, v.y);
  return len > 0.0 ? Vec2{v.x / len, v.y / len} : Vec2{1.0, 0.0};
}

// yEnd = largest y <= 900 where the dredged cut still wins the depth max (#140's own findYEnd,
// duplicated here — the task's sanctioned shared move is faceSetOfWorldSamples/samplePolylinesAt1m
// only; this stays an oracle-side helper local to each tool, same as sampleAnalyticAxis below).
[[nodiscard]] double findYEnd(const VerifSeabedParams &p)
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

[[nodiscard]] std::vector<std::array<double, 2>> sampleAnalyticAxis(const VerifSeabedParams &p, double yEnd)
{
  std::vector<std::array<double, 2>> pts;
  for (double y = p.coastY; y <= yEnd; y += 1.0)
  {
    pts.push_back({verifChannelAxisX(p, y), y});
  }
  return pts;
}

// ---------------------------------------------------------------------------------------------
// Block P — predicate on ORACLE stations (task §3 Block P). Oracle-legal: stations come from the
// known axis, this block measures whether the profile signal exists, it recognizes nothing.
// evalProfile/ProfileResult/passesPredicate are the shared #142 mechanism (src/validate/profile_chain.h).
// ---------------------------------------------------------------------------------------------

struct StationRow
{
  double y = 0.0;
  ProfileResult prof;                          // axis-normal profile (spec direction)
  std::array<ProfileResult, kScanDirs> scan{}; // all 12 scan directions (for the scan sweep)
};

void printStationLine(double y, const ProfileResult &r)
{
  const int clipped = (!r.ok || r.clippedL || r.clippedR) ? 1 : 0;
  std::printf("P y=%.1f shoulderL=%.2f shoulderR=%.2f rimDelta=%.2f cut=%.2f width=%.2f centerOff=%.2f "
              "hydxsZ=%.2f hydxsD=%.2f clipped=%d\n",
              y, r.shoulderL, r.shoulderR, r.rimDelta, r.cutDepth, r.width, std::fabs(r.centerOffSigned), r.hydxsZ,
              r.hydxsD, clipped);
}

std::vector<StationRow> collectStations(const Stage4Mesh &mesh, const VerifSeabedParams &p, double yEnd, double H)
{
  std::vector<StationRow> rows;
  constexpr double kEpsY = 0.5;
  for (double y = 80.0; y <= yEnd; y += 20.0)
  {
    StationRow row;
    row.y = y;
    const double cx = verifChannelAxisX(p, y);
    const double dxdy = (verifChannelAxisX(p, y + kEpsY) - verifChannelAxisX(p, y - kEpsY)) / (2.0 * kEpsY);
    const Vec2 tangent = normalized(Vec2{dxdy, 1.0});
    row.prof = evalProfile(mesh.tin, mesh.dcel, mesh.quant, ProfileQuery{cx, y, -tangent.y, tangent.x, H});
    for (int k = 0; k < kScanDirs; ++k)
    {
      const double th = M_PI * k / kScanDirs;
      row.scan[static_cast<std::size_t>(k)] =
          evalProfile(mesh.tin, mesh.dcel, mesh.quant, ProfileQuery{cx, y, std::cos(th), std::sin(th), H});
    }
    rows.push_back(row);
  }
  return rows;
}

// Best scan direction per station at the CLI thresholds: passing max-cut, else unclipped max-cut.
void printScanLine(const StationRow &row, double rimTol, double minCut)
{
  int bestK = -1;
  bool bestPass = false;
  for (int k = 0; k < kScanDirs; ++k)
  {
    const ProfileResult &r = row.scan[static_cast<std::size_t>(k)];
    const bool pass = passesPredicate(r, rimTol, minCut);
    const bool unclipped = r.ok && !r.clippedL && !r.clippedR;
    if (!unclipped)
    {
      continue;
    }
    if (bestK < 0 || (pass && !bestPass) ||
        (pass == bestPass && r.cutDepth > row.scan[static_cast<std::size_t>(bestK)].cutDepth))
    {
      bestK = k;
      bestPass = pass;
    }
  }
  if (bestK < 0)
  {
    std::printf("P SCAN y=%.1f dirDeg=nan pass=0 rimDelta=0.00 cut=0.00 width=0.00 hydxsD=0.00\n", row.y);
    return;
  }
  const ProfileResult &r = row.scan[static_cast<std::size_t>(bestK)];
  std::printf("P SCAN y=%.1f dirDeg=%.0f pass=%d rimDelta=%.2f cut=%.2f width=%.2f hydxsD=%.2f\n", row.y,
              180.0 * bestK / kScanDirs, bestPass ? 1 : 0, r.rimDelta, r.cutDepth, r.width, r.hydxsD);
}

const std::array<double, 4> kRimTols{0.2, 0.5, 1.0, 2.0}; // 2.0 added in v2: the fixture's channel
// crosses the shore-normal Dean gradient obliquely, so its TRUE rims differ by up to ~1.3-2 m
// where the axis is tilted — a property of the terrain, not noise (task §3a).
const std::array<double, 3> kMinCuts{0.5, 1.0, 2.0};

void runBlockP(const std::vector<StationRow> &rows, const Args &args)
{
  std::printf("=== Block P: profile predicate on oracle stations, axis-normal direction (P y shoulderL shoulderR "
              "rimDelta cut width centerOff hydxsZ hydxsD clipped) ===\n");
  for (const StationRow &row : rows)
  {
    printStationLine(row.y, row.prof);
  }
  std::printf("=== Block P scan: best of 12 axial directions per station, pass at CLI thresholds (rimtol=%.1f "
              "mincut=%.1f) ===\n",
              args.rimTolM, args.minCutM);
  for (const StationRow &row : rows)
  {
    printScanLine(row, args.rimTolM, args.minCutM);
  }

  std::printf("=== Block P sweep: P SWEEP rimTol minCut detected/stations scanDetected/stations ===\n");
  int bestNormal = 0, bestScan = 0;
  for (double rt : kRimTols)
  {
    for (double mc : kMinCuts)
    {
      int detected = 0, scanDetected = 0;
      for (const StationRow &row : rows)
      {
        detected += passesPredicate(row.prof, rt, mc) ? 1 : 0;
        bool any = false;
        for (const ProfileResult &r : row.scan)
        {
          any = any || passesPredicate(r, rt, mc);
        }
        scanDetected += any ? 1 : 0;
      }
      bestNormal = std::max(bestNormal, detected);
      bestScan = std::max(bestScan, scanDetected);
      std::printf("P SWEEP rimTol=%.1f minCut=%.1f detected=%d/%zu scanDetected=%d/%zu\n", rt, mc, detected,
                  rows.size(), scanDetected, rows.size());
    }
  }
  std::printf("KILLP bestDetected=%d/%zu bestScanDetected=%d/%zu half=%.1f (kill criterion (a): scan best must be >= "
              "half)\n",
              bestNormal, rows.size(), bestScan, rows.size(), rows.size() / 2.0);
}

// ---------------------------------------------------------------------------------------------
// Block C — chart-only recognition (task §3 Block C). ORACLE FENCE: nothing below this point up to
// runBlockC's return may call verifSeabed*/verifChannel*/categorizeV2Node — checked first by
// reading includes/call sites (task §3, mirrors #140's Block S fence). pitPockets/chainForPocket
// are the shared #142 mechanism (src/validate/profile_chain.h) — this file only seeds, prints, and
// sweeps.
// ---------------------------------------------------------------------------------------------

Vec2 worldFaceCentroid(const Stage4Mesh &mesh, int face)
{
  const Point c = faceCentroid(mesh.tin, face);
  return {mesh.quant.toWorldX(c.x), mesh.quant.toWorldY(c.y)};
}

std::vector<Chain> runBlockC(const Stage4Mesh &mesh, double H, const Args &args)
{
  std::printf("=== Block C: chart-only seeding + greedy chaining (ORACLE FENCE) ===\n");
  const std::vector<int> cls = floodFlatClass(mesh.tin, mesh.dcel);
  int pitFaces = 0;
  for (int c : cls)
  {
    pitFaces += c == 1 ? 1 : 0;
  }
  const std::vector<std::vector<int>> pockets = pitPockets(mesh.dcel, cls);
  int pocketsGe2 = 0;
  for (const std::vector<int> &pk : pockets)
  {
    pocketsGe2 += pk.size() >= 2 ? 1 : 0;
  }
  // v2: ALL pit pockets seed (>=1 face) — the v2 chart carries exactly one >=2-face pocket (at the
  // mouth), so the >=2 gate starved the recognizer of its mid-channel seed for no measured reason.
  std::printf("C CENSUS pitFaces=%d pockets=%zu pocketsGE2=%d\n", pitFaces, pockets.size(), pocketsGe2);

  std::vector<Chain> chains;
  int seedsPassed = 0;
  for (std::size_t i = 0; i < pockets.size(); ++i)
  {
    const SeedOutcome o = chainForPocket(mesh, static_cast<int>(i), pockets[i],
                                         ChainParams{H, args.rimTolM, args.minCutM, args.stepM, args.orient});
    std::printf("C SEED pocket=%zu faces=%zu wx=%.1f wy=%.1f scanPass=%d profDirDeg=%.0f cut=%.2f rim=%.2f "
                "chainDirDeg=%.1f\n",
                i, pockets[i].size(), o.seed[0], o.seed[1], o.scan.pass ? 1 : 0, o.scan.dirRad * kDegPerRad,
                o.scan.prof.cutDepth, o.scan.prof.rimDelta, o.chainDirRad * kDegPerRad);
    seedsPassed += o.scan.pass ? 1 : 0;
    double lenM = 0.0;
    for (std::size_t k = 0; k + 1 < o.chain.points.size(); ++k)
    {
      lenM +=
          std::hypot(o.chain.points[k + 1].wx - o.chain.points[k].wx, o.chain.points[k + 1].wy - o.chain.points[k].wy);
    }
    std::printf("C chain=%zu seedPocket=%d verts=%zu lenM=%.1f\n", chains.size(), o.chain.seedPocket,
                o.chain.points.size(), lenM);
    for (const ChainPoint &pt : o.chain.points)
    {
      std::printf("C %zu %8.1f %8.1f %8.2f %8.2f cut=%.2f rim=%.2f\n", chains.size(), pt.wx, pt.wy, pt.anglePrevDeg,
                  pt.angleIsoDeg, pt.cut, pt.rim);
    }
    chains.push_back(o.chain);
  }
  std::printf("KILLC_SEED pitFaces=%d pockets=%zu seedsPassed=%d (kill criterion (b): pockets and seedsPassed must "
              "both be > 0)\n",
              pitFaces, pockets.size(), seedsPassed);
  return chains;
}

// Quiet variant for the Block G' sweep (36 reruns) — same chainForPocket, no printing.
std::vector<Chain> runChainsQuiet(const Stage4Mesh &mesh, const std::vector<std::vector<int>> &pockets, double H,
                                  double rimTol, double minCut, double stepM, ChainOrient orient)
{
  std::vector<Chain> chains;
  for (std::size_t i = 0; i < pockets.size(); ++i)
  {
    chains.push_back(
        chainForPocket(mesh, static_cast<int>(i), pockets[i], ChainParams{H, rimTol, minCut, stepM, orient}).chain);
  }
  return chains;
}

// ---------------------------------------------------------------------------------------------
// Block G' — the face-set промер, re-pointed at Block C's chains (task §3 Block G'). Oracle-legal
// (this is the acceptance criterion, not recognition) — mirrors #140 Block G exactly, reusing the
// SAME shared face-set sampler (src/validate/face_set.h) for both Set A and Set B.
// ---------------------------------------------------------------------------------------------

void printMissListing(const Stage4Mesh &mesh, const char *which, const std::vector<int> &faces)
{
  std::vector<std::pair<double, int>> byY;
  byY.reserve(faces.size());
  for (int f : faces)
  {
    byY.emplace_back(worldFaceCentroid(mesh, f).y, f);
  }
  std::sort(byY.begin(), byY.end());
  for (const auto &[cy, f] : byY)
  {
    const Vec2 w = worldFaceCentroid(mesh, f);
    std::printf("G MISS %s %6d %8.1f %8.1f\n", which, f, w.x, w.y);
  }
}

void printYHistogram(const Stage4Mesh &mesh, const std::vector<int> &aMinusB)
{
  std::printf("=== KILLC_HIST A\\B histogram (50 m y bins): C y0 y1 n ===\n");
  std::vector<double> ys;
  for (int f : aMinusB)
  {
    ys.push_back(worldFaceCentroid(mesh, f).y);
  }
  if (ys.empty())
  {
    std::printf("KILLC_HIST empty (A\\B has no faces)\n");
    return;
  }
  std::sort(ys.begin(), ys.end());
  const int bins = static_cast<int>(ys.back() / 50.0) + 1;
  std::vector<int> counts(static_cast<std::size_t>(bins), 0);
  for (double y : ys)
  {
    ++counts[static_cast<std::size_t>(y / 50.0)];
  }
  for (std::size_t b = 0; b < counts.size(); ++b)
  {
    if (counts[b] > 0)
    {
      std::printf("C %6.0f %6.0f %5d\n", static_cast<double>(b) * 50.0, static_cast<double>(b + 1) * 50.0, counts[b]);
    }
  }
}

// Промер-domain clip (v2, task §3a): Set A is DEFINED on y in [coastY, yEnd] (#140 Block G), so
// the identity criterion compares both curves over that same domain. The chain itself is NOT
// clipped — Block C prints its full extent, and the unclipped G line below keeps any sub-coast
// faces visible (on v2 the chain legitimately follows the cut notch south of the coastline, where
// the analytic truth is still 12 m water but A never samples). Промер side, oracle-legal.
std::vector<std::array<double, 2>> clipToDomain(const std::vector<std::array<double, 2>> &pts, double y0)
{
  std::vector<std::array<double, 2>> out;
  for (const std::array<double, 2> &pt : pts)
  {
    if (pt[1] >= y0)
    {
      out.push_back(pt);
    }
  }
  return out;
}

struct SetDiff
{
  std::set<int> b;
  std::vector<int> aMinusB, bMinusA;
};

SetDiff diffAgainst(const std::set<int> &a, const std::vector<int> &setBVec)
{
  SetDiff d;
  d.b.insert(setBVec.begin(), setBVec.end());
  std::set_difference(a.begin(), a.end(), d.b.begin(), d.b.end(), std::back_inserter(d.aMinusB));
  std::set_difference(d.b.begin(), d.b.end(), a.begin(), a.end(), std::back_inserter(d.bMinusA));
  return d;
}

// (c) any accepted center farther than bedHalfWidth from the analytic centerline within
// y in [70, yEnd] — промер side, oracle legal (#140 KILLA, inherited per task §5(c)).
int countKillA(const std::vector<Chain> &chains, const VerifSeabedParams &p, double yEnd, double *worstOff,
               double *worstX, double *worstY)
{
  int violations = 0;
  for (const Chain &c : chains)
  {
    for (const ChainPoint &pt : c.points)
    {
      if (pt.wy < 70.0 || pt.wy > yEnd)
      {
        continue;
      }
      const double off = std::fabs(pt.wx - verifChannelAxisX(p, pt.wy));
      if (off > p.bedHalfWidth)
      {
        ++violations;
        if (worstOff != nullptr && off > *worstOff)
        {
          *worstOff = off;
          *worstX = pt.wx;
          *worstY = pt.wy;
        }
      }
    }
  }
  return violations;
}

void runBlockGPrime(const Stage4Mesh &mesh, const VerifSeabedParams &p, double yEnd,
                    const std::vector<Chain> &defaultChains, const Args &args, double H)
{
  const std::vector<int> setAVec = faceSetOfWorldSamples(mesh, sampleAnalyticAxis(p, yEnd));
  const std::set<int> a(setAVec.begin(), setAVec.end());
  const std::vector<std::array<double, 2>> defPts = samplePolylinesAt1m(mesh, chainsToPolys(mesh, defaultChains));
  const SetDiff raw = diffAgainst(a, faceSetOfWorldSamples(mesh, defPts));
  const SetDiff clip = diffAgainst(a, faceSetOfWorldSamples(mesh, clipToDomain(defPts, p.coastY)));

  std::printf("=== Block G': face-set промер (yEnd=%.1f, step=%.0fm rimtol=%.1f mincut=%.1f) ===\n", yEnd, args.stepM,
              args.rimTolM, args.minCutM);
  std::printf("G |A|=%zu |B|=%zu |A\\B|=%zu |B\\A|=%zu\n", a.size(), raw.b.size(), raw.aMinusB.size(),
              raw.bMinusA.size());
  std::printf("G CLIP (B clipped to y>=%.0f, A's own domain) |A|=%zu |B'|=%zu |A\\B'|=%zu |B'\\A|=%zu\n", p.coastY,
              a.size(), clip.b.size(), clip.aMinusB.size(), clip.bMinusA.size());
  printMissListing(mesh, "A\\B", raw.aMinusB);
  printMissListing(mesh, "B\\A", raw.bMinusA);
  printYHistogram(mesh, raw.aMinusB);

  std::printf("=== Block G' sweep (B domain-clipped; killA = kill-(c) violations of that cell's chains): "
              "G SWEEP rimTol minCut step |A| |B'| |A\\B'| |B'\\A| killA ===\n");
  static const std::array<double, 3> kSteps{15.0, 25.0, 50.0};
  const std::vector<int> cls = floodFlatClass(mesh.tin, mesh.dcel);
  const std::vector<std::vector<int>> pockets = pitPockets(mesh.dcel, cls);
  bool anyExactMatch = false;
  for (double rt : kRimTols)
  {
    for (double mc : kMinCuts)
    {
      for (double st : kSteps)
      {
        const std::vector<Chain> chains = runChainsQuiet(mesh, pockets, H, rt, mc, st, args.orient);
        const std::vector<std::array<double, 2>> pts =
            clipToDomain(samplePolylinesAt1m(mesh, chainsToPolys(mesh, chains)), p.coastY);
        const SetDiff d = diffAgainst(a, faceSetOfWorldSamples(mesh, pts));
        const int killA = countKillA(chains, p, yEnd, nullptr, nullptr, nullptr);
        anyExactMatch = anyExactMatch || (d.aMinusB.empty() && d.bMinusA.empty() && killA == 0);
        std::printf("G SWEEP rimTol=%.1f minCut=%.1f step=%.0f |A|=%zu |B'|=%zu |A\\B'|=%zu |B'\\A|=%zu killA=%d\n", rt,
                    mc, st, a.size(), d.b.size(), d.aMinusB.size(), d.bMinusA.size(), killA);
      }
    }
  }
  std::printf("KILLG anyExactMatch=%d (DoD 4 target: some swept cell reaches A == B on the промер domain with "
              "killA=0)\n",
              anyExactMatch ? 1 : 0);
}

void printKillA(const std::vector<Chain> &chains, const VerifSeabedParams &p, double yEnd)
{
  double worstOff = 0.0, worstX = 0.0, worstY = 0.0;
  const int violations = countKillA(chains, p, yEnd, &worstOff, &worstX, &worstY);
  std::printf("KILLA violations=%d worstOffM=%.2f at=(%.1f,%.1f) bedHalfWidth=%.1f\n", violations, worstOff, worstX,
              worstY, p.bedHalfWidth);
}

} // namespace

int main(int argc, char **argv)
{
  if (argc < 2 || std::string(argv[1]) != "v2")
  {
    std::fprintf(stderr, "usage: %s v2 [--step M] [--rimtol M] [--mincut M] [--orient prev|iso]\n", argv[0]);
    return 2;
  }
  const Args args = parseArgs(argc, argv);
  LabScene sc = buildLabScene("v2");
  const VerifSeabedParams p;
  const double yEnd = findYEnd(p);
  const double H = 5.0 * p.bedHalfWidth; // v2: 200 m — the product TIN smears the cut's spill
  // crossings to ~145 m from the axis (session row 5's dump), and the 30 m bank window must fit
  // beyond them; 4x left the windows truncated exactly where the signal lives.

  std::printf("=== channel_profile_lab: scene=v2 faces=%zu nodes=%zu step=%.0fm rimtol=%.1f mincut=%.1f orient=%s "
              "===\n",
              sc.mesh.tin.ct.mesh.triangles.size(), sc.mesh.tin.ct.mesh.vertices.size(), args.stepM, args.rimTolM,
              args.minCutM, args.orient == ChainOrient::Iso ? "iso" : "prev");

  const std::vector<StationRow> stations = collectStations(sc.mesh, p, yEnd, H);
  runBlockP(stations, args);
  const std::vector<Chain> chains = runBlockC(sc.mesh, H, args);
  runBlockGPrime(sc.mesh, p, yEnd, chains, args, H);
  printKillA(chains, p, yEnd);

  return 0;
}
