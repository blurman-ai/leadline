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

// Мульти-масштабная fuzzy-membership локализует банку ТОЧНЕЕ single-scale. На той же сетке считаем
// взвешенный центроид: вес = membership (multiscale) vs вес = [kc>thresh] (single-scale). Центроид
// multiscale ближе к банке (300,660) — устойчивая по масштабам выпуклость отсеивает плечи канала,
// где kc силён лишь на одном масштабе. Источники: Fisher-Wood-Cheng 2004, Wood 1996 (curvature.h).
LL_TEST(bank_membership_multiscale_localizes_better)
{
  const SeabedParams p;
  const Mesh m = analyticMesh();

  double sxM = 0.0, syM = 0.0, wM = 0.0; // multiscale: центроид, взвешенный membership'ом
  double sxS = 0.0, syS = 0.0;
  int nS = 0; // single-scale: центроид по kc>thresh (как в провальном тесте)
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
  std::fprintf(stderr, "  multiscale центроид=(%.0f,%.0f) d=%.0fм | single центроид=(%.0f,%.0f) d=%.0fм\n", cxM, cyM,
               dM, cxS, cyS, dS);
  std::fprintf(stderr, "  membership: банка(300,660)=%.2f плечо-канала(520,400)=%.2f склон(120,120)=%.2f\n",
               mAt(m, p.bankX, p.bankY), mAt(m, 520.0, 400.0), mAt(m, 120.0, 120.0));
  CHECK(dM < dS);                                         // multiscale центроид ближе к банке
  CHECK(mAt(m, p.bankX, p.bankY) > 0.5);                  // на банке высокая принадлежность
  CHECK(mAt(m, 120.0, 120.0) < mAt(m, p.bankX, p.bankY)); // на фоновом склоне ниже, чем на банке
}

// Детерминизм.
LL_TEST(curvature_is_deterministic)
{
  const SeabedParams p;
  const Mesh m = analyticMesh();
  CHECK(kcAt(m, p.bankX, p.bankY) == kcAt(m, p.bankX, p.bankY));
  CHECK(mAt(m, p.bankX, p.bankY) == mAt(m, p.bankX, p.bankY));
}
