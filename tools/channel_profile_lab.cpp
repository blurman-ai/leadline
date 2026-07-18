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
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "dcel.h"
#include "geomorph/skeleton.h"
#include "interpolate/sample.h"
#include "point.h"
#include "seabed_verif.h"
#include "tin_field.h"
#include "validate/face_set.h"
#include "validate/lab_scene.h"

using namespace leadline;

namespace
{

constexpr double kDegPerRad = 180.0 / M_PI;
constexpr double kBankWinM = 30.0;      // bounded rim window beyond each spill crossing (v2)
constexpr double kRimMarginM = 0.3;     // rim-isobath depth-window margin for the iso filter (v2)
constexpr double kBoundingEdgeR = 50.0; // radius for bounding-edge direction (task §2)
constexpr int kFailStop = 2;            // consecutive predicate failures that end a chain walk
constexpr int kScanDirs = 12;           // axial direction scan at seeds/stations: 0..165 deg by 15

enum class Orient
{
  Prev,
  Iso
};

struct Args
{
  double stepM = 25.0;
  double rimTolM = 0.5;
  double minCutM = 1.0;
  Orient orient = Orient::Prev;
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
      a.orient = (v == "iso") ? Orient::Iso : Orient::Prev;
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
// The v2 profile predicate (task §3a). Oracle-legal only via ITS CALLERS (Block P passes oracle
// stations; Block C passes chart-derived centers/directions) — everything below reads only the
// product TIN via sampleDepth, no VerifSeabed*/categorizeV2Node.
// ---------------------------------------------------------------------------------------------

// Transect sampled every 1 m: signed offsets s, depths d (nullopt = outside hull), deepest sample.
struct Transect
{
  std::vector<double> s;
  std::vector<std::optional<double>> d;
  int deepIdx = -1;
  double deepVal = 0.0;
};

Transect sampleTransect(const TinField &tin, const Dcel &dcel, const Quantizer &quant, double cx, double cy, double nx,
                        double ny, double H)
{
  Transect t;
  const int n = static_cast<int>(H);
  for (int i = -n; i <= n; ++i)
  {
    const double si = static_cast<double>(i);
    t.s.push_back(si);
    t.d.push_back(sampleDepth(tin, dcel, quant.toGrid(cx + si * nx, cy + si * ny)));
  }
  for (std::size_t i = 0; i < t.d.size(); ++i)
  {
    if (t.d[i] && (t.deepIdx < 0 || *t.d[i] > t.deepVal))
    {
      t.deepVal = *t.d[i];
      t.deepIdx = static_cast<int>(i);
    }
  }
  return t;
}

struct HydxsPick
{
  double z = 0.0, D = 0.0;
  int lo = -1, hi = -1;
};

// HydXS argmax hydraulic depth (Garber et al. 2024 WRR, DOI:10.1029/2023WR035269; depth is
// positive DOWN here, so "submerged below trial level z" means depth_i > z): sweep z downward from
// the deepest sample in 0.05 m steps; wet span = contiguous samples deeper than z around the
// deepest; D = area/width. The sweep stops when the span reaches the transect end or a hull gap —
// beyond that D is edge-truncated, not a channel measure. The argmax level IS the rim level.
std::optional<HydxsPick> hydxsArgmax(const Transect &t)
{
  const int n = static_cast<int>(t.d.size());
  HydxsPick best;
  int lo = t.deepIdx, hi = t.deepIdx;
  for (double z = t.deepVal - 0.05;; z -= 0.05)
  {
    while (lo > 0 && t.d[static_cast<std::size_t>(lo - 1)] && *t.d[static_cast<std::size_t>(lo - 1)] > z)
    {
      --lo;
    }
    while (hi < n - 1 && t.d[static_cast<std::size_t>(hi + 1)] && *t.d[static_cast<std::size_t>(hi + 1)] > z)
    {
      ++hi;
    }
    if (lo == 0 || hi == n - 1 || !t.d[static_cast<std::size_t>(lo - 1)] || !t.d[static_cast<std::size_t>(hi + 1)])
    {
      break;
    }
    const double width = t.s[static_cast<std::size_t>(hi)] - t.s[static_cast<std::size_t>(lo)];
    if (width <= 0.0)
    {
      continue;
    }
    double area = 0.0;
    for (int i = lo; i < hi; ++i)
    {
      area += 0.5 * (std::max(0.0, *t.d[static_cast<std::size_t>(i)] - z) +
                     std::max(0.0, *t.d[static_cast<std::size_t>(i + 1)] - z));
    }
    const double dz = area / width;
    if (dz > best.D)
    {
      best = {z, dz, lo, hi};
    }
  }
  if (best.lo < 0)
  {
    return std::nullopt;
  }
  return best;
}

// Linear-interpolated s of the crossing of level z between samples i and j (both non-null).
double interpCross(const Transect &t, int i, int j, double z)
{
  const double di = *t.d[static_cast<std::size_t>(i)];
  const double dj = *t.d[static_cast<std::size_t>(j)];
  if (di == dj)
  {
    return t.s[static_cast<std::size_t>(i)];
  }
  const double f = (z - di) / (dj - di);
  return t.s[static_cast<std::size_t>(i)] + f * (t.s[static_cast<std::size_t>(j)] - t.s[static_cast<std::size_t>(i)]);
}

struct Bank
{
  double level = 0.0;
  bool clipped = true;
};

// Per-arm rim level: the shallowest depth within kBankWinM beyond the spill crossing — a BOUNDED
// window (v2). The v1 whole-arm minimum was unsatisfiable by construction on a levee-less
// trapezoid cut into a monotone shelf (session rows 5-6). Clipped when the window leaves the
// transect or the hull.
Bank bankBeyond(const Transect &t, double crossS, int dirSign)
{
  Bank b;
  const double s0 = crossS;
  const double s1 = crossS + dirSign * kBankWinM;
  const double lo = std::min(s0, s1);
  const double hi = std::max(s0, s1);
  if (lo < t.s.front() || hi > t.s.back())
  {
    return b;
  }
  double level = 1e18;
  for (std::size_t i = 0; i < t.s.size(); ++i)
  {
    if (t.s[i] < lo || t.s[i] > hi)
    {
      continue;
    }
    if (!t.d[i])
    {
      return b;
    }
    level = std::min(level, *t.d[i]);
  }
  b.level = level;
  b.clipped = false;
  return b;
}

struct ProfileResult
{
  bool ok = false; // interior deepest sample AND a HydXS argmax with interior crossings exist
  bool clippedL = false, clippedR = false;
  double shoulderL = 0.0, shoulderR = 0.0; // v2: bounded-window rim levels (bankBeyond)
  double deepestDepth = 0.0;
  double rimDelta = 0.0;
  double cutDepth = 0.0;
  double width = 0.0;
  double centerOffSigned = 0.0; // signed s (meters) of the crossings' midpoint, relative to (cx,cy)
  double hydxsZ = 0.0, hydxsD = 0.0;
};

ProfileResult evalProfile(const TinField &tin, const Dcel &dcel, const Quantizer &quant, double cx, double cy,
                          double nx, double ny, double H)
{
  ProfileResult r;
  const Transect t = sampleTransect(tin, dcel, quant, cx, cy, nx, ny, H);
  const int n = static_cast<int>(t.d.size());
  if (t.deepIdx <= 0 || t.deepIdx >= n - 1)
  {
    return r;
  }
  r.deepestDepth = t.deepVal;
  const std::optional<HydxsPick> hx = hydxsArgmax(t);
  if (!hx)
  {
    return r;
  }
  r.hydxsZ = hx->z;
  r.hydxsD = hx->D;
  const double crossL = interpCross(t, hx->lo - 1, hx->lo, hx->z);
  const double crossR = interpCross(t, hx->hi, hx->hi + 1, hx->z);
  r.width = crossR - crossL;
  r.centerOffSigned = 0.5 * (crossL + crossR);
  const Bank bl = bankBeyond(t, crossL, -1);
  const Bank br = bankBeyond(t, crossR, +1);
  r.clippedL = bl.clipped;
  r.clippedR = br.clipped;
  r.shoulderL = bl.level;
  r.shoulderR = br.level;
  if (!bl.clipped && !br.clipped)
  {
    r.rimDelta = std::fabs(bl.level - br.level);
    r.cutDepth = t.deepVal - std::max(bl.level, br.level);
  }
  r.ok = true;
  return r;
}

bool passesPredicate(const ProfileResult &r, double rimTol, double minCut)
{
  return r.ok && !r.clippedL && !r.clippedR && r.rimDelta <= rimTol && r.cutDepth >= minCut;
}

// ---------------------------------------------------------------------------------------------
// Direction machinery (v2). Chart-only: reads constrained edges and TIN depths.
// ---------------------------------------------------------------------------------------------

// Length-weighted axial mean (angles mod pi via the doubled-angle vector, Mardia & Jupp 2000).
struct AxialMean
{
  double sumCos = 0.0, sumSin = 0.0;
  void add(double ex, double ey, double w)
  {
    const double th = std::atan2(ey, ex);
    sumCos += w * std::cos(2.0 * th);
    sumSin += w * std::sin(2.0 * th);
  }
  [[nodiscard]] bool empty() const { return sumCos == 0.0 && sumSin == 0.0; }
  [[nodiscard]] double rad() const { return 0.5 * std::atan2(sumSin, sumCos); }
};

// Bounding-edge direction at (wx, wy): axial mean over constrained non-wall edges with midpoint
// within R. v2: when a rim depth window (winLo, winHi) is given, keep only edges whose mean
// endpoint depth lies inside it — the deepening's OWN bounding isobaths ("ограничивающих рёбер
// изобат"); this excludes the coastline and ambient-level contours, whose direction near the
// harbour mouth was measured to hijack the unfiltered mean (session row 8: dirDeg=10 across a
// ~59-degree channel). Falls back to the unfiltered mean when no rim edge is in range.
double boundingEdgeDirectionRad(const Stage4Mesh &mesh, double wx, double wy, double R, bool useWin, double winLo,
                                double winHi)
{
  AxialMean filt, all;
  const Dcel &dcel = mesh.dcel;
  for (std::size_t he = 0; he < dcel.halfEdges.size(); ++he)
  {
    const HalfEdge &e = dcel.halfEdges[he];
    if (!e.constrained || e.wall)
    {
      continue;
    }
    const int dst = halfEdgeDest(dcel, static_cast<int>(he));
    const Point &ov = dcel.vertices[static_cast<std::size_t>(e.origin)];
    const Point &dv = dcel.vertices[static_cast<std::size_t>(dst)];
    const double ox = mesh.quant.toWorldX(ov.x), oy = mesh.quant.toWorldY(ov.y);
    const double dx = mesh.quant.toWorldX(dv.x), dy = mesh.quant.toWorldY(dv.y);
    if (std::hypot(0.5 * (ox + dx) - wx, 0.5 * (oy + dy) - wy) > R)
    {
      continue;
    }
    const double ex = dx - ox, ey = dy - oy;
    const double length = std::hypot(ex, ey);
    if (length <= 0.0)
    {
      continue;
    }
    all.add(ex, ey, length);
    const double dm =
        0.5 * (mesh.tin.depth[static_cast<std::size_t>(e.origin)] + mesh.tin.depth[static_cast<std::size_t>(dst)]);
    if (useWin && dm > winLo && dm < winHi)
    {
      filt.add(ex, ey, length);
    }
  }
  const AxialMean &use = (useWin && !filt.empty()) ? filt : all;
  return use.empty() ? 0.0 : use.rad();
}

// Pick the axial representative (theta or theta+pi) closest to ref — axial data has no forward/
// backward, but the chain walk does; without this the iso update could silently reverse the walk.
double alignAxial(double axialRad, double refRad)
{
  return std::cos(axialRad - refRad) < 0.0 ? axialRad + M_PI : axialRad;
}

// Iso-refined direction at an accepted center, filtered to the profile's own rim depth window.
double isoDirAt(const Stage4Mesh &mesh, double wx, double wy, const ProfileResult &prof)
{
  const double lo = prof.hydxsZ + kRimMarginM;
  const double hi = prof.deepestDepth - kRimMarginM;
  return boundingEdgeDirectionRad(mesh, wx, wy, kBoundingEdgeR, hi > lo, lo, hi);
}

// Deterministic axial direction scan: the author's design takes orientation FROM the proven
// profile ("такой профиль даёт позицию и примерную ориентацию"); v1's radius edge-mean is only the
// REFINEMENT step. Among directions whose profile passes the predicate, pick the largest cutDepth;
// if none passes, report the best unclipped profile with pass=false (numbers, not a detection).
struct ScanPick
{
  bool pass = false;
  double dirRad = 0.0;
  ProfileResult prof;
};

ScanPick directionScan(const Stage4Mesh &mesh, double cx, double cy, double H, double rimTol, double minCut)
{
  ScanPick best, bestAny;
  for (int k = 0; k < kScanDirs; ++k)
  {
    const double th = M_PI * k / kScanDirs;
    const ProfileResult r = evalProfile(mesh.tin, mesh.dcel, mesh.quant, cx, cy, std::cos(th), std::sin(th), H);
    if (passesPredicate(r, rimTol, minCut) && (!best.pass || r.cutDepth > best.prof.cutDepth))
    {
      best = {true, th, r};
    }
    if (r.ok && !r.clippedL && !r.clippedR && r.cutDepth > bestAny.prof.cutDepth)
    {
      bestAny = {false, th, r};
    }
  }
  return best.pass ? best : bestAny;
}

// ---------------------------------------------------------------------------------------------
// Block P — predicate on ORACLE stations (task §3 Block P). Oracle-legal: stations come from the
// known axis, this block measures whether the profile signal exists, it recognizes nothing.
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
    row.prof = evalProfile(mesh.tin, mesh.dcel, mesh.quant, cx, y, -tangent.y, tangent.x, H);
    for (int k = 0; k < kScanDirs; ++k)
    {
      const double th = M_PI * k / kScanDirs;
      row.scan[static_cast<std::size_t>(k)] =
          evalProfile(mesh.tin, mesh.dcel, mesh.quant, cx, y, std::cos(th), std::sin(th), H);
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
// reading includes/call sites (task §3, mirrors #140's Block S fence).
// ---------------------------------------------------------------------------------------------

// Connected components of PIT faces (floodFlatClass == 1) on the PRODUCT TIN: BFS via
// neighborFace, face-index order for determinism.
std::vector<std::vector<int>> pitPockets(const Dcel &dcel, const std::vector<int> &cls)
{
  std::vector<std::vector<int>> pockets;
  std::vector<char> seen(cls.size(), 0);
  for (int f = 0; f < static_cast<int>(cls.size()); ++f)
  {
    if (cls[static_cast<std::size_t>(f)] != 1 || seen[static_cast<std::size_t>(f)])
    {
      continue;
    }
    std::vector<int> pocket;
    std::vector<int> stack{f};
    seen[static_cast<std::size_t>(f)] = 1;
    while (!stack.empty())
    {
      const int cur = stack.back();
      stack.pop_back();
      pocket.push_back(cur);
      for (int k = 0; k < 3; ++k)
      {
        const int g = neighborFace(dcel, 3 * cur + k);
        if (g >= 0 && cls[static_cast<std::size_t>(g)] == 1 && !seen[static_cast<std::size_t>(g)])
        {
          seen[static_cast<std::size_t>(g)] = 1;
          stack.push_back(g);
        }
      }
    }
    std::sort(pocket.begin(), pocket.end());
    pockets.push_back(pocket);
  }
  return pockets;
}

double faceAreaWorld(const Stage4Mesh &mesh, int face)
{
  const Triangle &t = mesh.tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const std::vector<Point> &v = mesh.tin.ct.mesh.vertices;
  const double ax = mesh.quant.toWorldX(v[static_cast<std::size_t>(t.a)].x);
  const double ay = mesh.quant.toWorldY(v[static_cast<std::size_t>(t.a)].y);
  const double bx = mesh.quant.toWorldX(v[static_cast<std::size_t>(t.b)].x);
  const double by = mesh.quant.toWorldY(v[static_cast<std::size_t>(t.b)].y);
  const double cx = mesh.quant.toWorldX(v[static_cast<std::size_t>(t.c)].x);
  const double cy = mesh.quant.toWorldY(v[static_cast<std::size_t>(t.c)].y);
  return 0.5 * std::fabs((bx - ax) * (cy - ay) - (cx - ax) * (by - ay));
}

Vec2 worldFaceCentroid(const Stage4Mesh &mesh, int face)
{
  const Point c = faceCentroid(mesh.tin, face);
  return {mesh.quant.toWorldX(c.x), mesh.quant.toWorldY(c.y)};
}

// Area-weighted centroid of a pocket's faces (task §3 Block C seeding).
Vec2 pocketCentroid(const Stage4Mesh &mesh, const std::vector<int> &pocket)
{
  double sumX = 0.0, sumY = 0.0, sumA = 0.0;
  for (int f : pocket)
  {
    const double a = faceAreaWorld(mesh, f);
    const Vec2 c = worldFaceCentroid(mesh, f);
    sumX += a * c.x;
    sumY += a * c.y;
    sumA += a;
  }
  return sumA > 0.0 ? Vec2{sumX / sumA, sumY / sumA} : Vec2{0.0, 0.0};
}

struct ChainPoint
{
  double wx = 0.0, wy = 0.0;
  double anglePrevDeg = 0.0, angleIsoDeg = 0.0;
  double cut = 0.0, rim = 0.0; // the accepted profile's cutDepth/rimDelta (diagnostics)
};

struct Chain
{
  int seedPocket = -1;
  std::vector<ChainPoint> points; // ordered polyline, backward-end .. forward-end
};

// Greedy walk in ONE direction (dirSign = +1 forward / -1 backward) from an accepted seed.
// Advances by stepM every iteration regardless of pass/fail (a transect may fail once and resume);
// re-centers on the detected deepening center at each pass; direction updates on a PASS per
// --orient; the iso candidate is sign-aligned to the walk (alignAxial). Stops after kFailStop
// consecutive failures or when the walk exits the hull.
std::vector<ChainPoint> walkChain(const Stage4Mesh &mesh, double seedX, double seedY, double initialDirRad, double H,
                                  double rimTol, double minCut, double stepM, Orient orient, int dirSign)
{
  std::vector<ChainPoint> out;
  double curX = seedX, curY = seedY;
  double curDir = initialDirRad;
  int consecFail = 0;
  while (true)
  {
    curX += dirSign * stepM * std::cos(curDir);
    curY += dirSign * stepM * std::sin(curDir);
    if (!sampleDepth(mesh.tin, mesh.dcel, mesh.quant.toGrid(curX, curY)))
    {
      break;
    }
    const double pd = curDir + M_PI / 2.0;
    const ProfileResult r = evalProfile(mesh.tin, mesh.dcel, mesh.quant, curX, curY, std::cos(pd), std::sin(pd), H);
    if (!passesPredicate(r, rimTol, minCut))
    {
      ++consecFail;
      if (consecFail >= kFailStop)
      {
        break;
      }
      continue;
    }
    consecFail = 0;
    const double detX = curX + r.centerOffSigned * std::cos(pd);
    const double detY = curY + r.centerOffSigned * std::sin(pd);
    const double iso = alignAxial(isoDirAt(mesh, detX, detY, r), curDir);
    out.push_back({detX, detY, curDir * kDegPerRad, iso * kDegPerRad, r.cutDepth, r.rimDelta});
    curX = detX;
    curY = detY;
    if (orient == Orient::Iso)
    {
      curDir = iso;
    }
  }
  return out;
}

// One pocket's full outcome: the seed direction scan + the assembled chain (empty when the scan
// finds no passing profile). ONE function for the printing and the quiet-sweep callers.
struct SeedOutcome
{
  Vec2 seed;
  ScanPick scan;
  double chainDirRad = 0.0;
  Chain chain;
};

SeedOutcome chainForPocket(const Stage4Mesh &mesh, int pocketId, const std::vector<int> &pocket, double H,
                           double rimTol, double minCut, double stepM, Orient orient)
{
  SeedOutcome o;
  o.chain.seedPocket = pocketId;
  o.seed = pocketCentroid(mesh, pocket);
  o.scan = directionScan(mesh, o.seed.x, o.seed.y, H, rimTol, minCut);
  if (!o.scan.pass)
  {
    return o;
  }
  const double pd = o.scan.dirRad;
  o.chainDirRad = pd + M_PI / 2.0;
  const ProfileResult &r = o.scan.prof;
  const double sx = o.seed.x + r.centerOffSigned * std::cos(pd);
  const double sy = o.seed.y + r.centerOffSigned * std::sin(pd);
  const std::vector<ChainPoint> back = walkChain(mesh, sx, sy, o.chainDirRad, H, rimTol, minCut, stepM, orient, -1);
  const std::vector<ChainPoint> fwd = walkChain(mesh, sx, sy, o.chainDirRad, H, rimTol, minCut, stepM, orient, +1);
  o.chain.points.reserve(back.size() + fwd.size() + 1);
  for (auto it = back.rbegin(); it != back.rend(); ++it)
  {
    o.chain.points.push_back(*it);
  }
  const double seedIso = alignAxial(isoDirAt(mesh, sx, sy, r), o.chainDirRad);
  o.chain.points.push_back({sx, sy, o.chainDirRad * kDegPerRad, seedIso * kDegPerRad, r.cutDepth, r.rimDelta});
  for (const ChainPoint &pt : fwd)
  {
    o.chain.points.push_back(pt);
  }
  return o;
}

// Quiet variant for the Block G' sweep (36 reruns) — same chainForPocket, no printing.
std::vector<Chain> runChainsQuiet(const Stage4Mesh &mesh, const std::vector<std::vector<int>> &pockets, double H,
                                  double rimTol, double minCut, double stepM, Orient orient)
{
  std::vector<Chain> chains;
  for (std::size_t i = 0; i < pockets.size(); ++i)
  {
    chains.push_back(chainForPocket(mesh, static_cast<int>(i), pockets[i], H, rimTol, minCut, stepM, orient).chain);
  }
  return chains;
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
    const SeedOutcome o =
        chainForPocket(mesh, static_cast<int>(i), pockets[i], H, args.rimTolM, args.minCutM, args.stepM, args.orient);
    std::printf("C SEED pocket=%zu faces=%zu wx=%.1f wy=%.1f scanPass=%d profDirDeg=%.0f cut=%.2f rim=%.2f "
                "chainDirDeg=%.1f\n",
                i, pockets[i].size(), o.seed.x, o.seed.y, o.scan.pass ? 1 : 0, o.scan.dirRad * kDegPerRad,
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

// ---------------------------------------------------------------------------------------------
// Block G' — the face-set промер, re-pointed at Block C's chains (task §3 Block G'). Oracle-legal
// (this is the acceptance criterion, not recognition) — mirrors #140 Block G exactly, reusing the
// SAME shared face-set sampler (src/validate/face_set.h) for both Set A and Set B.
// ---------------------------------------------------------------------------------------------

std::vector<std::vector<Point>> chainsToPolys(const Stage4Mesh &mesh, const std::vector<Chain> &chains)
{
  std::vector<std::vector<Point>> polys;
  for (const Chain &c : chains)
  {
    if (c.points.size() < 2)
    {
      continue;
    }
    std::vector<Point> poly;
    poly.reserve(c.points.size());
    for (const ChainPoint &pt : c.points)
    {
      poly.push_back(mesh.quant.toGrid(pt.wx, pt.wy));
    }
    polys.push_back(std::move(poly));
  }
  return polys;
}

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
              args.minCutM, args.orient == Orient::Iso ? "iso" : "prev");

  const std::vector<StationRow> stations = collectStations(sc.mesh, p, yEnd, H);
  runBlockP(stations, args);
  const std::vector<Chain> chains = runBlockC(sc.mesh, H, args);
  runBlockGPrime(sc.mesh, p, yEnd, chains, args, H);
  printKillA(chains, p, yEnd);

  return 0;
}
