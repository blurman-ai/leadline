// PROFILE SHAPE (#127 step 1-2): is the between-contour profile LEARNABLE and self-similar?
// HSS assumes the profile is distance-linear (z = l1 + t*(l2-l1)); this tool OBSERVES it where the
// chart anchors it. Every in-strip cartographic sounding is reduced to the two numbers the profile
// is made of: t = d1/(d1+d2) (HSS's own cross-contour fraction, hormann_profile.h) and
// znorm = (depth-l1)/(l2-l1). Per ladder strip it dumps the (t, znorm) cloud and, per t-bin, the
// SPREAD of znorm (the learnability signal — read against kShotgunSd) and the signed DEPARTURE from
// the linear diagonal (step 2: convex slope => znorm > t). --cv scores a learned g(t) against HSS's
// linear diagonal on held-out soundings, per strip, in metres. Learns from cartographic soundings
// ONLY (no truth is read — no CV leakage); needs no mesh, so it runs on charts whose CDT refuses.
//
// MEASURED VERDICT (2026-07-17, backlog #127): the shape is NOT learnable and NOT transferable — the
// cloud is a near-shotgun, and the systematic departure from the diagonal that this tool first showed
// is a CENSORING ARTIFACT of assigning a sounding's strip by its own depth (see geoStrip / reportCv).
// The tool is kept as the промер that showed it, and as the pattern for the trap: score a learned
// prior under an assignment that does not consult the quantity the query will not have.
//
// stdout = columns (S cloud rows, B bin rows); stderr = the human readout. Deterministic.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "chart_reader.h"
#include "geomorph/contour_correspondence.h"
#include "interpolate/hormann_profile.h"
#include "validate/lab_scene.h"

using namespace leadline;

