#include <cmath>
#include <cstdio>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "dcel.h"
#include "geomorph/curvature.h"
#include "interpolate/aniso_estimator.h"
#include "interpolate/sample.h"
#include "point.h"
#include "quantizer.h"
#include "seabed.h"
#include "test_harness.h"
#include "tin_field.h"
#include "truth_field.h"

using namespace leadline;

namespace
{

struct Mesh
{
  TinField tin;
  Dcel dcel;
  AnisoField af;
  Quantizer quant;
};

Mesh analyticMesh()
{
  const SeabedParams p;
  const GridSpec spec{101, 101, 0.0, 0.0, 10.0, 10.0};
  const TruthField truth = sampleSeabed(p, spec);
  const Quantizer quant(1000.0, 0.0, 0.0);
  ChartBuildOptions opts;
  opts.soundingStep = 6;
  SparseChart chart = buildSparseChart(truth, quant, opts);
  chart.walls.push_back(buildWall(p, quant));
  CdtInput in = cdtInputFromChart(chart);
  ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
  resolveWallNodeDepth(buildDcel(ct), in);
  TinField tin = buildTinField(ct, in.depth);
  Dcel d = buildDcel(tin.ct);
  AnisoField af = buildAnisoField(tin, d, AnisoParams{});
  return Mesh{std::move(tin), std::move(d), std::move(af), quant};
}

double kcAt(const Mesh &m, double wx, double wy)
{
  const Point q = m.quant.toGrid(wx, wy);
  const int f = locateFace(m.dcel, q, 0);
  return (f < 0) ? 0.0 : planCurvatureAt(m.tin, m.dcel, m.af, f, q);
}

double mAt(const Mesh &m, double wx, double wy)
{
  const Point q = m.quant.toGrid(wx, wy);
  const int f = locateFace(m.dcel, q, 0);
  return (f < 0) ? 0.0 : bankMembershipAt(m.tin, m.dcel, m.af, f, q);
}

} // namespace

// Signed plan-curvature distinguishes what structure tensor confuses: channel (kc<0) vs bank/ridge
// (kc>0) vs transient slope (|kc| small). On same seabed where coherence is ≈ identical for all.
LL_TEST(curvature_sign_separates_channel_bank_slope)
{
  const SeabedParams p;
  const Mesh m = analyticMesh();
  const double cx400 = p.channelX0 + p.channelAmp * std::sin(p.channelWave * 400.0);
  const double kcChannel = kcAt(m, cx400, 400.0);  // channel axis
  const double kcBank = kcAt(m, p.bankX, p.bankY); // bank center (ridge)
  const double kcSlope = kcAt(m, 120.0, 120.0);    // background slope, far from both
  std::fprintf(stderr, "  plan-curv: channel=%+.4g  bank=%+.4g  slope=%+.4g\n", kcChannel, kcBank, kcSlope);
  CHECK(kcChannel < 0.0);                           // channel — negative
  CHECK(kcBank > 0.0);                              // bank/ridge — positive
  CHECK(std::fabs(kcSlope) < std::fabs(kcChannel)); // on slope noticeably weaker
  CHECK(std::fabs(kcSlope) < std::fabs(kcBank));
}

// Bank membership (042 C/D): single-scale plan-curvature does NOT localize the bank — strong kc
// scattered across channel/meander shoulders, centroid far from bank (300,660) even at top threshold.
// Documents that "curvature probability" needs to be MULTI-SCALE (Fisher-Wood-Cheng); single-scale
// is only sign confirmation. Real localization — flat artifact + sounding + visibility (042 B). (JOURNEY 29.)
LL_TEST(bank_membership_singlescale_does_not_localize)
{
  const SeabedParams p;
  const Mesh m = analyticMesh();
  for (const double thresh : {0.3, 0.6, 1.0, 1.5})
  {
    double sx = 0.0;
    double sy = 0.0;
    int n = 0;
    int nearBank = 0;
    for (int j = 1; j < 50; ++j)
    {
      for (int i = 1; i < 50; ++i)
      {
        const double x = 20.0 * i;
        const double y = 20.0 * j;
        if (kcAt(m, x, y) <= thresh)
        {
          continue;
        }
        ++n;
        sx += x;
        sy += y;
        nearBank += (std::hypot(x - p.bankX, y - p.bankY) < 140.0) ? 1 : 0; // 2σ bank
      }
    }
    std::fprintf(stderr, "  bank-membership kc>%.1f: points=%d  centroid=(%.0f,%.0f)  near-bank=%d (%.0f%%)\n", thresh,
                 n, n ? sx / n : 0, n ? sy / n : 0, nearBank, n ? 100.0 * nearBank / n : 0);
  }
  CHECK(kcAt(m, p.bankX, p.bankY) > 0.0); // bank locally positive (detector fires at bank)
}

// Multi-scale fuzzy-membership localizes the bank MORE PRECISELY than single-scale. On same grid we
// compute weighted centroid: weight = membership (multiscale) vs weight = [kc>thresh] (single-scale).
// Multiscale centroid closer to bank (300,660) — curvature stable across scales filters out channel
// shoulders where kc is strong only at one scale. Sources: Fisher-Wood-Cheng 2004, Wood 1996 (curvature.h).
LL_TEST(bank_membership_multiscale_localizes_better)
{
  const SeabedParams p;
  const Mesh m = analyticMesh();

  double sxM = 0.0, syM = 0.0, wM = 0.0; // multiscale: centroid, weighted by membership
  double sxS = 0.0, syS = 0.0;
  int nS = 0; // single-scale: centroid by kc>thresh (as in failed test)
  const double thresh = 1.0;
  for (int j = 1; j < 50; ++j)
  {
    for (int i = 1; i < 50; ++i)
    {
      const double x = 20.0 * i;
      const double y = 20.0 * j;
      const double mu = mAt(m, x, y);
      sxM += mu * x;
      syM += mu * y;
      wM += mu;
      if (kcAt(m, x, y) > thresh)
      {
        sxS += x;
        syS += y;
        ++nS;
      }
    }
  }
  const double cxM = sxM / wM;
  const double cyM = syM / wM;
  const double cxS = sxS / nS;
  const double cyS = syS / nS;
  const double dM = std::hypot(cxM - p.bankX, cyM - p.bankY);
  const double dS = std::hypot(cxS - p.bankX, cyS - p.bankY);
  std::fprintf(stderr, "  multiscale centroid=(%.0f,%.0f) d=%.0fm | single centroid=(%.0f,%.0f) d=%.0fm\n", cxM, cyM,
               dM, cxS, cyS, dS);
  std::fprintf(stderr, "  membership: bank(300,660)=%.2f channel-shoulder(520,400)=%.2f slope(120,120)=%.2f\n",
               mAt(m, p.bankX, p.bankY), mAt(m, 520.0, 400.0), mAt(m, 120.0, 120.0));
  CHECK(dM < dS);                                         // multiscale centroid closer to bank
  CHECK(mAt(m, p.bankX, p.bankY) > 0.5);                  // high membership at bank
  CHECK(mAt(m, 120.0, 120.0) < mAt(m, p.bankX, p.bankY)); // on background slope lower than on bank
}

// Determinism.
LL_TEST(curvature_is_deterministic)
{
  const SeabedParams p;
  const Mesh m = analyticMesh();
  CHECK(kcAt(m, p.bankX, p.bankY) == kcAt(m, p.bankX, p.bankY));
  CHECK(mAt(m, p.bankX, p.bankY) == mAt(m, p.bankX, p.bankY));
}
