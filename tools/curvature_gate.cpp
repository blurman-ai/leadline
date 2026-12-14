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
// RE-MEASURED ON THE RIGHT POPULATION (2026-07-18) — the verdict above was reached partly on the field
// mean, the lens this very header calls wrong, so it was re-read two more ways:
//   worst-naive top 1%   : mls 2.040 beats naive 2.667 and ct 2.909 — an apparent REVERSAL, and
//   curviest top 1%      : naive 1.559 beats ct 1.600 and mls 2.121 — the reversal evaporates.
// The first ranking selects nodes BY naive's own error, so naive is picked exactly where it was
// unlucky and every rival gains by regression to the mean; ranking by truth curvature cannot bias any
// estimator and shows no method beating naive. The net-negative verdict therefore SURVIVES the
// corrected lens. Second, independent kill of the gate: on the worst populations the gated columns are
// identical to plain ct, because those nodes all sit within 150 m of a sounding — the distance gate
// never fires where help is needed. Lesson kept: when a population-restricted ranking reverses a
// result, re-rank by something the estimators cannot influence before believing it.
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
#include "stage4_sampler.h"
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

// One sampled node, kept so the verdict can be re-read on the population that matters rather than on
// the field mean. #125 population rule: most of v2 is flat, where naive is exact and any cubic can
// only lose, so a field mean answers a question nobody asked. The population the estimator exists for
// is the nodes where naive is WORST — that is where a better method has to earn its keep.
struct Sample
{
  double eN = 0.0;
  double eH = 0.0;
  double eM = 0.0;
  double eC = 0.0;
  double d = 0.0;
  double curv = 0.0; // |discrete Laplacian of TRUTH| — see below
};

// Terrain difficulty read from the truth field alone, independent of any estimator. Needed because
// ranking nodes by naive's own error and then comparing methods there is a selection trap: naive is
// picked precisely where it was unlucky, so every rival looks better by regression to the mean. A
// method-agnostic ranking cannot bias any method, so a win that survives BOTH rankings is real.
double truthCurvature(const TruthField &t, int i, int j, int stride)
{
  const int i0 = std::max(0, i - stride);
  const int i1 = std::min(t.nx() - 1, i + stride);
  const int j0 = std::max(0, j - stride);
  const int j1 = std::min(t.ny() - 1, j + stride);
  return std::fabs(t.at(i1, j) + t.at(i0, j) + t.at(i, j1) + t.at(i, j0) - 4.0 * t.at(i, j));
}

// Method means and gate variants over an already-selected population.
void printPopulation(const char *label, const std::vector<Sample> &v, std::size_t upto)
{
  if (upto == 0)
  {
    return;
  }
  double sN = 0.0, sH = 0.0, sM = 0.0, sC = 0.0, sGN = 0.0, sGM = 0.0;
  for (std::size_t i = 0; i < upto; ++i)
  {
    const Sample &s = v[i];
    sN += s.eN;
    sH += s.eH;
    sM += s.eM;
    sC += s.eC;
    sGN += s.d > 150.0 ? s.eN : s.eC;
    sGM += s.d > 150.0 ? s.eM : s.eC;
  }
  const double inv = 1.0 / upto;
  std::printf("%-22s n=%6zu | naive %.3f  hss %.3f  mls %.3f  ct %.3f | GATED far->naive %.3f  far->mls %.3f\n", label,
              upto, sN * inv, sH * inv, sM * inv, sC * inv, sGN * inv, sGM * inv);
}

struct Bucket
{
  int n = 0;
  double sumN = 0.0;     // |naive - truth|
  double sumH = 0.0;     // |hss - truth|
  double sumC = 0.0;     // |ct - truth|
  double sumM = 0.0;     // |mls - truth|
  int ctRegrVsNaive = 0; // |ct-truth| exceeds |naive-truth| by > kMargin — the gate's target zone
  int ctBeatsNaive = 0;  // |ct-truth| beats |naive-truth| by > kMargin — where the gate must NOT fire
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
  std::vector<Sample> samples;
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
      samples.push_back(Sample{eN, eH, eM, eC, d, truthCurvature(sc.truth, i, j, stride)});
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
    sN += byDist[b].sumN;
    sC += byDist[b].sumC;
    sM += byDist[b].sumM;
    sGN += farBucket(static_cast<int>(b)) ? byDist[b].sumN : byDist[b].sumC; // far->naive
    sGM += farBucket(static_cast<int>(b)) ? byDist[b].sumM : byDist[b].sumC; // far->mls
  }
  if (nAll > 0)
  {
    std::printf("FIELD mean|err|: naive %.3f  mls %.3f  ct %.3f | GATED far->naive %.3f  far->mls %.3f\n", sN / nAll,
                sM / nAll, sC / nAll, sGN / nAll, sGM / nAll);
    std::printf("(BUT field mean is dominated by easy flats — #125: judge worst-naive cells, not the mean)\n");
  }
  std::printf("worst ct REGRESSION vs naive (|ct-t|-|naive-t|): +%.2f m @ world(%.0f,%.0f), %.0f m from sounding\n",
              worstRegr, worstX, worstY, worstDist);
  std::printf("(gate has signal iff ct's regression-vs-naive share GROWS with sounding distance)\n");

  // The same verdict re-read on the population the estimator exists for (#125), not on the field mean.
  // Rank by naive's own error: the hardest nodes first. If no method beats naive even HERE, the field
  // mean was never the reason the gate lost.
  std::sort(samples.begin(), samples.end(), [](const Sample &a, const Sample &b) { return a.eN > b.eN; });
  std::printf("\n=== same field, re-read on the WORST-NAIVE population (#125 population rule) ===\n");
  printPopulation("worst-naive top 1%", samples, samples.size() / 100);
  printPopulation("worst-naive top 5%", samples, samples.size() / 20);
  printPopulation("worst-naive top 10%", samples, samples.size() / 10);
  printPopulation("worst-naive top 25%", samples, samples.size() / 4);
  printPopulation("whole field", samples, samples.size());

  // Same populations, ranked by a measure no estimator can bias (see truthCurvature).
  std::sort(samples.begin(), samples.end(), [](const Sample &a, const Sample &b) { return a.curv > b.curv; });
  std::printf("\n=== ranked by TRUTH CURVATURE instead (estimator-agnostic — the selection-bias control) ===\n");
  printPopulation("curviest top 1%", samples, samples.size() / 100);
  printPopulation("curviest top 5%", samples, samples.size() / 20);
  printPopulation("curviest top 10%", samples, samples.size() / 10);
  printPopulation("curviest top 25%", samples, samples.size() / 4);
  return 0;
}