namespace
{

// One in-strip sounding, reduced to the profile's own two coordinates.
struct Obs
{
  double t = 0.0;        // cross-contour fraction d1/(d1+d2): 0 at the shallow rung, 1 at the deep one
  double znorm = 0.0;    // (depth-l1)/(l2-l1), in [0,1] by construction (the strip brackets the depth)
  double straddle = 0.0; // see straddleDeg: is this sounding geometrically BETWEEN its two rungs?
  double l1 = 0.0;
  double l2 = 0.0;
};

struct Strip
{
  double l1 = 0.0;
  double l2 = 0.0;
  std::vector<Obs> obs;
};

struct BinStat
{
  int n = 0;
  double meanT = 0.0;
  double meanZ = 0.0;
  double sd = 0.0;
  double lo = 0.0;
  double hi = 0.0;
};

// sd of znorm for a SHOTGUN (uniform on [0,1]) — the reference the spread is read against: a bin
// whose sd approaches this carries no transferable shape, and the self-similar premise fails there.
constexpr double kShotgunSd = 0.2887;

// Straddle angle above which a sounding counts as genuinely BETWEEN its two bounding rungs. 120 deg
// is deliberately generous — the question is "are the rungs on opposite sides at all", not "is the
// crossing clean".
constexpr double kStraddleMinDeg = 120.0;

// Angle at p between the directions to the nearest point of the shallow rung and of the deep rung.
// The premise-check behind t: HSS's d1/d2 are distances to the NEAREST line at each level, which on
// a real harbour chart may be unrelated branches (another shoal's isobath) rather than the two
// contours actually bounding p's strip. A sounding genuinely BETWEEN its rungs has them on opposite
// sides (~180 deg); a small angle means both nearest rungs lie the same way, p is not in the strip
// its depth names, and its t is meaningless. Returns -1 where a rung has no lines to measure to.
double straddleDeg(const LevelLines &ll, const std::array<double, 2> &p, double l1, double l2)
{
  std::array<double, 2> q1{};
  std::array<double, 2> q2{};
  int i1 = -1;
  int i2 = -1;
  for (std::size_t i = 0; i < ll.levels.size(); ++i)
  {
    i1 = ll.levels[i] == l1 ? static_cast<int>(i) : i1;
    i2 = ll.levels[i] == l2 ? static_cast<int>(i) : i2;
  }
  if (i1 < 0 || i2 < 0 || !nearestPointOnLines(ll.byLevel[static_cast<std::size_t>(i1)], p, q1) ||
      !nearestPointOnLines(ll.byLevel[static_cast<std::size_t>(i2)], p, q2))
  {
    return -1.0;
  }
  const double ux = q1[0] - p[0];
  const double uy = q1[1] - p[1];
  const double vx = q2[0] - p[0];
  const double vy = q2[1] - p[1];
  return std::atan2(std::fabs(ux * vy - uy * vx), ux * vx + uy * vy) * 180.0 / 3.14159265358979323846;
}

// Strip assignment INDEPENDENT of the sounding's own depth: the consecutive rung pair whose nearest
// branches straddle p best. Why this exists — the censoring check (#127): picking the strip by the
// sounding's depth (hormannAtDepth(.., s.depth), the mechanism as specified) forces znorm into [0,1]
// by construction, so near the shallow rung only soundings DEEPER than l1 survive and near the deep
// rung only shallower ones — a one-sided truncation at each end that manufactures a flatter-than-
// linear mean curve out of nothing. Assigned geometrically, znorm is free to fall outside [0,1] and
// that artifact cannot form. Returns false if no pair straddles p.
bool geoStrip(const LevelLines &ll, const std::array<double, 2> &p, double &l1, double &l2)
{
  double best = kStraddleMinDeg;
  bool found = false;
  for (std::size_t i = 0; i + 1 < ll.levels.size(); ++i)
  {
    const double a = straddleDeg(ll, p, ll.levels[i], ll.levels[i + 1]);
    if (a > best)
    {
      best = a;
      l1 = ll.levels[i];
      l2 = ll.levels[i + 1];
      found = true;
    }
  }
  return found;
}

// Mean and variance of N(mu, sigma) truncated to [0,1] — the doubly-truncated normal moments
// (Johnson & Kotz, Continuous Univariate Distributions I, ch.13; standard published formulas).
// This is the censoring written down exactly: a sounding lands in the strip that brackets its depth,
// so WITHIN a strip the population is exactly {znorm in [0,1]} — a two-sided truncation, nothing else.
void truncMoments(double mu, double sigma, double &mean, double &var)
{
  const double kSqrt2Pi = 2.50662827463100050242;
  const double a = -mu / sigma;
  const double b = (1.0 - mu) / sigma;
  const double pa = std::exp(-0.5 * a * a) / kSqrt2Pi;
  const double pb = std::exp(-0.5 * b * b) / kSqrt2Pi;
  const double z = 0.5 * (std::erfc(-b / std::sqrt(2.0)) - std::erfc(-a / std::sqrt(2.0)));
  if (z < 1e-12)
  {
    mean = std::min(1.0, std::max(0.0, mu));
    var = 0.0;
    return;
  }
  const double r = (pa - pb) / z;
  mean = mu + sigma * r;
  var = sigma * sigma * (1.0 + (a * pa - b * pb) / z - r * r);
}

// Pooled sd the truncation model predicts for these t under a LINEAR truth with noise sigma.
double modelSd(const std::vector<Obs> &obs, double sigma)
{
  double sum = 0.0;
  for (const Obs &o : obs)
  {
    double m = 0.0;
    double v = 0.0;
    truncMoments(o.t, sigma, m, v);
    sum += v;
  }
  return obs.empty() ? 0.0 : std::sqrt(sum / obs.size());
}

// The pre-truncation noise sigma that reproduces the OBSERVED spread. Needed because the observed sd
// is itself shrunk by the truncation, so it cannot be used as sigma directly. Monotone in sigma =>
// bisection is exact to tolerance and deterministic.
double calibrateSigma(const std::vector<Obs> &obs, double sdObs)
{
  double lo = 1e-4;
  double hi = 50.0;
  for (int it = 0; it < 200; ++it)
  {
    const double mid = 0.5 * (lo + hi);
    (modelSd(obs, mid) < sdObs ? lo : hi) = mid;
  }
  return 0.5 * (lo + hi);
}

Strip &stripFor(std::vector<Strip> &strips, double l1, double l2)
{
  for (Strip &s : strips)
  {
    if (s.l1 == l1 && s.l2 == l2)
    {
      return s;
    }
  }
  strips.push_back(Strip{l1, l2, {}});
  return strips.back();
}

SparseChart loadChart(const std::string &name)
{
  if (name == "v1" || name == "v2")
  {
    return buildLabScene(name).mesh.chart;
  }
  return readChart(name);
}

BinStat binStats(const std::vector<Obs> &obs, double t0, double t1)
{
  BinStat b;
  double sumZ = 0.0;
  double sumT = 0.0;
  for (const Obs &o : obs)
  {
    if (o.t < t0 || o.t >= t1)
    {
      continue;
    }
    b.lo = b.n == 0 ? o.znorm : std::min(b.lo, o.znorm);
    b.hi = b.n == 0 ? o.znorm : std::max(b.hi, o.znorm);
    sumZ += o.znorm;
    sumT += o.t;
    ++b.n;
  }
  if (b.n == 0)
  {
    return b;
  }
  b.meanZ = sumZ / b.n;
  b.meanT = sumT / b.n;
  double ss = 0.0;
  for (const Obs &o : obs)
  {
    if (o.t >= t0 && o.t < t1)
    {
      ss += (o.znorm - b.meanZ) * (o.znorm - b.meanZ);
    }
  }
  b.sd = std::sqrt(ss / b.n);
  return b;
}

// Collect (t, znorm) per ladder strip from the chart's own cartographic soundings. geo=false picks
// the strip by the sounding's own depth (the mechanism as specified); geo=true picks it
// geometrically (see geoStrip) — the same clouds with the depth-censoring removed.
std::vector<Strip> collect(const SparseChart &chart, const LevelLines &ll, bool geo, int &refused, int foldK = 0,
                           std::vector<Obs> *heldOut = nullptr)
{
  std::vector<Strip> strips;
  int idx = -1;
  for (const Sounding &s : chart.soundings)
  {
    if (s.role != SoundingRole::Cartographic)
    {
      continue;
    }
    ++idx;
    const bool held = foldK > 0 && idx % foldK == 0;
    if (held && heldOut == nullptr)
    {
      continue;
    }
    const std::array<double, 2> p{static_cast<double>(s.pos.x), static_cast<double>(s.pos.y)};
    double l1 = 0.0;
    double l2 = 0.0;
    if (geo && !geoStrip(ll, p, l1, l2))
    {
      ++refused;
      continue;
    }
    const HormannSample hs = geo ? hormannAt(ll, p, l1, l2) : hormannAtDepth(ll, p, s.depth);
    if (!hs.ok || hs.d1 + hs.d2 <= 0.0 || hs.l2 <= hs.l1)
    {
      ++refused;
      continue;
    }
    Obs o;
    o.t = hs.d1 / (hs.d1 + hs.d2);
    o.znorm = (s.depth - hs.l1) / (hs.l2 - hs.l1);
    o.straddle = straddleDeg(ll, p, hs.l1, hs.l2);
    o.l1 = hs.l1;
    o.l2 = hs.l2;
    if (held)
    {
      heldOut->push_back(o);
      continue;
    }
    stripFor(strips, hs.l1, hs.l2).obs.push_back(o);
  }
  return strips;
}

// One bin table over the given observations. tag names the subset ("all" / "straddling").
void reportBins(const std::vector<Obs> &obs, const Strip &s, int bins, const char *tag)
{
  std::fprintf(stderr, "  -- %s (n=%zu)\n", tag, obs.size());
  for (int i = 0; i < bins; ++i)
  {
    const double t0 = static_cast<double>(i) / bins;
    const double t1 = i + 1 == bins ? 1.0001 : static_cast<double>(i + 1) / bins;
    const BinStat b = binStats(obs, t0, t1);
    std::printf("B %s %.1f %.1f %.3f %d %.4f %.4f %.4f %.4f\n", tag, s.l1, s.l2, 0.5 * (t0 + t1), b.n, b.meanZ, b.sd,
                b.lo, b.hi);
    if (b.n == 0)
    {
      std::fprintf(stderr, "     t=[%.2f,%.2f) n=     0 | (empty)\n", t0, std::min(t1, 1.0));
      continue;
    }
    std::fprintf(stderr, "     t=[%.2f,%.2f) n=%6d | znorm mean %.3f sd %.3f (shotgun %.3f) [%.3f..%.3f] | dev %+.3f\n",
                 t0, std::min(t1, 1.0), b.n, b.meanZ, b.sd, kShotgunSd, b.lo, b.hi, b.meanZ - b.meanT);
  }
}

// DECOMPOSITION (#127 follow-up, 2026-07-18): how much of the measured departure-from-diagonal is
// the censoring artifact alone, and how much is left over? Null hypothesis: the profile IS
// distance-linear (E[znorm | t] = t) and every observed dev comes from truncating a spread of noise
// to [0,1]. Calibrate that null's one free parameter (sigma) to the strip's OWN observed spread, then
// read the dev it predicts per bin. residual = measured - predicted is what the null cannot explain,
// and is the only part that could be real seabed shape. Closes the gap left in #127: the earlier
// simulation reproduced the sign and rough size of dev but was never subtracted off.
// Running sums over the bins, so the two summary slopes are one least-squares each.
struct ResidAcc
{
  double n = 0.0;
  double sumR = 0.0;
  double sumT = 0.0;
  double sumTT = 0.0;
  double sumTR = 0.0;
  double sumZ = 0.0;
  double sumTZ = 0.0;
};

void accumulate(ResidAcc &a, const BinStat &b, double r)
{
  a.n += 1.0;
  a.sumR += r;
  a.sumT += b.meanT;
  a.sumTT += b.meanT * b.meanT;
  a.sumTR += b.meanT * r;
  a.sumZ += b.meanZ;
  a.sumTZ += b.meanT * b.meanZ;
}

double sdOf(const std::vector<Obs> &obs)
{
  double sum = 0.0;
  for (const Obs &o : obs)
  {
    sum += o.znorm;
  }
  const double mean = sum / obs.size();
  double ss = 0.0;
  for (const Obs &o : obs)
  {
    ss += (o.znorm - mean) * (o.znorm - mean);
  }
  return std::sqrt(ss / obs.size());
}

// Mean dev the truncation null predicts across the bin's own t values.
double predictedDev(const std::vector<Obs> &obs, double sigma, double t0, double t1)
{
  double pred = 0.0;
  int n = 0;
  for (const Obs &o : obs)
  {
    if (o.t < t0 || o.t >= t1)
    {
      continue;
    }
    double m = 0.0;
    double v = 0.0;
    truncMoments(o.t, sigma, m, v);
    pred += m - o.t;
    ++n;
  }
  return n > 0 ? pred / n : 0.0;
}

// sigma runs away exactly when the observed spread reaches the uniform limit: as sigma -> inf the
// truncated normal tends to uniform on [0,1], whose sd is kShotgunSd. Saturation is therefore not a
// solver failure but the finding itself — the cloud is at the shotgun limit and the linear-truth
// model degenerates to "znorm is uniform regardless of t", which predicts dev = 0.5 - t. That limit
// is a STRICT upper bound on the artifact: |dev| is monotone in sigma and tends exactly to 0.5 - t
// (verified numerically 2026-07-18), so a measured dev smaller than it is fully explicable.
void printSigma(double sigma, double sdObs)
{
  if (sigma > 49.0)
  {
    std::fprintf(stderr,
                 "  -- decompose: sigma SATURATED (obs sd %.3f >= shotgun %.3f) — cloud is at the\n"
                 "     uniform limit; truncation model degenerates to dev = 0.5 - t (an UPPER bound\n"
                 "     on the artifact, so a negative-sloping residual means dev is fully explained)\n",
                 sdObs, kShotgunSd);
    return;
  }
  std::fprintf(stderr, "  -- decompose: calibrated pre-truncation sigma %.3f (obs sd %.3f)\n", sigma, sdObs);
}

// The whole point of the decomposition, in two numbers. OFFSET (mean residual) is not a profile shape:
// a constant znorm bias says only that this strip's soundings sit deeper than its midpoint on average
// — a fact about where cartographers place soundings, transferable to nothing. SLOPE is the only part
// that would be a transferable shape, since a shape claim is exactly "znorm bends with t". And the
// number that decides the hypothesis with no model at all: the slope of the observed mean curve
// itself. HSS's linear diagonal IS slope 1; a slope near 1 says the chart's own soundings agree with
// HSS on the mean, and the departure this tool first reported was the truncation, not the seabed.
void printResidual(const ResidAcc &a)
{
  const double den = a.n * a.sumTT - a.sumT * a.sumT;
  if (a.n < 2.0 || std::fabs(den) < 1e-12)
  {
    return;
  }
  std::fprintf(stderr,
               "  -- residual after truncation: offset %+.3f (no shape) | SLOPE vs t %+.3f "
               "(the only transferable-shape term)\n"
               "  -- observed mean-curve slope d(meanZ)/dt = %.3f (HSS linear diagonal = 1.000)\n",
               a.sumR / a.n, (a.n * a.sumTR - a.sumT * a.sumR) / den, (a.n * a.sumTZ - a.sumT * a.sumZ) / den);
}

void reportDecompose(const Strip &s, int bins)
{
  const double sdObs = sdOf(s.obs);
  const double sigma = calibrateSigma(s.obs, sdObs);
  printSigma(sigma, sdObs);
  ResidAcc a;
  for (int i = 0; i < bins; ++i)
  {
    const double t0 = static_cast<double>(i) / bins;
    const double t1 = i + 1 == bins ? 1.0001 : static_cast<double>(i + 1) / bins;
    const BinStat b = binStats(s.obs, t0, t1);
    if (b.n == 0)
    {
      continue;
    }
    const double devMeas = b.meanZ - b.meanT;
    const double devPred = predictedDev(s.obs, sigma, t0, t1);
    const double r = devMeas - devPred;
    std::printf("D %.1f %.1f %.3f %d %.4f %.4f %.4f\n", s.l1, s.l2, 0.5 * (t0 + t1), b.n, devMeas, devPred, r);
    std::fprintf(stderr, "     t=[%.2f,%.2f) n=%6d | dev measured %+.3f | truncation predicts %+.3f | RESIDUAL %+.3f\n",
                 t0, std::min(t1, 1.0), b.n, devMeas, devPred, r);
    accumulate(a, b, r);
  }
  printResidual(a);
}

// THE learnability headline (#127 step 1). A transferable shape is worth having only if knowing t
// tells you znorm. Compare the scatter of znorm around the best-possible function of t (the binned
// mean curve — the g(t) a fit could ever reach) against its scatter around a constant: `explains` is
// the fraction of znorm variance that t accounts for. ~0 => t carries no shape and no g(t), however
// fitted, can beat a constant; the residual is irreducible from cross-contour position alone. Both
// residuals are also printed in METRES (x the strip span) — the units the headline RMSE is in.
void reportLearnability(const Strip &s, int bins)
{
  if (s.obs.size() < 2)
  {
    std::fprintf(stderr, "  -- learnability: n too small\n");
    return;
  }
  double sum = 0.0;
  for (const Obs &o : s.obs)
  {
    sum += o.znorm;
  }
  const double mean = sum / s.obs.size();
  double ssTotal = 0.0;
  double ssResid = 0.0;
  for (const Obs &o : s.obs)
  {
    const int i = std::min(bins - 1, static_cast<int>(o.t * bins));
    const BinStat b =
        binStats(s.obs, static_cast<double>(i) / bins, i + 1 == bins ? 1.0001 : static_cast<double>(i + 1) / bins);
    ssTotal += (o.znorm - mean) * (o.znorm - mean);
    ssResid += (o.znorm - b.meanZ) * (o.znorm - b.meanZ);
  }
  const double explains = ssTotal > 0.0 ? 1.0 - ssResid / ssTotal : 0.0;
  const double span = s.l2 - s.l1;
  std::fprintf(
      stderr,
      "  -- learnability: t explains %.1f%% of znorm variance | resid sd %.3f (%.2f m) vs const %.3f (%.2f m)\n",
      100.0 * explains, std::sqrt(ssResid / s.obs.size()), std::sqrt(ssResid / s.obs.size()) * span,
      std::sqrt(ssTotal / s.obs.size()), std::sqrt(ssTotal / s.obs.size()) * span);
}

void reportStrip(Strip &s, int bins, bool decompose)
{
  std::sort(s.obs.begin(), s.obs.end(), [](const Obs &a, const Obs &b) { return a.t < b.t; });
  std::vector<Obs> straddling;
  for (const Obs &o : s.obs)
  {
    std::printf("S %.1f %.1f %.4f %.4f %.1f\n", s.l1, s.l2, o.t, o.znorm, o.straddle);
    if (o.straddle >= kStraddleMinDeg)
    {
      straddling.push_back(o);
    }
  }
  const double frac = s.obs.empty() ? 0.0 : 100.0 * straddling.size() / s.obs.size();
  int outside = 0;
  for (const Obs &o : s.obs)
  {
    outside += (o.znorm < 0.0 || o.znorm > 1.0) ? 1 : 0;
  }
  std::fprintf(stderr, "strip [%.1f,%.1f] n=%zu | straddling (>=%.0f deg) %zu (%.0f%%) | znorm outside [0,1]: %d\n",
               s.l1, s.l2, s.obs.size(), kStraddleMinDeg, straddling.size(), frac, outside);
  reportLearnability(s, bins);
  reportBins(s.obs, s, bins, "all");
  reportBins(straddling, s, bins, "straddling");
  if (decompose && s.obs.size() >= 2)
  {
    reportDecompose(s, bins);
  }
}

// g(t) as the binned mean curve of the training cloud, read piecewise-linearly between bin centres
// (public, uncited-method-free: a binned conditional mean). Empty bins fall back to the diagonal.
double gEval(const Strip &s, int bins, double t)
{
  const int i = std::min(bins - 1, std::max(0, static_cast<int>(t * bins)));
  const BinStat b =
      binStats(s.obs, static_cast<double>(i) / bins, i + 1 == bins ? 1.0001 : static_cast<double>(i + 1) / bins);
  return b.n > 0 ? b.meanZ : t;
}

// THE decisive промер (#127 step 3), and the trap it exposes. Learn g on the training soundings,
// predict the held-out ones, score |error| in METRES against HSS's linear diagonal. Run it under
// BOTH strip assignments, because the comparison is only honest under one of them:
//   own-depth : train AND test are censored the same way, so g — being the censored cloud's own
//               conditional mean — necessarily wins. This is what a CV built on the mechanism as
//               specified would report, and it measures the artifact, not the seabed.
//   geometry  : the strip is fixed without consulting the depth, which is the only thing production
//               can do at a bare query (it has no depth there). g, learned censored, misfires.
void reportCv(const SparseChart &chart, const LevelLines &ll, bool geo, int bins, int foldK)
{
  int refused = 0;
  std::vector<Obs> heldOut;
  const std::vector<Strip> train = collect(chart, ll, geo, refused, foldK, &heldOut);
  // Per STRIP, never pooled: strip spans run from 5 m to 800 m here, so a pooled mean is just the
  // deep offshore strips talking (memory: worst-case-not-average).
  std::fprintf(stderr, "-- strip-by-%s\n", geo ? "GEOMETRY" : "own-depth");
  for (const Strip &s : train)
  {
    double sumLin = 0.0;
    double sumG = 0.0;
    int n = 0;
    int worseG = 0;
    for (const Obs &o : heldOut)
    {
      if (o.l1 != s.l1 || o.l2 != s.l2 || s.obs.empty())
      {
        continue;
      }
      const double span = o.l2 - o.l1;
      const double eLin = std::fabs(o.t - o.znorm) * span;
      const double eG = std::fabs(gEval(s, bins, o.t) - o.znorm) * span;
      sumLin += eLin;
      sumG += eG;
      worseG += eG > eLin ? 1 : 0;
      ++n;
    }
    if (n < 5)
    {
      continue;
    }
    std::fprintf(stderr,
                 "   [%6.1f,%6.1f] n=%4d | HSS-linear %7.3f m | learned g(t) %7.3f m | %+6.1f%% | g worse on %d%%\n",
                 s.l1, s.l2, n, sumLin / n, sumG / n, 100.0 * (sumG - sumLin) / sumLin, 100 * worseG / n);
  }
}

} // namespace

