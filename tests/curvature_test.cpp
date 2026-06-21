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

} // namespace

// Знаковая plan-кривизна различает то, что structure tensor путает: канал (kc<0) vs банка/гребень
// (kc>0) vs транзитный склон (|kc| мал). На том же дне, где coherence у всех ≈ одинакова.
LL_TEST(curvature_sign_separates_channel_bank_slope)
{
  const SeabedParams p;
  const Mesh m = analyticMesh();
  const double cx400 = p.channelX0 + p.channelAmp * std::sin(p.channelWave * 400.0);
  const double kcChannel = kcAt(m, cx400, 400.0);  // ось канала
  const double kcBank = kcAt(m, p.bankX, p.bankY); // центр банки (гребень)
  const double kcSlope = kcAt(m, 120.0, 120.0);    // фоновый склон, вдали от обоих
  std::fprintf(stderr, "  plan-curv: channel=%+.4g  bank=%+.4g  slope=%+.4g\n", kcChannel, kcBank, kcSlope);
  CHECK(kcChannel < 0.0);                           // канал — отрицательная
  CHECK(kcBank > 0.0);                              // банка/гребень — положительная
  CHECK(std::fabs(kcSlope) < std::fabs(kcChannel)); // на склоне заметно слабее
  CHECK(std::fabs(kcSlope) < std::fabs(kcBank));
}

// Membership банки (042 C/D): single-scale plan-curvature НЕ локализует банку — сильная kc рассыпана по
// плечам канала/меандра, центроид далёк от банки (300,660) даже на топ-пороге. Документирует, что
// «вероятность по кривизне» нужна МУЛЬТИ-масштабная (Fisher-Wood-Cheng); single-scale — лишь подтверждение
// знака. Реальная локализация — плоский артефакт + соундинг + видимость (042 B). (JOURNEY 29.)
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
        nearBank += (std::hypot(x - p.bankX, y - p.bankY) < 140.0) ? 1 : 0; // 2σ банки
      }
    }
    std::fprintf(stderr, "  bank-membership kc>%.1f: точек=%d  центроид=(%.0f,%.0f)  у банки=%d (%.0f%%)\n", thresh, n,
                 n ? sx / n : 0, n ? sy / n : 0, nearBank, n ? 100.0 * nearBank / n : 0);
  }
  CHECK(kcAt(m, p.bankX, p.bankY) > 0.0); // банка локально положительна (детектор у банки срабатывает)
}

// Детерминизм.
LL_TEST(curvature_is_deterministic)
{
  const SeabedParams p;
  const Mesh m = analyticMesh();
  CHECK(kcAt(m, p.bankX, p.bankY) == kcAt(m, p.bankX, p.bankY));
}
