// CURVATURE-CONFIDENCE GATE — premise measurement (#123 escarpment, 2026-07-18).
//
// ct overshoots the shelf-break knee by +1.7 m in the 29 m unsampled strip (case1_profile v2
// 150 780 920 4 830 --axis y): the cubic invents curvature where no sounding anchors it. Proposed
// gate: where curvature is UNANCHORED, route ct off and fall back (to hss/naive). Before building
// that gate this asks the only question that decides it — does "distance to the nearest sounding"
// actually PREDICT ct's error, and is hss/naive better than ct out there? If ct is NOT worse far
// from soundings, the gate has nothing to key on and must not be built (measure before building).
//
// MEASURED VERDICT (v2, 2026-07-18): the distance-keyed gate is a NET NEGATIVE. The signal is real
// (ct regresses vs naive 14%->17%->35% as sounding distance grows), but (a) no gate variant beats
// plain naive on the field (naive 0.374, ct 0.454, far->naive 0.426, far->mls 0.464 — and mls is the
// WORST method overall, 0.523, despite winning the escarpment knee locally), and (b) the worst ct
// regression (+2.09 m) sits 23 m from a sounding, which distance cannot catch. Two lessons: the field
// mean is the wrong lens (#125 — most of v2 is flat where naive is exact and any cubic can only lose),
// AND the product is a per-inserted-point z (memory geo-chooses-z-not-a-surface), not this dense field.
// Conclusion: no single estimator or simple distance gate wins — naive on flats, ct on ANCHORED
// curvature (pit flank), mls on the unsampled escarpment knee. It is a per-population ROUTING problem
// (Case1Route's domain), and sounding-distance is not a clean router. Kept as the promer that showed it.
//
// v2 has analytic truth everywhere. Walk the truth field, and at each node bucket |err| for
// naive / hss / ct by distance to the nearest cartographic sounding. Reports per bucket, plus the
// single worst ct overshoot and ITS sounding distance (is the known escarpment failure in the
// far-from-anchor bucket?). Deterministic; no plotting. Logic C++.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "geomorph/wall_zdouble.h"
#include "interpolate/sample.h"
#include "validate/lab_scene.h"
#include "validate/point_probe.h"

using namespace leadline;

namespace
{

double truthAt(const TruthField &t, double wx, double wy)
{
  const long i = std::lround((wx - t.worldX(0)) / t.dx());
  const long j = std::lround((wy - t.worldY(0)) / t.dy());
  const int ci = static_cast<int>(std::max<long>(0, std::min<long>(i, t.nx() - 1)));
  const int cj = static_cast<int>(std::max<long>(0, std::min<long>(j, t.ny() - 1)));
  return t.at(ci, cj);
}

// World distance (metres) from world point to the nearest cartographic sounding. O(n) per query.
double distToSounding(const SparseChart &chart, const Quantizer &q, double wx, double wy)
{
  double best = -1.0;
  for (const Sounding &s : chart.soundings)
  {
    if (s.role != SoundingRole::Cartographic)
    {
      continue;
    }
    const double dx = q.toWorldX(s.pos.x) - wx;
    const double dy = q.toWorldY(s.pos.y) - wy;
    const double d = std::sqrt(dx * dx + dy * dy);
    best = best < 0.0 || d < best ? d : best;
  }
  return best;
}

struct Bucket
{
  int n = 0;
  double sumN = 0.0;      // |naive - truth|
  double sumH = 0.0;      // |hss - truth|
  double sumC = 0.0;      // |ct - truth|
  double sumM = 0.0;      // |mls - truth|
  int ctRegrVsNaive = 0;  // |ct-truth| exceeds |naive-truth| by > kMargin — the gate's target zone
  int ctBeatsNaive = 0;   // |ct-truth| beats |naive-truth| by > kMargin — where the gate must NOT fire
};

constexpr double kMargin = 0.25;

// Fall back to naive in the two far buckets, keep ct near soundings — the gate under test.
bool farBucket(int b) { return b >= 2; }

void printRow(const char *label, const Bucket &b)
{
  if (b.n == 0)
  {
    std::printf("%-14s n=    0 | (none)\n", label);
    return;
  }
  const double inv = 1.0 / b.n;
  std::printf("%-14s n=%6d | naive %.3f hss %.3f mls %.3f ct %.3f | ct REGR vs naive (>+%.2f): %d (%.0f%%) "
              "ct beats naive: %d (%.0f%%)\n",
              label, b.n, b.sumN * inv, b.sumH * inv, b.sumM * inv, b.sumC * inv, kMargin, b.ctRegrVsNaive,
              100.0 * b.ctRegrVsNaive / b.n, b.ctBeatsNaive, 100.0 * b.ctBeatsNaive / b.n);
}

double methodAt(Stage4Mesh &mesh, const WallField &wf, SurfaceMethod m, int f, Point q)
{
  mesh.af.params.method = m;
  return geomorphDepthAt(mesh, wf, f, q);
}

} // namespace