int main(int argc, char **argv)
{
  if (argc < 2)
  {
    std::fprintf(stderr,
                 "usage: %s <v1|v2|chart-path> [bins=5] [--geo] [--cv] [--decompose]\n"
                 "  --geo: assign each sounding's strip GEOMETRICALLY, not by its own depth\n"
                 "         (removes the [0,1] censoring the depth-assignment builds in)\n"
                 "  --decompose: split the measured departure-from-diagonal into the part a pure\n"
                 "         truncation-to-[0,1] of a LINEAR truth predicts, and the residual\n",
                 argv[0]);
    return 2;
  }
  const int bins = (argc > 2 && argv[2][0] != '-') ? std::atoi(argv[2]) : 5;
  if (bins < 1)
  {
    std::fprintf(stderr, "bins must be >= 1\n");
    return 2;
  }
  bool geo = false;
  bool cv = false;
  bool decompose = false;
  for (int i = 2; i < argc; ++i)
  {
    geo = std::string(argv[i]) == "--geo" ? true : geo;
    cv = std::string(argv[i]) == "--cv" ? true : cv;
    decompose = std::string(argv[i]) == "--decompose" ? true : decompose;
  }

  const SparseChart chart = loadChart(argv[1]);
  const LevelLines ll = buildLevelLines(chart);
  if (cv)
  {
    std::fprintf(stderr, "=== profile-shape CV: %s (fold 5, bins %d) — learned g(t) vs HSS linear ===\n", argv[1],
                 bins);
    reportCv(chart, ll, false, bins, 5);
    reportCv(chart, ll, true, bins, 5);
    return 0;
  }
  int refused = 0;
  std::vector<Strip> strips = collect(chart, ll, geo, refused);
  std::sort(strips.begin(), strips.end(),
            [](const Strip &a, const Strip &b) { return a.l1 != b.l1 ? a.l1 < b.l1 : a.l2 < b.l2; });

  std::fprintf(stderr, "=== profile shape: %s (strip-by-%s, strips %zu, refused soundings %d) ===\n", argv[1],
               geo ? "GEOMETRY" : "own-depth", strips.size(), refused);
  std::printf("# cloud: S l1 l2 t znorm straddle | bins: B tag l1 l2 tmid n meanZ sd lo hi\n");
  if (decompose)
  {
    std::printf("# decompose: D l1 l2 tmid n devMeasured devPredictedByTruncation devResidual\n");
  }
  for (Strip &s : strips)
  {
    reportStrip(s, bins, decompose);
  }
  return 0;
}