int main(int argc, char **argv)
{
  const std::string scene = argc > 1 ? argv[1] : "v2";
  const int stride = argc > 2 ? std::atoi(argv[2]) : 3;

  LabScene sc = buildLabScene(scene); // non-const: ctAt toggles af.params.method
  const WallField wf = buildWallField(sc.mesh.dcel, sc.mesh.tin);
  const LevelLines ll = buildLevelLines(sc.mesh.chart);
  const ProbeEnv env{sc.mesh, wf, ll, sc.truth};

  const std::array<double, 3> edges{60.0, 150.0, 400.0}; // metres to nearest sounding
  std::array<Bucket, 4> byDist{};
  double worstRegr = 0.0; // worst (|ct-truth| - |naive-truth|): the gate's real target, NOT |ct-truth|
  double worstX = 0.0;
  double worstY = 0.0;
  double worstDist = 0.0;
  int hint = 0;
  for (int j = 0; j < sc.truth.ny(); j += stride)
  {
    for (int i = 0; i < sc.truth.nx(); i += stride)
    {
      const double wx = sc.truth.worldX(i);
      const double wy = sc.truth.worldY(j);
      const Point q = sc.mesh.quant.toGrid(wx, wy);
      const int f = locateFace(sc.mesh.dcel, q, hint);
      if (f < 0)
      {
        continue;
      }
      hint = f;
      const double truth = truthAt(sc.truth, wx, wy);
      const double eN = std::fabs(baryDepth(sc.mesh.tin, f, q) - truth);
      const double eH = std::fabs(zByRule(env, ZRule::Hss, f, q) - truth);
      const double mls = methodAt(sc.mesh, wf, SurfaceMethod::MlsC0, f, q);
      const double ct = methodAt(sc.mesh, wf, SurfaceMethod::CloughTocher, f, q);
      const double eM = std::fabs(mls - truth);
      const double eC = std::fabs(ct - truth);
      const double d = distToSounding(sc.mesh.chart, sc.mesh.quant, wx, wy);
      if (d < 0.0)
      {
        continue;
      }
      std::size_t b = 0;
      while (b < edges.size() && d > edges[b])
      {
        ++b;
      }
      Bucket &bk = byDist[b];
      ++bk.n;
      bk.sumN += eN;
      bk.sumH += eH;
      bk.sumC += eC;
      bk.sumM += eM;
      bk.ctRegrVsNaive += eC > eN + kMargin ? 1 : 0;
      bk.ctBeatsNaive += eN > eC + kMargin ? 1 : 0;
      if (eC - eN > worstRegr) // worst REGRESSION of ct vs naive (not |ct-truth|): the gate's target
      {
        worstRegr = eC - eN;
        worstX = wx;
        worstY = wy;
        worstDist = d;
      }
    }
  }

  std::printf("=== curvature-gate premise: scene=%s stride=%d — |err| m by distance to nearest sounding ===\n",
              scene.c_str(), stride);
  printRow("d<=60m", byDist[0]);
  printRow("60-150m", byDist[1]);
  printRow("150-400m", byDist[2]);
  printRow("d>400m", byDist[3]);
  // Whole-field means: ct as-is vs the gated surface (far->naive), to see if the gate is a net win.
  double sN = 0.0, sC = 0.0, sM = 0.0, sGN = 0.0, sGM = 0.0;
  int nAll = 0;
  for (std::size_t b = 0; b < byDist.size(); ++b)
  {
    nAll += byDist[b].n;
    sN += byDist[b].sumN; sC += byDist[b].sumC; sM += byDist[b].sumM;
    sGN += farBucket(static_cast<int>(b)) ? byDist[b].sumN : byDist[b].sumC; // far->naive
    sGM += farBucket(static_cast<int>(b)) ? byDist[b].sumM : byDist[b].sumC; // far->mls
  }
  if (nAll > 0)
  {
    std::printf("FIELD mean|err|: naive %.3f  mls %.3f  ct %.3f | GATED far->naive %.3f  far->mls %.3f\n",
                sN / nAll, sM / nAll, sC / nAll, sGN / nAll, sGM / nAll);
    std::printf("(BUT field mean is dominated by easy flats — #125: judge worst-naive cells, not the mean)\n");
  }
  std::printf("worst ct REGRESSION vs naive (|ct-t|-|naive-t|): +%.2f m @ world(%.0f,%.0f), %.0f m from sounding\n",
              worstRegr, worstX, worstY, worstDist);
  std::printf("(gate has signal iff ct's regression-vs-naive share GROWS with sounding distance)\n");
  return 0;
}
